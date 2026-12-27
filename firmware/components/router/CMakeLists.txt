idf_component_register(SRCS "router.c"
                       INCLUDE_DIRS "include"
                       REQUIRES frame link
                       PRIV_REQUIRES mailbox)
