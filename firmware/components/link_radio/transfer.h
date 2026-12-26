#pragma once
/* Splits a frame into radio packets and rebuilds it (docs/PROTOCOL.md). Plain C, testable on a PC. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "frame.h"

#define RADIO_CHANNELS 13
#define RADIO_HEADER    18
#define RADIO_FRAGMENT  1400 /* starting value, to be confirmed by spike #3 */
#define RADIO_PACKET    (RADIO_HEADER + RADIO_FRAGMENT)
#define RADIO_FRAGMENTS ((FRAME_MAX_BYTES + RADIO_FRAGMENT - 1) / RADIO_FRAGMENT)
#define RADIO_BITS      128 /* bytes, one bit per fragment */

_Static_assert(RADIO_FRAGMENTS <= RADIO_BITS * 8, "one status must cover a whole frame");

typedef struct {
    uint32_t transfer;
    uint16_t count;
} transfer_t;

int transfer_count(size_t frame_len);
/* Fragment `index` of a frame as a packet. Returns the packet length. */
size_t transfer_data(uint8_t *packet, const uint8_t radio[8], transfer_t t, const uint8_t *frame, size_t len, int index);
/* True if the packet is a status for `t`. Adds what arrived to `arrived`. */
bool transfer_read_status(const uint8_t *packet, size_t len, const uint8_t radio[8], transfer_t t, uint8_t arrived[RADIO_BITS]);
uint8_t transfer_channel(transfer_t t, const uint8_t arrived[RADIO_BITS]);
bool transfer_has(const uint8_t bits[RADIO_BITS], int index);

typedef struct {
    uint8_t *frame; /* room for FRAME_MAX_BYTES */
    transfer_t t;
    bool open;      /* some fragments are still missing */
    uint16_t have;
    size_t len;
    uint8_t arrived[RADIO_BITS];
} assembly_t;

typedef enum {
    PACKET_IGNORED,
    PACKET_STORED,
    PACKET_COMPLETE, /* the frame is in assembly_t: hand it over, then answer with a status */
    PACKET_REPEATED, /* already had it: only answer with a status */
} packet_result_t;

/* With `small_only` only frames of a single fragment are taken. */
packet_result_t assembly_add(assembly_t *a, const uint8_t radio[8], const uint8_t *packet, size_t len, bool small_only);
/* What arrived so far, as a packet. Returns the packet length. */
size_t assembly_status(const assembly_t *a, const uint8_t radio[8], uint8_t *packet, uint8_t channel);
