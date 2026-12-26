idf_component_register(SRCS "main.c" "app.c"
                       REQUIRES board frame link link_broker link_lan link_radio mailbox router settings
                                voice wifi esp_app_format esp_timer nvs_flash)
