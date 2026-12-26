idf_component_register(SRCS "main.c" "app.c" "loopback.c"
                       REQUIRES board frame link mailbox router settings voice esp_app_format esp_timer)
