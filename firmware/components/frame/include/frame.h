#pragma once
/* Seals and opens frames as described in docs/PROTOCOL.md. Plain C, testable on a PC. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FRAME_SECRET_BYTES 32
#define FRAME_HEADER_BYTES 28
#define FRAME_TAG_BYTES    16
#define FRAME_MAX_BYTES    (512 * 1024)

typedef enum { DUO_BOX_A = 'a', DUO_BOX_B = 'b' } duo_box_t;
typedef enum { FRAME_VOICE = 1, FRAME_CONFIRM = 2, FRAME_HELLO = 3 } frame_type_t;

typedef struct {
    duo_box_t me;
    uint8_t send_key[32];
    uint8_t receive_key[32];
    uint8_t topic[16];
    uint8_t radio[8];
    uint8_t lan[8];
    uint8_t pair[4];
} frame_keys_t;

bool frame_derive_keys(const uint8_t secret[FRAME_SECRET_BYTES], duo_box_t me, frame_keys_t *keys);

/* Returns the frame length, or 0 if it does not fit or encryption failed. */
size_t frame_seal(const frame_keys_t *keys, frame_type_t type, uint64_t id,
                  const uint8_t *body, size_t body_len, uint8_t *frame, size_t frame_cap);

/* False unless the frame is complete, unchanged and from the other box. Then nothing is written
 * that may be used. `body` needs room for frame_len - FRAME_HEADER_BYTES - FRAME_TAG_BYTES. */
bool frame_open(const frame_keys_t *keys, const uint8_t *frame, size_t frame_len,
                frame_type_t *type, uint64_t *id, uint8_t *body, size_t body_cap, size_t *body_len);
