idf_component_register(SRCS "link_broker.c"
                       INCLUDE_DIRS "include"
                       REQUIRES frame link
                       PRIV_REQUIRES mqtt mbedtls)
