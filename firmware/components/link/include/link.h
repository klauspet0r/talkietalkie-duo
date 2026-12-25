#pragma once
/* The common shape of all paths to the other box. Plain C, testable on a PC. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum { DUO_PATH_LAN, DUO_PATH_RADIO, DUO_PATH_BROKER } duo_path_t;

/* Called with a complete but unchecked frame, valid only during the call. */
typedef void (*duo_link_rx_cb)(duo_path_t path, const uint8_t *frame, size_t len, void *ctx);

typedef struct {
    duo_path_t path;
    bool (*start)(duo_link_rx_cb on_frame, void *ctx);
    /* Our side of the path is up. Says nothing about the other box. */
    bool (*ready)(void);
    /* Blocks until the frame is handed over completely, or failed.
     * True does not mean the other box has it: only a confirmation does. */
    bool (*send)(const uint8_t *frame, size_t len);
    void (*stop)(void);
} duo_link_t;
