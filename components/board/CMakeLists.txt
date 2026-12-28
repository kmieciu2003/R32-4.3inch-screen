idf_component_register(SRCS "board.c" "ch422g.c" INCLUDE_DIRS "."
                       REQUIRES esp_lcd esp_lcd_touch
                       PRIV_REQUIRES esp_driver_gpio esp_driver_i2c esp_driver_spi esp_driver_sdspi fatfs sdmmc vfs)
