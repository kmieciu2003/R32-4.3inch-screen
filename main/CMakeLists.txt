set(srcs "main.c" "app.c" "sim.c" "log_task.c")
if(R32_SOURCE STREQUAL "car")
    list(APPEND srcs "can_task.c")
endif()
idf_component_register(SRCS ${srcs} INCLUDE_DIRS "."
                       REQUIRES board app car vag sdlog settings ui lvgl esp_lvgl_port esp_timer esp_app_format esp_driver_twai)
if(R32_SOURCE STREQUAL "sim")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE R32_SIM=1)
endif()
