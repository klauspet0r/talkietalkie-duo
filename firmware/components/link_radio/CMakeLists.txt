idf_component_register(SRCS "link_radio.c" "transfer.c"
                       INCLUDE_DIRS "include"
                       REQUIRES frame link
                       PRIV_REQUIRES esp_wifi esp_timer esp_hw_support)
