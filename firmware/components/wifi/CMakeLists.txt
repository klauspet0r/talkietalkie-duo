idf_component_register(SRCS "wifi.c" "hotspot.c" "portal.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES settings esp_wifi esp_netif esp_event esp_http_server esp_timer lwip)
