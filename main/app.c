#include "lcd.h"
#include "player.h"
#include "driver/gpio.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_psram.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include <math.h>
#include <stdlib.h>

void sd_probe(void *arg);

enum { WIDTH=LCD_W/2, BUFFER_BYTES=WIDTH*VIEW_H*2, SAMPLES=512 };
enum { UP=1, DOWN=2, LEFT=4, RIGHT=8, A=16, B=32, L=64, R=128,
       START=256, SELECT=512, MENU=1024 };
static const int pins[]={4,5,6,7,48,2,39,40,8,21,0};

typedef struct {
    uint16_t *pixels;
    unsigned number,pattern,scene,render_us;
    Stats stats;
} Frame;

static QueueHandle_t available,ready;
static TaskHandle_t renderer;
static portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;
static unsigned held;
static int intervals[SAMPLES];

static void buttons(void *arg)
{
    gpio_config_t cfg={.mode=GPIO_MODE_INPUT,.pull_up_en=GPIO_PULLUP_ENABLE};
    for (unsigned i=0;i<sizeof(pins)/sizeof(pins[0]);i++) cfg.pin_bit_mask|=1ULL<<pins[i];
    ESP_ERROR_CHECK(gpio_config(&cfg));
    unsigned previous=0,state=0;
    for (;;) {
        unsigned raw=0;
        for (unsigned i=0;i<sizeof(pins)/sizeof(pins[0]);i++)
            if (!gpio_get_level(pins[i])) raw|=1u<<i;
        unsigned stable=~(raw^previous);
        unsigned next=(raw&stable)|(state&~stable);
        if (next!=state) {
            portENTER_CRITICAL(&lock);
            held=next;
            portEXIT_CRITICAL(&lock);
            if (next&~state) xTaskNotify(renderer,next&~state,eSetBits);
            state=next;
        }
        previous=raw;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

static int compare_us(const void *a,const void *b)
{
    return *(const int *)a-*(const int *)b;
}

static void display(void *arg)
{
    int64_t start=0,last=0;
    unsigned count=0,raster=0,send=0,faces=0,pixels=0,mode=~0u;
    for (;;) {
        Frame f;
        xQueueReceive(ready,&f,portMAX_DELAY);
        int64_t begin=esp_timer_get_time();
        lcd_present(f.pixels,f.pattern,f.number);
        int64_t now=esp_timer_get_time();
        xQueueSend(available,&f.pixels,portMAX_DELAY);
        unsigned current=f.pattern?SCENES+f.pattern:f.scene;
        if (mode!=current) {
            mode=current;
            start=last=now;
            count=raster=send=faces=pixels=0;
            continue;
        }
        intervals[count++]=(int)(now-last);
        last=now;
        raster+=f.render_us;
        send+=(unsigned)(now-begin);
        faces+=f.stats.submitted;
        pixels+=f.stats.shaded;
        if (now-start>=5000000 || count==SAMPLES) {
            qsort(intervals,count,sizeof(intervals[0]),compare_us);
            ESP_LOGI("bench","scene=%u pattern=%u n=%u dma_fps=%.2f p95_us=%d p99_us=%d "
                     "render_us=%u lcd_us=%u quads=%u shaded=%u int_free=%u int_largest=%u "
                     "ps_free=%u stack_min=%u",
                     f.scene,f.pattern,count,count*1e6/(now-start),
                     intervals[(95*count-1)/100],intervals[(99*count-1)/100],
                     raster/count,send/count,faces/count,pixels/count,
                     (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),
                     (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),
                     (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
                     (unsigned)uxTaskGetStackHighWaterMark(renderer));
            start=now;
            count=raster=send=faces=pixels=0;
        }
    }
}

static float clamp(float n,float lo,float hi)
{
    return n<lo?lo:n>hi?hi:n;
}

static void fly(Camera *c,unsigned keys,float dt)
{
    c->yaw+=((!!(keys&RIGHT))-(!!(keys&LEFT)))*dt*1.8f;
    c->pitch=clamp(c->pitch+((!!(keys&L))-(!!(keys&R)))*dt*1.3f,-1.45f,1.45f);
    float step=dt*5.f*((!!(keys&UP))-(!!(keys&DOWN)));
    c->x=clamp(c->x+step*sinf(c->yaw),1,SX-1);
    c->z=clamp(c->z+step*cosf(c->yaw),1,SZ-1);
    c->y=clamp(c->y+dt*5.f*((!!(keys&A))-(!!(keys&B))),1,SY-1);
}

static void draw(void *arg)
{
    World *w=heap_caps_malloc(sizeof(World),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    uint16_t *depth=heap_caps_malloc(BUFFER_BYTES,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    ESP_ERROR_CHECK(w && depth ? ESP_OK : ESP_ERR_NO_MEM);
    World *stage=heap_caps_malloc(sizeof(World),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    ESP_ERROR_CHECK(stage ? ESP_OK : ESP_ERR_NO_MEM);
    textures_init();
    unsigned scene=VALLEY,pattern=0,loaded=SCENES;
    bool automatic=true,walking=false,jump=false;
    Player player={0};
    unsigned material=BRICK;
    int64_t debt=0;
    Camera camera=camera_path(VALLEY,0);
    int64_t previous=esp_timer_get_time(),origin=previous;
    for (unsigned number=0;;number++) {
        Frame f={.number=number};
        xQueueReceive(available,&f.pixels,portMAX_DELAY);
        uint32_t pressed=0;
        xTaskNotifyWait(0,UINT32_MAX,&pressed,0);
        portENTER_CRITICAL(&lock);
        unsigned keys=held;
        portEXIT_CRITICAL(&lock);
        int64_t now=esp_timer_get_time();
        float dt=clamp((now-previous)*.000001f,0,.1f);
        int64_t last_frame=previous;
        previous=now;
        if (pressed&MENU) pattern=(pattern+1)%3;
        if (pressed&START) {
            scene=(scene+1)%SCENES;
            automatic=true;
            walking=false;
            pattern=0;
        }

        f.pattern=pattern;
        f.scene=scene;
        if (!pattern) {
            if (loaded!=scene) {
                ESP_ERROR_CHECK(world_generate(w,scene)?ESP_OK:ESP_ERR_NO_MEM);
                origin=esp_timer_get_time();
                ESP_LOGI("world","scene=%u mesh_us=%u exposed=%u quads=%u sections=%u",
                         scene,(unsigned)(origin-now),w->exposed,w->count,w->groups);
                loaded=scene;
                now=origin;
            }
            if (pressed&SELECT) {
                walking=!walking && spawn_player(w,&player);
                automatic=!walking;
                jump=false;
                origin=now;
                debt=0;
            }
            Hit target;
            bool selected=false;
            if (walking) {
                if (!(pressed&(SELECT|MENU))) debt+=now-last_frame;
                bool modifier=keys&B;
                float drive=!!(keys&UP)-!!(keys&DOWN);
                float steer=!!(keys&RIGHT)-!!(keys&LEFT);
                if (pressed&A) {
                    if (modifier) material=material==BRICK?LOG:material==LOG?ROCK:BRICK;
                    else jump=true;
                }
                while (debt>=50000) {
                    player_step(w,&player,(Motion){modifier?0:drive,modifier?steer:0,
                                modifier?0:steer,modifier?drive:0,jump});
                    jump=false;
                    debt-=50000;
                }
                if (pressed&(L|R)) {
                    int64_t edit_start=esp_timer_get_time();
                    if (edit(w,stage,&player,(pressed&R)!=0,material)) {
                        World *tmp=w; w=stage; stage=tmp;
                        ESP_LOGI("edit","mesh_us=%u quads=%u",
                                 (unsigned)(esp_timer_get_time()-edit_start),w->count);
                    }
                }
                camera=eyes(&player);
                selected=pick(w,camera,5.f,&target);
            } else {
                if (keys&255u) automatic=false;
                if (automatic) camera=camera_path(scene,(now-origin)*.000001f);
                else fly(&camera,keys,dt);
            }
            int64_t t=esp_timer_get_time();
            f.stats=render(w,camera,WIDTH,f.pixels,depth);
            if (walking) {
                uint16_t indicator=material==BRICK?0xe408:material==LOG?0x92a4:0xbdf7;
                for (int y=0;y<8;y++) for (int x=0;x<8;x++)
                    f.pixels[(VIEW_H-10+y)*WIDTH+x+2]=(x&&y&&x<7&&y<7)?indicator:0;
                for (int y=-1;y<=0;y++) for (int x=-1;x<=0;x++)
                    f.pixels[(VIEW_H/2+y)*WIDTH+WIDTH/2+x]=selected?0x07e0:0xffff;
            }
            f.render_us=(unsigned)(esp_timer_get_time()-t);
        }
        xQueueSend(ready,&f,portMAX_DELAY);
        vTaskDelay(1);
    }
}

static void launch(TaskFunction_t fn,const char *name,int stack,int priority,
                   int core,TaskHandle_t *handle)
{
    BaseType_t ok=xTaskCreatePinnedToCore(fn,name,stack,NULL,priority,handle,core);
    ESP_ERROR_CHECK(ok==pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}

void app_main(void)
{
    lcd_init();
    ESP_LOGI("bench","psram=%u view=%dx%d",(unsigned)esp_psram_get_size(),WIDTH,VIEW_H);
    lcd_present(NULL,1,0);
    vTaskDelay(pdMS_TO_TICKS(1500));
    available=xQueueCreate(2,sizeof(uint16_t *));
    ready=xQueueCreate(1,sizeof(Frame));
    ESP_ERROR_CHECK(available && ready ? ESP_OK : ESP_ERR_NO_MEM);
    for (int i=0;i<2;i++) {
        uint16_t *color=heap_caps_malloc(BUFFER_BYTES,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        ESP_ERROR_CHECK(color ? ESP_OK : ESP_ERR_NO_MEM);
        xQueueSend(available,&color,portMAX_DELAY);
    }
    launch(display,"lcd",6144,5,0,NULL);
    launch(draw,"voxel",12288,4,1,&renderer);
    launch(buttons,"keys",3072,6,0,NULL);
#ifdef CONFIG_MC_SD_PROBE
    launch(sd_probe,"sd",5120,2,0,NULL);
#endif
}
