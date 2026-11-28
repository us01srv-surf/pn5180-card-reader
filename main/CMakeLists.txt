if(IDF_VERSION_MAJOR GREATER 5 OR (IDF_VERSION_MAJOR EQUAL 5 AND IDF_VERSION_MINOR GREATER_EQUAL 3))
    set(main_driver_requires esp_driver_spi esp_driver_gpio esp_driver_usb_serial_jtag esp_driver_uart)
else()
    set(main_driver_requires "")
endif()

idf_component_register(
    SRCS "main.c"
         "commands.c"
         "console.c"
         "reader.c"
         "capture.c"
    INCLUDE_DIRS "."
    REQUIRES pn5180 cardreader emv pn5180_fwu readerdata settings storage network download
             driver ${main_driver_requires}
             esp_timer esp_common log freertos json nvs_flash
)
