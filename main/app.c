#include "lcd.h"
#include "esp_rom_uart.h"
#include "survival.h"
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
#include <string.h>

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
#ifdef CONFIG_MC_WORLD_TEST
// esp-emu routes both GP-SPI hosts to the virtual card while CS is low.
#include "freertos/semphr.h"
static SemaphoreHandle_t virtual_bus;
#define ENTER_BUS() xSemaphoreTake(virtual_bus,portMAX_DELAY)
#define EXIT_BUS() xSemaphoreGive(virtual_bus)
#else
#define ENTER_BUS() ((void)0)
#define EXIT_BUS() ((void)0)
#endif
void save_bus(bool enter)
{
    if (enter) ENTER_BUS();
    else EXIT_BUS();
}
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
        ENTER_BUS();
        lcd_present(f.pixels,f.pattern,f.number);
        EXIT_BUS();
#ifdef CONFIG_MC_WORLD_TEST
        // A full frame queue can otherwise reacquire the virtual bus before
        // the lower-priority journal writer is scheduled.
        vTaskDelay(1);
#endif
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

enum { LOAD, SHIFT, CHANGE, ACTION, SAVE_BAR, SIMULATE };
typedef struct {
    World *src,*dst;
    Player player;
    int kind,ox,oy,oz,dx,dy,dz;
    unsigned material;
    bool place,ok,disk,failed,survival;
    int status;
    BuildBar bar;
    Pack pack;
    Survival state;
    bool died;
    Menu menu;
    unsigned changes,pending,due;
    int64_t started;
} Request;
static QueueHandle_t jobs,finished;
bool mount_card(void);

static void terrain(void *arg)
{
    Frontier *worlds[2]={0};
    Survival game={0};
    Request r;
    for (;;) {
        xQueueReceive(jobs,&r,portMAX_DELAY);
        Frontier *f=worlds[r.survival];
        if (!f) {
            f=heap_caps_malloc(sizeof(*f),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
            ESP_ERROR_CHECK(f ? ESP_OK : ESP_ERR_NO_MEM);
            worlds[r.survival]=f;
            ENTER_BUS();
            const char *dir=mount_card()?"/sd":NULL;
            bool ok=r.survival?survival_open(f,&game,CONFIG_MC_SEED,dir):
                               frontier_open(f,CONFIG_MC_SEED,dir);
            if (!ok) ESP_LOGE("save","journal invalid, read-only");
            EXIT_BUS();
        }
        r.disk=*f->path!=0;
        if (r.survival && r.pack.product==game.pack.product && r.pack.ticks<game.pack.ticks)
            game.pack.ticks=r.pack.ticks;
        if (r.survival && r.state.life.hp) game.life=r.state.life;
        if (r.died) {
            game.life.hp=MAX_HP;
            r.status=survival_action(f,&game,(Menu){CHECKPOINT,0})==OKAY?RESPAWN:STORAGE;
        }
        if (!r.survival && (r.kind==SAVE_BAR || r.kind==LOAD) && r.disk) {
            ENTER_BUS();
            bool valid=r.kind==LOAD?build_load(&r.bar,"/sd/BUILD.BAR"):
                                    build_save(&r.bar,"/sd/BUILD.BAR");
            EXIT_BUS();
            if (!valid) r.status=STORAGE;
        }
        if (r.kind==SIMULATE) {
            int n=flow_step(f,r.survival?&game:NULL,r.src,r.dst,&r.player,r.due);
            r.ok=n>0;
            if (n<0) ESP_LOGW("flow","suspended at %u changes",f->count);
        } else if (r.kind==SAVE_BAR) r.ok=r.status!=STORAGE;
        else if (r.survival && (r.kind==ACTION || r.kind==CHANGE)) {
            if (r.kind==ACTION && (r.menu.tab==FIRE || r.menu.tab==FINISH) &&
                !nearby(&game.kiln,&r.player,r.ox,r.oy,r.oz,4.f)) r.status=NEAR_KILN;
            else r.status=r.kind==ACTION?survival_action(f,&game,r.menu):
                survival_edit(f,&game,r.src,r.dst,r.ox,r.oz,&r.player,r.place,r.material);
            r.ok=r.status==OKAY;
        } else if (r.kind==CHANGE)
            r.ok=frontier_edit(f,r.src,r.dst,r.ox,r.oz,&r.player,r.place,r.material);
        else if (r.kind==LOAD) {
            r.ok=frontier_start(f,r.dst,&r.player,&r.ox,&r.oz);
            if (!r.ok) ESP_LOGE("terrain","no usable spawn window, mode=%d changes=%u",r.survival,f->count);
            else ESP_LOGI("terrain","spawn mode=%d at %d,%d,%d",r.survival,
                r.ox+(int)r.player.pos[0],(int)r.player.pos[1],r.oz+(int)r.player.pos[2]);
        } else
            r.ok=frontier_window(f,r.dst,r.ox+r.dx,r.oy+r.dy,r.oz+r.dz);
        if (r.survival) { r.pack=game.pack; r.state=game; }
        r.pending=flow_pending(f);
        r.failed=f->flow.stopped || f->failed || f->count-f->legacy>=MAX_CHANGES || r.status==STORAGE;
        if (r.kind==LOAD || r.kind==SHIFT)
            ESP_LOGI("cache","base_y=%d hits=%u generated=%u bytes=%u",
                     f->base_y,f->hits,f->misses,f->used*PAGE_SIZE);
        r.changes=f->count;
        ESP_LOGI("terrain","op=%d ok=%d disk=%d failed=%d changes=%u work_us=%u",
                 r.kind,r.ok,r.disk,r.failed,r.changes,(unsigned)(esp_timer_get_time()-r.started));
        xQueueSend(finished,&r,portMAX_DELAY);
    }
}

// Draw the absolute foot coordinate, not the local cache coordinate.
static void altitude(uint16_t *pixels,int value,bool hover)
{
    static const uint16_t glyph[]={
        075557,026227,071747,071717,055711,074717,074757,071111,075757,075717,
        000700,055222
    };
    int n=abs(value);
    int symbols[]={11,value<0?10:-1,n>=100?n/100:-1,n>=10?(n/10)%10:-1,n%10};
    for (int y=0;y<9;y++) for (int x=0;x<23;x++) {
        int i=x-2,j=y-2;
        unsigned c=0;
        if (i>=0 && i<20 && i%4<3 && j>=0 && j<5 && symbols[i/4]>=0)
            c=glyph[symbols[i/4]] & (1u<<(14-j*3-i%4));
        pixels[(y+2)*WIDTH+x+2]=c?(hover?0x07ff:0xffff):0x1082;
    }
}

#ifdef CONFIG_MC_WORLD_TEST
// Only after a verified SD reload. Keep the production demo and journals intact.
static void stress_route(World *w,World *stage,uint16_t *depth)
{
    daylight(255);
    for (unsigned scene=10;scene<=14;scene++) {
        int64_t begin=esp_timer_get_time();
        if (scene<12) {
            ESP_ERROR_CHECK(world_generate(w,scene==10?FOREST:CAVERN)?ESP_OK:ESP_FAIL);
        } else {
            memset(w->block,0,sizeof(w->block));
            for (int z=0;z<SZ;z++) for (int x=0;x<SX;x++)
                w->block[z][x][14]=w->block[z][x][21]=ROCK;
            for (int z=7;z<SZ;z+=8) for (int x=7;x<SX;x+=8) w->block[z][x][15]=TORCH;
            video_set((Video){.light=scene==12?LIGHT_HIGH:LIGHT_FAST});
            ESP_ERROR_CHECK(mesh_build(w)?ESP_OK:ESP_FAIL);
        }
        int64_t origin=esp_timer_get_time();
        ESP_LOGI("route","scene=%u quads=%u mesh_us=%u",scene,w->count,(unsigned)(origin-begin));
        unsigned edits=0,peak=0;
        for (unsigned n=0;;n++) {
            Frame f={.number=n,.scene=scene};
            xQueueReceive(available,&f.pixels,portMAX_DELAY);
            int64_t now=esp_timer_get_time();
            float t=(now-origin)*.000001f;
            if (scene==14 && edits<8 && t>.4f+.55f*edits) {
                memcpy(stage->block,w->block,sizeof(w->block));
                stage->block[31][31][15]=(edits&1)?TORCH:AIR;
                ESP_ERROR_CHECK(mesh_update(stage,w,(int[]){31,15,31})?ESP_OK:ESP_FAIL);
                World *tmp=w; w=stage; stage=tmp;
                unsigned cost=(unsigned)(esp_timer_get_time()-now);
                if (cost>peak) peak=cost;
                edits++;
            }
            Camera c=scene<12?camera_path(scene==10?FOREST:CAVERN,t):
                               (Camera){32,16.6f,32,1.256637f*t,-.22f};
            f.stats=render(w,c,WIDTH,f.pixels,depth);
            held_block(f.pixels,WIDTH,TORCH,0);
            f.render_us=(unsigned)(esp_timer_get_time()-now);
            xQueueSend(ready,&f,portMAX_DELAY);
            vTaskDelay(1);
            if (t>5.6f) break;
        }
        if (scene==14) ESP_LOGI("route","edits=%u peak_us=%u",edits,peak);
    }
    for (;;) vTaskDelay(pdMS_TO_TICKS(1000));
}
#endif

static void draw(void *arg)
{
    World *w=heap_caps_malloc(sizeof(World),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    uint16_t *depth=heap_caps_malloc(BUFFER_BYTES,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    ESP_ERROR_CHECK(w && depth ? ESP_OK : ESP_ERR_NO_MEM);
    World *stage=heap_caps_malloc(sizeof(World),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    ESP_ERROR_CHECK(stage ? ESP_OK : ESP_ERR_NO_MEM);
    textures_init();
    ENTER_BUS();
    bool card=mount_card();
    int imported=card?textures_load("/sd/TERRAIN.MCP"):0;
    Video current={0},draft={0};
    if (card && !video_load(&current,"/sd/VIDEO.CFG")) ESP_LOGW("video","invalid profile");
    video_set(current);
    int option=-1,feedback=0;
    EXIT_BUS();
    ESP_LOGI("atlas","SD tiles=%d",imported);
    bool home=true,failed=false,wait_release=false;
    int row=0,serial=0;
#ifdef CONFIG_MC_WORLD_TEST
    home=false;
#else
    ESP_LOGI("menu","title ready");
#endif
    unsigned scene=VALLEY,pattern=0,loaded=SCENES;
    bool automatic=true,walking=false,jump=false;
    bool busy=false,exploring=false,disk=false,fault=false;
    Request job={0};
    int ox=0,oy=0,oz=0;
    bool hover=false,survival=false,bag=false;
    Pack pack={0};
    Survival state={0};
    Mining mining={0};
    Debris burst={0};
    int64_t swing_start=-300000,next_dig=0;
    bool sampled=false;
    float peak=0;
    bool hurt=false,dead=false;
    int64_t day_us=0,pick_after=0;
    int64_t water_at=0,lava_at=0;
    unsigned pending=0,buffered=0;
    int burn=0;
    Menu menu={0};
    int slot=0,status=0;
    int64_t notice_end=0,cook_us=0;
    unsigned worst=0;
#ifdef CONFIG_MC_WORLD_TEST
    bool tested=false;
    int64_t tour=0;
    unsigned strikes=0;
#endif
    Player player={0};
    BuildBar bar;
    build_defaults(&bar);
    int chooser=-1;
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
        if (wait_release) {
            wait_release=!!(keys&(A|B|START|L|R));
            keys&=~(A|B|START|L|R);
            if (wait_release) pressed&=~(A|B|START|L|R);
        }
        if (!home && burst.material) burst.age+=dt;
        if (busy && (unsigned)(now-last_frame)>worst) worst=(unsigned)(now-last_frame);
        if (busy && xQueueReceive(finished,&job,0)==pdTRUE) {
            busy=false;
            if (job.kind==LOAD && !job.ok) {
                failed=home=true; dead=false; exploring=walking=survival=false;
            }
            if (job.kind==SIMULATE) {
                pressed|=buffered;
                buffered=0;
            }
            if (!(pending&FLOW_WATER) || job.kind==LOAD) water_at=now+250000;
            if (!(pending&FLOW_LAVA) || job.kind==LOAD) lava_at=now+1500000;
            pending=job.pending;
            if (job.kind==CHANGE) next_dig=now+120000;
            mining=(Mining){0};
            disk=job.disk;
            fault=job.failed || (!job.ok && (job.kind==LOAD || job.kind==SHIFT));
            if (job.survival && job.kind!=SIMULATE) {
                pack=job.pack;
                Vitals live_vitals=state.life;
                state=job.state;
                if (job.kind==SHIFT) state.life=live_vitals;
                if (job.status==STORAGE) pick_after=now+5000000;
                status=job.status;
                notice_end=now+1400000;
            }
            if (job.ok && job.kind!=ACTION && job.kind!=SAVE_BAR) {
                if (job.kind==LOAD || job.kind==SHIFT) burst=(Debris){0};
                if (job.kind==CHANGE) {
                    if (job.place) swing_start=now;
                    Hit broken;
                    if (!job.place && pick(w,eyes(&job.player),5,&broken))
                        burst=(Debris){broken.cell[0]+.5f,
                            broken.cell[1]+block_height(broken.material)*.5f,
                            broken.cell[2]+.5f,0,broken.material};
                }
                if (job.kind==SIMULATE && player_blocked(stage,&player)) {
                    // A contact may have hardened while the player was moving.
                    player=job.player;
                }
                World *tmp=w; w=stage; stage=tmp;
                ox=job.ox+job.dx;
                oy=job.oy+job.dy;
                oz=job.oz+job.dz;
                if (job.kind==LOAD) {
                    home=failed=false;
                    keys=pressed=0;
                    exploring=true;
                    hover=false;
                    survival=job.survival;
                    chooser=-1;
                    if (!survival) bar=job.bar;
                    bag=false;
                    loaded=SCENES;
                    player=job.player;
                    walking=true;
                    peak=player.pos[1]+oy;
                    dead=hurt=false; burn=0;
                    player.yaw=3.14159265f;
                    player.pitch=-.12f;
                    jump=false;
                    debt=0;
                    pattern=0;
                } else {
                    player.pos[0]-=job.dx;
                    player.pos[1]-=job.dy;
                    player.pos[2]-=job.dz;
                }
            }
            if (job.kind!=SHIFT && job.kind!=SIMULATE) last_frame=now;
            ESP_LOGI("stream","op=%d total_us=%u max_frame_us=%u",
                     job.kind,(unsigned)(now-job.started),worst);
        }
        if (busy) {
            if (job.kind==SIMULATE) buffered|=pressed;
            pressed=0;
        }
#ifdef CONFIG_MC_WORLD_TEST
        ESP_ERROR_CHECK(number<1000 ? ESP_OK : ESP_ERR_TIMEOUT);
        if (!busy && !exploring && number>5) { keys=A; pressed=START; }
        if (!busy && exploring && !tested) {
            ESP_ERROR_CHECK(disk && !fault ? ESP_OK : ESP_FAIL);
            // One complete DMA window with HUD, turning and target feedback.
            if (!tour) tour=now;
            if (!job.changes && now-tour<5400000) {
                keys=RIGHT;
                player.pitch=-.60f;
            } else if (job.kind==CHANGE) {
                ESP_ERROR_CHECK(job.ok && strikes>=3 ? ESP_OK : ESP_FAIL);
                ESP_LOGI("test","mining frames=%u",strikes);
                tested=true;
            } else if (!job.changes) {
                player.yaw=3.14159265f;
                player.pitch=-1.48f;
                keys=L;
            } else {
                Hit h;
                player.pitch=-1.48f;
                ESP_ERROR_CHECK(pick(w,eyes(&player),5,&h) ? ESP_OK : ESP_FAIL);
                ESP_ERROR_CHECK(pack.qty[SAND]==1 ? ESP_OK : ESP_FAIL);
                ESP_LOGI("test","world replay changes=%u y=%d sand=%u",job.changes,(int)player.pos[1],pack.qty[SAND]);
                xQueueSend(available,&f.pixels,portMAX_DELAY);
                stress_route(w,stage,depth);
            }
        }
#endif
        // Start pauses normal play. Diagnostics are opt-in from the title.
        if (!busy && option<0 && !home && !bag && chooser<0 && !dead) {
            if (exploring && ((pressed&START) || ((pressed&MENU) && !(keys&B)))) {
                home=true; row=0; pressed=0;
            } else if (!exploring && (pressed&SELECT) && (keys&B)) {
                home=true; row=0; pressed=0; pattern=0; walking=false;
            }
        }
        if (home && option<0 && !busy) {
            jump=false; debt=0; mining=(Mining){0}; sampled=false;
            bool demo=false;
            if (!exploring) {
                // The emulator injects this UART token only at the title.
                static const char token[]="MCBENCH";
                uint8_t ch;
                if (!esp_rom_output_rx_one_char(&ch)) {
                    if (ch==token[serial]) serial++;
                    else serial=0;
                    if (!token[serial]) { demo=true; serial=0; }
                }
                if ((keys&(L|R))==(L|R) && (pressed&(L|R))) demo=true;
            }
            if (demo) {
                wait_release=!!(keys&(L|R));
                home=false; scene=VALLEY; loaded=SCENES; automatic=true;
                pattern=0; failed=false; origin=now; pressed=keys=0;
            } else if (exploring && (pressed&(B|START))) {
                wait_release=true;
                home=false; pressed=keys=0;
            } else if (pressed&(UP|DOWN)) {
                row=(row+((pressed&UP)?2:1))%3;
            } else if (pressed&(A|START)) {
                failed=false; serial=0; wait_release=true;
                if (row==2) { option=0; feedback=0; draft=current; }
                else if (exploring) {
                    if (!row) home=false;
                    else {
                        exploring=survival=walking=hover=false;
                        loaded=SCENES; row=0; burst=(Debris){0};
                    }
                } else {
                    job=(Request){.kind=LOAD,.bar=bar,.survival=row==0,.state=state,
                        .pack=pack,.dst=stage,.ox=-32,.oz=-32,.started=now};
                    xQueueSend(jobs,&job,portMAX_DELAY);
                    busy=true; worst=0;
                }
                pressed=keys=0;
            }
        }
        if (!home && !busy && !bag && chooser<0 && !pattern && (exploring || loaded==scene) &&
            option<0 && (pressed&MENU) && (keys&B)) {
            option=0; feedback=0; draft=current; pressed=0;
        }
        if (option>=0) {
            jump=false; debt=0; mining=(Mining){0};
            if (pressed&(B|MENU)) option=-1;
            else if (pressed&(UP|DOWN)) option=(option+((pressed&UP)?2:1))%3;
            else if (pressed&(LEFT|RIGHT)) {
                int delta=(pressed&LEFT)?2:1;
                if (!option) draft.light=(draft.light+delta)%LIGHT_MODES;
                else if (option==1) draft.range=(draft.range+delta)%3;
                else draft.no_fog^=1;
                feedback=0;
            } else if (pressed&A) {
                video_set(draft);
                bool ok=true;
                if ((!home || exploring) && draft.light!=current.light) {
                    memcpy(stage->block,w->block,sizeof(w->block));
                    memcpy(stage->above,w->above,sizeof(w->above));
                    ok=mesh_window(stage);
                    if (ok) surface_copy(stage,w);
                    if (ok) { World *tmp=w; w=stage; stage=tmp; }
                }
                if (!ok) { video_set(current); feedback=1; }
                else {
                    current=draft;
                    if (!home || exploring) w->video=current;
                    ENTER_BUS();
                    bool saved=card && video_save(current,"/sd/VIDEO.CFG");
                    EXIT_BUS();
                    if (saved) option=-1;
                    else feedback=2;
                }
            }
            pressed=0; keys=0;
            if (option>=0) {
                f.pattern=3;
                video_screen(f.pixels,WIDTH,draft,option,feedback);
                xQueueSend(ready,&f,portMAX_DELAY);
                vTaskDelay(1);
                continue;
            }
            now=previous=last_frame=esp_timer_get_time();
        }
        if (home) {
            title_screen(f.pixels,WIDTH,row,exploring,busy,failed,card);
            f.pattern=3;
            xQueueSend(ready,&f,portMAX_DELAY);
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }
        if (!busy && dead) { keys=A; pressed=START; }
        if ((pressed&START) && (keys&(A|B))) {
            job=(Request){.kind=LOAD,.bar=bar,.survival=!!(keys&A),.state=state,.died=dead,.pack=pack,.dst=stage,.ox=-32,.oz=-32,.started=now};
            xQueueSend(jobs,&job,portMAX_DELAY);
            busy=true;
            worst=0;
            pressed=0;
        }
        if (!exploring && !bag && chooser<0 && (pressed&MENU)) {
            pattern=(pattern+1)%3;
            mining=(Mining){0};
        }
        if (!exploring && (pressed&START)) {
            mining=(Mining){0};
            scene=exploring?VALLEY:(scene+1)%SCENES;
            burst=(Debris){0};
            chooser=-1;
            exploring=survival=bag=false;
            automatic=true;
            walking=false;
            pattern=0;
        }

        f.pattern=pattern;
        f.scene=exploring?SCENES:scene;
        if (!pattern) {
            if (!exploring && loaded!=scene) {
                ESP_ERROR_CHECK(world_generate(w,scene)?ESP_OK:ESP_ERR_NO_MEM);
                origin=esp_timer_get_time();
                ESP_LOGI("world","scene=%u mesh_us=%u exposed=%u quads=%u sections=%u",
                         scene,(unsigned)(origin-now),w->exposed,w->count,w->groups);
                loaded=scene;
                now=origin;
            }
            if (!exploring && (pressed&SELECT)) {
                walking=!walking && spawn_player(w,&player);
                automatic=!walking;
                jump=false;
                origin=now;
                debt=0;
            }
            if (now>=notice_end) status=0;
            if (survival && (!busy || job.kind==SIMULATE)) {
                day_us+=now-last_frame;
                state.life.clock=(state.life.clock+day_us/50000)%DAY_TICKS;
                day_us%=50000;
            }
            if (survival && !busy && pack.ticks) {
                cook_us+=now-last_frame;
                int ticks=cook_us/50000;
                cook_us%=50000;
                pack.ticks=ticks>=pack.ticks?0:pack.ticks-ticks;
            }
            if (survival && ((pressed&SELECT) || (bag && (pressed&B)))) {
                bag=!bag;
                mining=(Mining){0};
                Hit focus;
                if (bag && pick(w,eyes(&player),4,&focus) && focus.material==FURNACE)
                    menu=(Menu){FIRE,0};
                debt=0;
                jump=false;
                pressed=0;
                last_frame=now;
            }
            if (bag) {
                if (pressed&(LEFT|RIGHT)) {
                    menu.tab=(menu.tab+((pressed&LEFT)?TABS-1:1))%TABS;
                    menu.row=0;
                }
                int rows=menu_count(menu.tab);
                if (pressed&(UP|DOWN)) menu.row=(menu.row+((pressed&UP)?rows-1:1))%rows;
                if (pressed&A) {
                    Menu action=menu;
                    if (menu.tab==FIRE && pack.product) action.tab=FINISH;
                    job=(Request){.kind=ACTION,.survival=true,.pack=pack,.state=state,
                        .player=player,.ox=ox,.oy=oy,.oz=oz,.menu=action,.started=now};
                    xQueueSend(jobs,&job,portMAX_DELAY);
                    busy=true;
                    worst=0;
                }
                f.pattern=3;
                bag_screen(f.pixels,WIDTH,&pack,menu,status);
                xQueueSend(ready,&f,portMAX_DELAY);
                vTaskDelay(1);
                continue;
            }
            if (exploring && !survival && chooser<0 && (pressed&SELECT) && (keys&B)) {
                mining=(Mining){0};
                chooser=0;
                while (chooser+1<build_count() && build_choice(chooser)!=bar.blocks[bar.slot]) chooser++;
                jump=false;
                debt=0;
                pressed=0;
            }
            if (chooser>=0) {
                if (pressed&(LEFT|RIGHT))
                    bar.slot=(bar.slot+((pressed&LEFT)?BAR_SIZE-1:1))%BAR_SIZE;
                if (pressed&(UP|DOWN))
                    chooser=(chooser+((pressed&UP)?build_count()-1:1))%build_count();
                if (pressed&A) {
                    build_assign(&bar,build_choice(chooser));
                    if (disk) {
                        job=(Request){.kind=SAVE_BAR,.bar=bar,.started=now};
                        xQueueSend(jobs,&job,portMAX_DELAY);
                        busy=true;
                    }
                    chooser=-1;
                } else if (pressed&(B|SELECT)) chooser=-1;
                if (chooser>=0) {
                    f.pattern=3;
                    build_ui(f.pixels,WIDTH,&bar,chooser);
                    xQueueSend(ready,&f,portMAX_DELAY);
                    vTaskDelay(1);
                    continue;
                }
                pressed=0;
                last_frame=now;
            }
            if (exploring && !survival && (pressed&SELECT)) {
                hover=!hover;
                player.speed[1]=0;
                jump=false;
            }
            // The terrain worker copies active animations when staging an edit.
            // Do not mutate ages while that snapshot is in use.
            if (!busy) for (unsigned i=0;i<w->slide_count;i++)
                if (sand_offset(w->slides[i])>0) w->slides[i].age+=dt;
            if (!walking || (pressed&SELECT)) mining=(Mining){0};
            unsigned building=BRICK;
            Hit target;
            bool selected=false;
            if (walking) {
                if (!(pressed&(SELECT|MENU)) && !(busy && job.kind!=SHIFT && job.kind!=SIMULATE)) debt+=now-last_frame;
                bool modifier=keys&B;
                float drive=!!(keys&UP)-!!(keys&DOWN);
                float steer=!!(keys&RIGHT)-!!(keys&LEFT);
                if (pressed&A) {
                    if (modifier && survival) slot=(slot+1)%BAR_SIZE;
                    else if (modifier) bar.slot=(bar.slot+1)%BAR_SIZE;
                    else jump=true;
                }
                while (debt>=50000) {
                    Motion m={modifier?0:drive,modifier?steer:0,
                              modifier?0:steer,modifier?drive:0,jump};
                    if (survival && !pack.food) { m.forward*=.55f; m.side*=.55f; }
                    bool wet=!hover && player_wet(w,&player);
                    if (wet && !modifier && (keys&A)) m.jump=true;
                    if (exploring && hover) {
                        float lift=modifier?((keys&(UP|DOWN|LEFT|RIGHT|A|R|L))?0:-1):!!(keys&A);
                        player_hover(w,&player,m,lift);
                    } else player_step(w,&player,m);
                    if (survival) {
                        if (burn) burn--;
                        if (!burn && player_hot(w,&player)) {
                            state.life.hp=state.life.hp>4?state.life.hp-4:0;
                            dead=!state.life.hp;
                            hurt=true; burn=10;
                        }
                        float feet=oy+player.pos[1];
                        if (wet || feet>peak) peak=feet;
                        if (player.grounded) {
                            if (fall_damage(&state.life,peak-feet)) hurt=true;
                            if (!state.life.hp) dead=true;
                            peak=feet;
                        }
                    }
                    jump=false;
                    debt-=50000;
                }
                camera=eyes(&player);
                selected=pick(w,camera,5.f,&target);
                if (!(keys&L)) sampled=false;
                if (exploring && !survival && modifier && (keys&L)) sampled=true;
                if (exploring && !survival && modifier && (pressed&L)) {
                    pressed&=~(L|R);
                    if (selected && build_assign(&bar,target.material) && disk) {
                        job=(Request){.kind=SAVE_BAR,.bar=bar,.started=now};
                        xQueueSend(jobs,&job,portMAX_DELAY);
                        busy=true;
                    }
                }
                building=survival?hotbar[slot]:bar.blocks[bar.slot];
                if (survival && modifier && building==EARTH) building=WET_SPONGE;
                if (survival && modifier && building==ROCK) building=COBBLE;
                if (survival && modifier && building==LOG) building=OBSIDIAN;
                if (survival && modifier && building==SAND) building=GRAVEL;
                if (survival && modifier && building==TORCH_ITEM) building=SPONGE;
                if (building==TORCH_ITEM) building=TORCH;
                if (modifier && building==BRICK) building=SLAB;
                // A sample chord owns L until release. A quick tap can swing
                // but never bypasses the timer, even in walking demos.
                bool placing=pressed&R;
                bool aim=!sampled && selected && (keys&L) &&
                         !(keys&R) && !placing && !dead && now>=next_dig;
                bool dig=false;
                if (!busy) {
                    if (!sampled && (pressed&L) && !placing) swing_start=now;
                    if (aim && !mining.required) swing_start=now;
                    dig=mine_tick(&mining,survival?&pack:NULL,aim?&target:NULL,(int)(dt*1000));
                    if (dig && survival && (target.material==ROCK || target.material==COPPER))
                        pick_after=now+100000;
                }
                if (exploring && !busy) {
                    int dx=frontier_shift(player.pos[0]), dz=frontier_shift(player.pos[2]);
                    int dy=frontier_vertical(oy,player.pos[1]);
#ifdef CONFIG_MC_WORLD_TEST
                    if (tested && job.kind==CHANGE && job.ok) { dx=0; dy=-SECTION; dz=0; }
#endif
                    if (ox+dx < -LIMIT || ox+dx>LIMIT-SX) dx=0;
                    if (oz+dz < -LIMIT || oz+dz>LIMIT-SZ) dz=0;
                    int take=survival && now>=pick_after?pickup_index(&state,&player,ox,oy,oz):-1;
                    if (survival && hurt && !dead) {
                        job=(Request){.kind=ACTION,.survival=true,.pack=pack,.state=state,
                            .menu={CHECKPOINT,0},.started=now};
                        hurt=false;
                        busy=true;
                        xQueueSend(jobs,&job,portMAX_DELAY);
                    } else if (!dead && (dx || dy || dz || dig || placing)) {
                        job=(Request){.kind=(dx||dy||dz)?SHIFT:CHANGE,.src=w,.dst=stage,
                            .player=player,.ox=ox,.oy=oy,.oz=oz,.dx=dx,.dy=dy,.dz=dz,.place=placing,
                            .survival=survival,.pack=pack,.state=state,.material=building,.started=now};
                        xQueueSend(jobs,&job,portMAX_DELAY);
                        busy=true;
                        worst=0;
                    }
                    else if (!dead && take>=0) {
                        job=(Request){.kind=ACTION,.survival=true,.pack=pack,.state=state,
                            .menu={PICKUP,take},.started=now};
                        busy=true;
                        xQueueSend(jobs,&job,portMAX_DELAY);
                    } else if (pending && !dead && !mining.required && ((pending&FLOW_DRAIN) || !(keys&(L|R)))) {
                        unsigned due=pending&(FLOW_DRAIN|(now>=water_at?FLOW_WATER:0)|
                                              (now>=lava_at?FLOW_LAVA:0));
                        if (due) {
                            if (due&FLOW_WATER) water_at=now+250000;
                            if (due&FLOW_LAVA) lava_at=now+1500000;
                            job=(Request){.kind=SIMULATE,.survival=survival,.state=state,.pack=pack,
                                .src=w,.dst=stage,.ox=ox,.oy=oy,.oz=oz,.player=player,
                                .due=due,.started=now};
                            busy=true; worst=0;
                            xQueueSend(jobs,&job,portMAX_DELAY);
                        }
                    }
                } else if (!exploring && !busy && (dig || placing)) {
                    int64_t edit_start=esp_timer_get_time();
                    mining=(Mining){0};
                    next_dig=now+120000;
                    if (edit(w,stage,&player,placing,building)) {
                        World *tmp=w; w=stage; stage=tmp;
                        if (placing) swing_start=now;
                        if (!placing && selected)
                            burst=(Debris){target.cell[0]+.5f,
                                target.cell[1]+block_height(target.material)*.5f,
                                target.cell[2]+.5f,0,target.material};
                        selected=pick(w,camera,5.f,&target);
                        ESP_LOGI("edit","mesh_us=%u quads=%u",
                                 (unsigned)(esp_timer_get_time()-edit_start),w->count);
                    }
                }
            } else {
                if (keys&255u) automatic=false;
                if (automatic) camera=camera_path(scene,(now-origin)*.000001f);
                else fly(&camera,keys,dt);
            }
            int64_t t=esp_timer_get_time();
            water_tick((unsigned)(now/180000));
            daylight(survival?sunlight(state.life.clock):255);
            f.stats=render(w,camera,WIDTH,f.pixels,depth);
            if (walking) {
                fragments(camera,WIDTH,f.pixels,depth,burst);
                if (selected && !falling_at(w,target.cell[0],target.cell[2])) {
                    unsigned cracks=mine_cracks(&mining);
#ifdef CONFIG_MC_WORLD_TEST
                    if (cracks && !busy) strikes++;
#endif
                    target_face(camera,WIDTH,f.pixels,depth,target.cell,target.normal,cracks,target.material);
                    if (cracks) strike_chips(camera,WIDTH,f.pixels,depth,target.distance,
                                             target.material,mining.elapsed);
                }
                if (exploring) {
                    altitude(f.pixels,oy+(int)floorf(player.pos[1]),hover);
                    uint16_t state=busy?0xffe0:fault?0xf800:disk?0x07e0:0x07ff;
                    for (int y=0;y<4;y++) for (int x=0;x<4;x++)
                        f.pixels[(4+y)*WIDTH+x+28]=state;
                }
                float swing=now-swing_start<240000?sinf((now-swing_start)*.00001308997f):0;
                if (mining.required) swing=fabsf(sinf(mining.elapsed*.01309f));
                unsigned held_id=building==KILN?FURNACE:building;
                unsigned shown_id=(building==GRAVEL || building==SPONGE || building==WET_SPONGE || building==COBBLE || building==OBSIDIAN)?building:hotbar[slot];
                bool empty=survival && (!pack.qty[shown_id] || (building==KILN && state.kiln.mat));
                if (empty || mining.required) {
                    int tool=survival?mine_tool(&pack,mining.material):0;
                    strike_hand(f.pixels,WIDTH,tool?tool-WOOD_PICK+1:0,swing);
                } else held_block(f.pixels,WIDTH,held_id,swing);
                if (mining.required) for (int x=0;x<30;x++)
                    f.pixels[68*WIDTH+WIDTH/2-15+x]=
                        x*mining.required<30*mining.elapsed?0xffec:0x1082;

                if (survival) {
                    for (int i=0;i<MAX_DROPS;i++) {
                        Change c=state.drops[i];
                        if (c.mat) marker(camera,WIDTH,f.pixels,depth,(c.x-ox)+.5f,
                            c.y-oy+.5f,(c.z-oz)+.5f,items[c.mat].color);
                    }
                    Pack shown=pack;
                    if (state.kiln.mat) shown.qty[KILN]=0;
                    bag_hud(f.pixels,WIDTH,&shown,slot,shown_id,status);
                    for (int y=11;y<15;y++) for (int x=0;x<40;x++)
                        f.pixels[y*WIDTH+WIDTH-42+x]=x<2*state.life.hp?0xf986:0x1082;
                }
                else build_ui(f.pixels,WIDTH,&bar,-1);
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
#ifdef CONFIG_MC_WORLD_TEST
    virtual_bus=xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(virtual_bus ? ESP_OK : ESP_ERR_NO_MEM);
#endif
    lcd_init();
    ESP_LOGI("bench","psram=%u view=%dx%d",(unsigned)esp_psram_get_size(),WIDTH,VIEW_H);

    available=xQueueCreate(2,sizeof(uint16_t *));
    ready=xQueueCreate(1,sizeof(Frame));
    ESP_ERROR_CHECK(available && ready ? ESP_OK : ESP_ERR_NO_MEM);
    for (int i=0;i<2;i++) {
        uint16_t *color=heap_caps_malloc(BUFFER_BYTES,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        ESP_ERROR_CHECK(color ? ESP_OK : ESP_ERR_NO_MEM);
        xQueueSend(available,&color,portMAX_DELAY);
    }
    jobs=xQueueCreate(1,sizeof(Request));
    finished=xQueueCreate(1,sizeof(Request));
    ESP_ERROR_CHECK(jobs && finished ? ESP_OK : ESP_ERR_NO_MEM);
#ifdef CONFIG_MC_SD_PROBE
    if (mount_card()) launch(sd_probe,"sd",5120,2,0,NULL);
#endif
    launch(terrain,"terrain",8192,2,0,NULL);
    launch(display,"lcd",6144,5,0,NULL);
    launch(draw,"voxel",12288,4,1,&renderer);
    launch(buttons,"keys",3072,6,0,NULL);

}
