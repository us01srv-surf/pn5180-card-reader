idf_component_register(
    SRCS "src/download.c"
    INCLUDE_DIRS "include"
    REQUIRES soc esp_driver_gpio freertos esp_common
)
