if(IDF_VERSION_MAJOR GREATER 5 OR (IDF_VERSION_MAJOR EQUAL 5 AND IDF_VERSION_MINOR GREATER_EQUAL 3))
    set(pn5180_fwu_driver_requires esp_driver_spi esp_driver_gpio)
else()
    set(pn5180_fwu_driver_requires "")
endif()

idf_component_register(
    SRCS "src/pn5180_fwu.c"
         "src/pn5180_fwu_protocol.c"
    INCLUDE_DIRS "include"
    REQUIRES driver ${pn5180_fwu_driver_requires}
    PRIV_REQUIRES esp_timer
)

# The firmware image of the PN5180 is not part of the repository, it is made from the file of
# NXP with tools/prepare_firmware.py. Without the image the reader works with the firmware that
# is already in the chip.
if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/src/pn5180_fw_image.c")
    target_sources(${COMPONENT_LIB} PRIVATE "src/pn5180_fw_image.c")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE CONFIG_PN5180_FIRMWARE_IMAGE_AVAILABLE=1)
endif()
