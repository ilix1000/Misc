idf_component_register(SRCS "main.c"
                       INCLUDE_DIRS "."
                       REQUIRES u8g2 esp_driver_i2c esp_driver_gpio esp_driver_spi
                                fatfs sdmmc app_update esp_partition nvs_flash esp_timer)
