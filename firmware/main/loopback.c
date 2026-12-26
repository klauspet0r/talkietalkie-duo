#include "loopback.h"

#include <stdlib.h>

#include "frame.h"

static frame_keys_t s_other;
static duo_link_rx_cb s_on_frame;
static void *s_ctx;

static bool start(duo_link_rx_cb on_frame, void *ctx)
{
    s_on_frame = on_frame;
    s_ctx = ctx;
    return true;
}

static bool ready(void)
{
    return true;
}

static void reply(frame_type_t type, uint64_t id, const uint8_t *body, size_t len)
{
    size_t cap = len + FRAME_HEADER_BYTES + FRAME_TAG_BYTES;
    uint8_t *frame = malloc(cap);
    if (!frame) return;
    size_t sealed = frame_seal(&s_other, type, id, body, len, frame, cap);
    if (sealed) s_on_frame(DUO_PATH_RADIO, frame, sealed, s_ctx);
    free(frame);
}

static bool send(const uint8_t *frame, size_t frame_len)
{
    static const uint8_t ANSWER = 1;
    frame_type_t type;
    uint64_t id;
    size_t len;
    uint8_t *body = malloc(frame_len);
    if (!body) return false;
    if (frame_open(&s_other, frame, frame_len, &type, &id, body, frame_len, &len)) {
        if (type == FRAME_VOICE) {
            reply(FRAME_CONFIRM, id, NULL, 0);
            reply(FRAME_VOICE, id, body, len);
        } else if (type == FRAME_HELLO && len == 1 && body[0] == 0) {
            reply(FRAME_HELLO, 0, &ANSWER, 1);
        }
    }
    free(body);
    return true;
}

static void stop(void)
{
}

const duo_link_t *loopback_link(const uint8_t secret[32])
{
    static const duo_link_t link = {DUO_PATH_RADIO, start, ready, send, stop};
    frame_derive_keys(secret, DUO_BOX_B, &s_other);
    return &link;
}
