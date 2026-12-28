idf_component_register(SRCS "main.c" "app.c" "sim.c" INCLUDE_DIRS "."
                       REQUIRES board app car vag settings ui lvgl esp_lvgl_port esp_timer esp_app_format)
