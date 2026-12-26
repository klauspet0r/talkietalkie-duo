#include "transfer.h"

#include <string.h>

enum { KIND_DATA = 0, KIND_STATUS = 1 };

typedef struct {
    transfer_t t;
    uint8_t kind;
    uint16_t index;
} header_t;

static void put_header(uint8_t *packet, const uint8_t radio[8], header_t h)
{
    memcpy(packet, radio, 8);
    for (int i = 0; i < 4; i++) packet[8 + i] = (uint8_t)(h.t.transfer >> (8 * i));
    packet[12] = h.kind;
    packet[13] = 0;
    packet[14] = (uint8_t)h.index;
    packet[15] = (uint8_t)(h.index >> 8);
    packet[16] = (uint8_t)h.t.count;
    packet[17] = (uint8_t)(h.t.count >> 8);
}

static bool get_header(const uint8_t *packet, size_t len, const uint8_t radio[8], header_t *h)
{
    if (len <= RADIO_HEADER || len > RADIO_PACKET || memcmp(packet, radio, 8) != 0 || packet[13] != 0) return false;
    h->t.transfer = 0;
    for (int i = 0; i < 4; i++) h->t.transfer |= (uint32_t)packet[8 + i] << (8 * i);
    h->kind = packet[12];
    h->index = packet[14] | packet[15] << 8;
    h->t.count = packet[16] | packet[17] << 8;
    return h->t.count >= 1 && h->t.count <= RADIO_FRAGMENTS;
}

int transfer_count(size_t frame_len)
{
    return (frame_len + RADIO_FRAGMENT - 1) / RADIO_FRAGMENT;
}

uint8_t transfer_channel(transfer_t t, const uint8_t arrived[RADIO_BITS])
{
    uint8_t channel = arrived[0] >> 4;
    return t.count == 1 && transfer_has(arrived, 0) && channel <= RADIO_CHANNELS ? channel : 0;
}

bool transfer_has(const uint8_t bits[RADIO_BITS], int index)
{
    return bits[index / 8] >> (index % 8) & 1;
}

size_t transfer_data(uint8_t *packet, const uint8_t radio[8], transfer_t t, const uint8_t *frame, size_t len, int index)
{
    size_t from = (size_t)index * RADIO_FRAGMENT;
    size_t size = len - from < RADIO_FRAGMENT ? len - from : RADIO_FRAGMENT;
    put_header(packet, radio, (header_t){t, KIND_DATA, index});
    memcpy(packet + RADIO_HEADER, frame + from, size);
    return RADIO_HEADER + size;
}

bool transfer_read_status(const uint8_t *packet, size_t len, const uint8_t radio[8], transfer_t t, uint8_t arrived[RADIO_BITS])
{
    header_t h;
    if (!get_header(packet, len, radio, &h) || h.kind != KIND_STATUS || h.t.transfer != t.transfer
        || h.t.count != t.count || h.index % 8 != 0) return false;
    size_t bytes = len - RADIO_HEADER, first = h.index / 8;
    if (bytes > RADIO_BITS || first > RADIO_BITS - bytes) return false;
    for (size_t i = 0; i < bytes; i++) arrived[first + i] |= packet[RADIO_HEADER + i];
    return true;
}

packet_result_t assembly_add(assembly_t *a, const uint8_t radio[8], const uint8_t *packet, size_t len, bool small_only)
{
    header_t h;
    if (!get_header(packet, len, radio, &h) || h.kind != KIND_DATA || h.index >= h.t.count) return PACKET_IGNORED;
    size_t size = len - RADIO_HEADER, from = (size_t)h.index * RADIO_FRAGMENT;
    bool last = h.index == h.t.count - 1;
    if ((!last && size != RADIO_FRAGMENT) || from + size > FRAME_MAX_BYTES) return PACKET_IGNORED;
    if (small_only && h.t.count > 1) return PACKET_IGNORED;

    if (h.t.transfer != a->t.transfer || h.t.count != a->t.count) {
        uint8_t *frame = a->frame;
        *a = (assembly_t){.frame = frame, .t = h.t, .open = true};
    } else if (!a->open) {
        return PACKET_REPEATED;
    }
    if (transfer_has(a->arrived, h.index)) return PACKET_STORED;
    memcpy(a->frame + from, packet + RADIO_HEADER, size);
    a->arrived[h.index / 8] |= 1 << (h.index % 8);
    if (last) a->len = from + size;
    if (++a->have < a->t.count) return PACKET_STORED;
    a->open = false;
    return PACKET_COMPLETE;
}

size_t assembly_status(const assembly_t *a, const uint8_t radio[8], uint8_t *packet, uint8_t channel)
{
    size_t bytes = (a->t.count + 7) / 8;
    put_header(packet, radio, (header_t){a->t, KIND_STATUS, 0});
    memcpy(packet + RADIO_HEADER, a->arrived, bytes);
    /* Only a single fragment leaves the high nibble free for the channel hint. */
    if (a->t.count == 1) packet[RADIO_HEADER] |= channel << 4;
    return RADIO_HEADER + bytes;
}
