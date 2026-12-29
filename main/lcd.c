#include "lcd.h"
#include "output.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/task.h"
#include <string.h>

enum { DC=9, RST=13, BL=14, ROWS=8, BYTES=LCD_W*ROWS*2 };
_Static_assert(LCD_H % ROWS == 0, "partial DMA strip");
_Static_assert(LCD_W + CONFIG_MC_X_GAP <=
#ifdef CONFIG_MC_LANDSCAPE
               320
#else
               240
#endif
               , "column window exceeds panel memory");
_Static_assert(LCD_H + CONFIG_MC_Y_GAP <=
#ifdef CONFIG_MC_LANDSCAPE
               240
#else
               320
#endif
               , "row window exceeds panel memory");

static spi_device_handle_t spi;
static uint16_t *strip[2];
static spi_transaction_t tx[2];

static void send_bytes(int dc, const uint8_t *bytes, int len)
{
    gpio_set_level(DC, dc);
    spi_transaction_t t = {.length=len*8, .tx_buffer=bytes};
    ESP_ERROR_CHECK(spi_device_polling_transmit(spi,&t));
}

static void cmd(uint8_t op, const uint8_t *data, int len)
{
    send_bytes(0,&op,1);
    if (len) send_bytes(1,data,len);
}
#define WRITE(op, ...) cmd(op, (uint8_t[]){__VA_ARGS__}, sizeof((uint8_t[]){__VA_ARGS__}))

void lcd_init(void)
{
    gpio_config_t pins = {
        .pin_bit_mask=(1ULL<<DC)|(1ULL<<RST)|(1ULL<<BL), .mode=GPIO_MODE_OUTPUT
    };
    ESP_ERROR_CHECK(gpio_config(&pins));
    gpio_set_level(BL,1);
    spi_bus_config_t bus = {
        .mosi_io_num=11, .miso_io_num=-1, .sclk_io_num=12,
        .quadwp_io_num=-1, .quadhd_io_num=-1, .max_transfer_sz=BYTES
    };
    spi_device_interface_config_t dev = {
        .clock_speed_hz=CONFIG_MC_LCD_MHZ*1000000, .spics_io_num=10,
        .mode=CONFIG_MC_SPI_MODE, .queue_size=2, .flags=SPI_DEVICE_HALFDUPLEX
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST,&bus,SPI_DMA_CH_AUTO));
    ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST,&dev,&spi));
    for (int i=0;i<2;i++) {
        strip[i]=heap_caps_malloc(BYTES,MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA);
        ESP_ERROR_CHECK(strip[i] ? ESP_OK : ESP_ERR_NO_MEM);
        tx[i].tx_buffer=strip[i];
        tx[i].length=BYTES*8;
    }
    gpio_set_level(RST,0);
    vTaskDelay(pdMS_TO_TICKS(20));
    gpio_set_level(RST,1);
    vTaskDelay(pdMS_TO_TICKS(120));
    cmd(0x11,NULL,0);
    vTaskDelay(pdMS_TO_TICKS(120));
    uint8_t direction=0;
#ifdef CONFIG_MC_LANDSCAPE
    direction=0x60;
#ifdef CONFIG_MC_ROTATE_OTHER
    direction=0xa0;
#endif
#endif
#ifdef CONFIG_MC_BGR
    direction|=8;
#endif
    WRITE(0x36,direction);
#ifdef CONFIG_MC_LANDSCAPE
    WRITE(0x3a,0x55);
#else
    // Electrical settings for the 1.54 inch ZJY square panel only.
    WRITE(0x3a,0x05);
    WRITE(0xb2,12,12,0,0x33,0x33);
    WRITE(0xb7,0x35);
    WRITE(0xbb,0x32);
    WRITE(0xc2,1);
    WRITE(0xc3,0x15);
    WRITE(0xc4,0x20);
    WRITE(0xc6,0x0f);
    WRITE(0xd0,0xa4,0xa1);
    WRITE(0xe0,0xd0,8,14,9,9,5,0x31,0x33,0x48,0x17,0x14,0x15,0x31,0x34);
    WRITE(0xe1,0xd0,8,14,9,9,0x15,0x31,0x33,0x48,0x17,0x14,0x15,0x31,0x34);
#endif
#ifdef CONFIG_MC_INVERT
    cmd(0x21,NULL,0);
#else
    cmd(0x20,NULL,0);
#endif
    cmd(0x13,NULL,0);
    cmd(0x29,NULL,0);
    int khz=0;
    ESP_ERROR_CHECK(spi_device_get_actual_freq(spi,&khz));
    ESP_LOGI("lcd","%dx%d madctl=0x%02x mode=%d request=%dMHz actual=%dkHz strip=%d",
             LCD_W,LCD_H,direction,CONFIG_MC_SPI_MODE,CONFIG_MC_LCD_MHZ,khz,BYTES);
}

static void complete(int slot)
{
    spi_transaction_t *result=NULL;
    ESP_ERROR_CHECK(spi_device_get_trans_result(spi,&result,portMAX_DELAY));
    ESP_ERROR_CHECK(result==&tx[slot] ? ESP_OK : ESP_ERR_INVALID_STATE);
}

void lcd_present(const uint16_t *pixels, unsigned pattern, unsigned frame)
{
    const int x=CONFIG_MC_X_GAP, y=CONFIG_MC_Y_GAP, x1=x+LCD_W-1, y1=y+LCD_H-1;
    WRITE(0x2a,x>>8,x,x1>>8,x1&255);
    WRITE(0x2b,y>>8,y,y1>>8,y1&255);
    cmd(0x2c,NULL,0);
    gpio_set_level(DC,1);
    // The display task owns SPI2 exclusively. No polling while DMA is queued.
    for (int n=0;n<LCD_H/ROWS;n++) {
        int slot=n&1;
        if (n>=2) complete(slot);
        for (int i=0;i<ROWS;i++)
            output_row(strip[slot]+i*LCD_W,pixels,LCD_W,n*ROWS+i,pattern,frame);
        ESP_ERROR_CHECK(spi_device_queue_trans(spi,&tx[slot],portMAX_DELAY));
    }
    complete((LCD_H/ROWS-2)&1);
    complete((LCD_H/ROWS-1)&1);
    gpio_set_level(BL,0);
}
