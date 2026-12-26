idf_component_register(SRCS "link_lan.c"
                       INCLUDE_DIRS "include"
                       REQUIRES frame link
                       PRIV_REQUIRES esp_netif esp_timer lwip)
