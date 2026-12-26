#pragma once
/* Plays the other box, for trying out a single one: every message comes straight back. */

#include "link.h"

const duo_link_t *loopback_link(const uint8_t secret[32]);
