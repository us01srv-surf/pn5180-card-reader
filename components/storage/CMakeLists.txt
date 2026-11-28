idf_component_register(
    SRCS "src/storage.c"
    INCLUDE_DIRS "include"
    REQUIRES fatfs sdmmc driver esp_driver_spi readerdata
)
