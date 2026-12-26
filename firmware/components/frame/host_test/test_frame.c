#include "../frame.c"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

/* From docs/PROTOCOL.md, created by vectors.py. */
#define A2B "81a0414719070d642bd9522a570f0c7166a878719718bd1c052edef99e8416cb"
#define B2A "da8f6a9cc49103b29e710f393ce05ab79d62ff862765f2d6af8bac76ef0d9e44"
#define TOPIC "3902ebcabf38d6cbfe21c074b86b7b19"
#define RADIO "0d36f3ef6fe2f44c"
#define LAN "1470513f25a10dee"
#define PAIR "26344af9"
#define VOICE_FROM_A "54544431016100000100000000000000000102030405060708090a0b72cbdba940e3205e8f1c1bedd21330170667a16f2f7ac69dc216"
#define CONFIRMATION_FROM_B "545444310262000001000000000000000c0d0e0f10111213141516171f8b9247b6bf5943d03e57001719b34b"

static size_t unhex(const char *hex, uint8_t *out)
{
    size_t n = strlen(hex) / 2;
    for (size_t i = 0; i < n; i++) {
        unsigned byte;
        assert(sscanf(hex + 2 * i, "%2x", &byte) == 1);
        out[i] = (uint8_t)byte;
    }
    return n;
}

static void equals(const char *hex, const uint8_t *data, size_t len)
{
    uint8_t want[128];
    assert(unhex(hex, want) == len && memcmp(want, data, len) == 0);
}

static frame_type_t type;
static uint64_t id;
static uint8_t body[256];
static size_t body_len;

/* An exact copy on the heap lets the address sanitizer see any read past the end. */
static bool opens(const frame_keys_t *keys, const uint8_t *frame, size_t len)
{
    uint8_t *copy = malloc(len ? len : 1);
    memcpy(copy, frame, len);
    bool ok = frame_open(keys, copy, len, &type, &id, body, sizeof(body), &body_len);
    free(copy);
    return ok;
}

int main(void)
{
    uint8_t secret[32];
    frame_keys_t a, b, stranger;
    for (int i = 0; i < 32; i++) secret[i] = i;
    assert(frame_derive_keys(secret, DUO_BOX_A, &a) && frame_derive_keys(secret, DUO_BOX_B, &b));
    assert(!frame_derive_keys(secret, 'c', &stranger));

    equals(A2B, a.send_key, 32);
    equals(A2B, b.receive_key, 32);
    equals(B2A, b.send_key, 32);
    equals(B2A, a.receive_key, 32);
    equals(TOPIC, a.topic, 16);
    equals(RADIO, a.radio, 8);
    equals(LAN, b.lan, 8);
    equals(PAIR, b.pair, 4);

    uint8_t vector[128];
    size_t len = unhex(VOICE_FROM_A, vector);
    assert(opens(&b, vector, len) && type == FRAME_VOICE && id == 1);
    equals("01000000040000007788", body, body_len);
    len = unhex(CONFIRMATION_FROM_B, vector);
    assert(opens(&a, vector, len) && type == FRAME_CONFIRM && id == 1 && body_len == 0);

    /* Round trip */
    uint8_t frame[128], again[128], data[] = "hello";
    const uint64_t big = 0x1122334455667788;
    len = frame_seal(&a, FRAME_VOICE, big, data, sizeof(data), frame, sizeof(frame));
    assert(len == sizeof(data) + FRAME_HEADER_BYTES + FRAME_TAG_BYTES);
    assert(opens(&b, frame, len) && id == big && body_len == sizeof(data) && !memcmp(body, data, body_len));

    /* A new nonce every time */
    assert(frame_seal(&a, FRAME_VOICE, big, data, sizeof(data), again, sizeof(again)) == len);
    assert(memcmp(frame + 16, again + 16, 12) != 0);

    /* Any changed bit, header and body and tag */
    for (size_t bit = 0; bit < len * 8; bit++) {
        frame[bit / 8] ^= 1 << (bit % 8);
        memset(body, 0xEE, sizeof(body));
        assert(!opens(&b, frame, len));
        assert(memcmp(body, data, sizeof(data)) != 0);
        frame[bit / 8] ^= 1 << (bit % 8);
    }

    /* Truncated at any length, or with something behind it */
    for (size_t n = 0; n < len; n++) assert(!opens(&b, frame, n));
    assert(!opens(&b, frame, len + 1));

    /* Wrong direction: my own frame, also with a forged sender */
    assert(!opens(&a, frame, len));
    frame[5] = 'b';
    assert(!opens(&a, frame, len));
    frame[5] = 'a';

    /* Wrong key */
    secret[0] ^= 1;
    assert(frame_derive_keys(secret, DUO_BOX_B, &stranger) && !opens(&stranger, frame, len));

    /* Size limits */
    assert(!frame_open(&b, frame, len, &type, &id, body, sizeof(data) - 1, &body_len));
    assert(!frame_seal(&a, FRAME_VOICE, 1, data, sizeof(data), frame, len - 1));
    uint8_t *large = calloc(1, FRAME_MAX_BYTES + 1), *sealed = malloc(FRAME_MAX_BYTES + 1);
    const size_t most = FRAME_MAX_BYTES - FRAME_HEADER_BYTES - FRAME_TAG_BYTES;
    assert(!frame_seal(&a, FRAME_VOICE, 1, large, most + 1, sealed, FRAME_MAX_BYTES + 1));
    assert(!frame_seal(&a, FRAME_VOICE, 1, large, SIZE_MAX, sealed, FRAME_MAX_BYTES + 1));
    assert(frame_seal(&a, FRAME_VOICE, 1, large, most, sealed, FRAME_MAX_BYTES + 1) == FRAME_MAX_BYTES);
    assert(frame_open(&b, sealed, FRAME_MAX_BYTES, &type, &id, large, most, &body_len) && body_len == most);
    assert(!frame_open(&b, sealed, FRAME_MAX_BYTES + 1, &type, &id, large, FRAME_MAX_BYTES, &body_len));
    free(large);
    free(sealed);
    return 0;
}
