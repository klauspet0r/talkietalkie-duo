idf_component_register(SRCS "board.c" "audio.c" "expander.c" "light.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES esp_driver_i2c esp_driver_i2s)
