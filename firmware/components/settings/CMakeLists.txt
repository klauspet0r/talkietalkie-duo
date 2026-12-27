idf_component_register(SRCS "settings.c" "usb_commands.c" "usb.c"
                       INCLUDE_DIRS "include"
                       REQUIRES frame
                       PRIV_REQUIRES nvs_flash json mbedtls esp_app_format esp_driver_usb_serial_jtag)
