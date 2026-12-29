idf_component_register(SRCS "app.c" "lcd.c" "output.c" "storage.c" "world.c" "player.c" "frontier.c" "survival.c" "bag.c" "render.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES esp_driver_gpio esp_driver_spi esp_driver_sdspi esp_driver_sdmmc
                                     esp_timer esp_psram fatfs sdmmc)

if(DEFINED MC_ATLAS AND NOT "${MC_ATLAS}" STREQUAL "")
    configure_file("${MC_ATLAS}" "${CMAKE_CURRENT_BINARY_DIR}/local_tiles.inc" COPYONLY)
    target_include_directories(${COMPONENT_LIB} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE MC_CUSTOM_TILES=1)
endif()
