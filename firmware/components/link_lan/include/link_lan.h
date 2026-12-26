#pragma once
/* Straight to the other box over the home network. */

#include "frame.h"
#include "link.h"

/* `keys` must stay valid. `connected` tells whether this box has joined a network, normally
 * wifi_connected(). Start it after the network stack. */
const duo_link_t *link_lan(const frame_keys_t *keys, bool (*connected)(void));
