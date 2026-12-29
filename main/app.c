#include "lcd.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_psram.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void sd_probe(void *arg);

void app_main(void)
{
    lcd_init();
    ESP_LOGI("bench","psram=%u",(unsigned)esp_psram_get_size());
#ifdef CONFIG_MC_SD_PROBE
    ESP_ERROR_CHECK(xTaskCreate(sd_probe,"sd",4096,NULL,1,NULL)==pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
#endif
    int64_t start=esp_timer_get_time();
    unsigned count=0;
    for (unsigned n=0;;++n) {
        lcd_present(NULL,n<100?1:2,n);
        int64_t now=esp_timer_get_time();
        ++count;
        if (now-start>=5000000) {
            ESP_LOGI("bench","dma_fps=%.2f",count*1e6/(now-start));
            count=0;
            start=now;
        }
        vTaskDelay(1);
    }
}
