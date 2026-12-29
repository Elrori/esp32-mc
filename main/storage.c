#include "sdkconfig.h"

#include "driver/sdspi_host.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#ifdef CONFIG_MC_WORLD_TEST
#include "driver/sdmmc_host.h"
#endif

bool mount_card(void)
{
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = SPI3_HOST;
    spi_bus_config_t bus = {
        .mosi_io_num=17, .miso_io_num=16, .sclk_io_num=18,
        .quadwp_io_num=-1, .quadhd_io_num=-1, .max_transfer_sz=4096
    };
    sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot.host_id = SPI3_HOST;
    slot.gpio_cs = 15;
    esp_vfs_fat_sdmmc_mount_config_t cfg = {.max_files=2,.format_if_mount_failed=false};
    static sdmmc_card_t *card;
    if (card) return true;
    esp_err_t err=spi_bus_initialize(SPI3_HOST,&bus,SPI_DMA_CH_AUTO);
    if (err==ESP_OK) err=esp_vfs_fat_sdspi_mount("/sd",&host,&slot,&cfg,&card);
    if (err!=ESP_OK) {
        ESP_LOGW("sd","mount failed: %s",esp_err_to_name(err));
        card=NULL;
        spi_bus_free(SPI3_HOST);
#ifdef CONFIG_MC_WORLD_TEST
        // Only for a separate CI retry with a virtual SDMMC slot.
        sdmmc_host_t native=SDMMC_HOST_DEFAULT();
        sdmmc_slot_config_t pins=SDMMC_SLOT_CONFIG_DEFAULT();
        pins.width=1;
        pins.clk=18; pins.cmd=17; pins.d0=16;
        ESP_LOGW("sd","CI retry via virtual SDMMC");
        return esp_vfs_fat_sdmmc_mount("/sd",&native,&pins,&cfg,&card)==ESP_OK;
#else
        return false;
#endif
    }
    return true;
}
#ifdef CONFIG_MC_SD_PROBE
void sd_probe(void *arg)
{
    FILE *f=fopen("/sd/bench.bin","rb");
    if (!f) ESP_LOGW("sd","no /sd/bench.bin, probe disabled");
    static uint8_t data[4096];
    unsigned n=0;
    int worst=0;
    while (f) {
        int64_t start=esp_timer_get_time();
        size_t bytes=fread(data,1,sizeof(data),f);
        if (bytes==0) {
            if (ferror(f) || ftell(f)<=0) break;
            rewind(f);
        } else {
            int us=(int)(esp_timer_get_time()-start);
            if (us>worst) worst=us;
            if (++n%250==0) {
                ESP_LOGI("sd","reads=%u worst_us=%d",n,worst);
                worst=0;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    if (f) fclose(f);

    vTaskDelete(NULL);
}
#endif
