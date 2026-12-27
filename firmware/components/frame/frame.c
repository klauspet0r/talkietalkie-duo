#include "frame.h"

#include <string.h>

#include "mbedtls/entropy.h"
#include "mbedtls/gcm.h"
#include "mbedtls/md.h"
#include "mbedtls/platform_util.h"

#define NONCE_AT    16
#define NONCE_BYTES 12

static const uint8_t MAGIC[4] = {'T', 'T', 'D', '1'};

/* HKDF-SHA256 expand for at most 32 bytes, which is a single block (RFC 5869). */
static bool derive(const uint8_t prk[32], const char *info, uint8_t *out, size_t len)
{
    uint8_t input[16], block[32];
    size_t info_len = strlen(info);
    memcpy(input, info, info_len);
    input[info_len] = 1;
    bool ok = mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), prk, 32,
                              input, info_len + 1, block) == 0;
    if (ok) memcpy(out, block, len);
    mbedtls_platform_zeroize(block, sizeof(block));
    return ok;
}

bool frame_derive_keys(const uint8_t secret[FRAME_SECRET_BYTES], duo_box_t me, frame_keys_t *keys)
{
    static const char SALT[] = "talkietalkie-duo/1";
    uint8_t prk[32];

    if (me != DUO_BOX_A && me != DUO_BOX_B) return false;
    memset(keys, 0, sizeof(*keys));
    keys->me = me;
    bool ok = mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),
                              (const uint8_t *)SALT, sizeof(SALT) - 1,
                              secret, FRAME_SECRET_BYTES, prk) == 0
        && derive(prk, "a2b", me == DUO_BOX_A ? keys->send_key : keys->receive_key, 32)
        && derive(prk, "b2a", me == DUO_BOX_A ? keys->receive_key : keys->send_key, 32)
        && derive(prk, "topic", keys->topic, sizeof(keys->topic))
        && derive(prk, "radio", keys->radio, sizeof(keys->radio))
        && derive(prk, "lan", keys->lan, sizeof(keys->lan))
        && derive(prk, "pair", keys->pair, sizeof(keys->pair));
    mbedtls_platform_zeroize(prk, sizeof(prk));
    return ok;
}

static bool random_nonce(uint8_t nonce[NONCE_BYTES])
{
    mbedtls_entropy_context entropy;
    mbedtls_entropy_init(&entropy);
    bool ok = mbedtls_entropy_func(&entropy, nonce, NONCE_BYTES) == 0;
    mbedtls_entropy_free(&entropy);
    return ok;
}

static bool known_type(uint8_t type)
{
    return type == FRAME_VOICE || type == FRAME_CONFIRM || type == FRAME_HELLO;
}

size_t frame_seal(const frame_keys_t *keys, frame_type_t type, uint64_t id,
                  const uint8_t *body, size_t body_len, uint8_t *frame, size_t frame_cap)
{
    const size_t overhead = FRAME_HEADER_BYTES + FRAME_TAG_BYTES;
    if (!known_type(type) || body_len > FRAME_MAX_BYTES - overhead || frame_cap < body_len + overhead) return 0;

    memcpy(frame, MAGIC, sizeof(MAGIC));
    frame[4] = type;
    frame[5] = keys->me;
    frame[6] = frame[7] = 0;
    for (int i = 0; i < 8; i++) frame[8 + i] = (uint8_t)(id >> (8 * i));
    if (!random_nonce(frame + NONCE_AT)) return 0;

    if (!body) body = frame; /* the chip's AES wants a valid address even for an empty body */
    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);
    bool ok = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, keys->send_key, 256) == 0
        && mbedtls_gcm_crypt_and_tag(&gcm, MBEDTLS_GCM_ENCRYPT, body_len, frame + NONCE_AT, NONCE_BYTES,
                                     frame, FRAME_HEADER_BYTES, body, frame + FRAME_HEADER_BYTES,
                                     FRAME_TAG_BYTES, frame + FRAME_HEADER_BYTES + body_len) == 0;
    mbedtls_gcm_free(&gcm);
    return ok ? body_len + overhead : 0;
}

bool frame_open(const frame_keys_t *keys, const uint8_t *frame, size_t frame_len,
                frame_type_t *type, uint64_t *id, uint8_t *body, size_t body_cap, size_t *body_len)
{
    if (frame_len < FRAME_HEADER_BYTES + FRAME_TAG_BYTES || frame_len > FRAME_MAX_BYTES) return false;
    const size_t len = frame_len - FRAME_HEADER_BYTES - FRAME_TAG_BYTES;
    const uint8_t other = keys->me == DUO_BOX_A ? DUO_BOX_B : DUO_BOX_A;
    if (len > body_cap || memcmp(frame, MAGIC, sizeof(MAGIC)) != 0 || !known_type(frame[4])
        || frame[5] != other || frame[6] != 0 || frame[7] != 0) return false;

    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);
    bool ok = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, keys->receive_key, 256) == 0
        && mbedtls_gcm_auth_decrypt(&gcm, len, frame + NONCE_AT, NONCE_BYTES, frame, FRAME_HEADER_BYTES,
                                    frame + FRAME_HEADER_BYTES + len, FRAME_TAG_BYTES,
                                    frame + FRAME_HEADER_BYTES, body) == 0;
    mbedtls_gcm_free(&gcm);
    if (!ok) return false;

    *type = (frame_type_t)frame[4];
    *id = 0;
    for (int i = 0; i < 8; i++) *id |= (uint64_t)frame[8 + i] << (8 * i);
    *body_len = len;
    return true;
}
