idf_component_register(SRCS "app.c" "lcd.c" "output.c" "storage.c" "world.c" "player.c" "frontier.c" "survival.c" "bag.c" "render.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES esp_driver_gpio esp_driver_spi esp_driver_sdspi esp_driver_sdmmc
                                     esp_timer esp_psram fatfs sdmmc)
