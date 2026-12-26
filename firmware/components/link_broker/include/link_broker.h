#pragma once
/* To the other box through an MQTT broker. The broker only ever sees sealed frames. */

#include "frame.h"
#include "link.h"

/* An empty `uri` means the default broker, empty `user` and `password` no login. Everything must
 * stay valid. Start it after the network stack. */
const duo_link_t *link_broker(const frame_keys_t *keys, const char *uri, const char *user, const char *password);
