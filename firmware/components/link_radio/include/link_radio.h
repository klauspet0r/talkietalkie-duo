#pragma once
/* Straight to the other box by ESP-NOW, without router or internet. */

#include "frame.h"
#include "link.h"

/* `keys` must stay valid. Start it after wifi_start(). */
const duo_link_t *link_radio(const frame_keys_t *keys);
