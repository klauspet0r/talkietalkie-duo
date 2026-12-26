#pragma once
/* Brings every message in the outbox to the other box by the best path, and files what arrives.
 * Rules are in docs/ARCHITECTURE.md. Plain C, testable on a PC. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "frame.h"
#include "link.h"

/* What a mode allows. Paths outside of it are never started or asked. */
#define ROUTER_EASY (1u << DUO_PATH_RADIO)
#define ROUTER_WIFI (ROUTER_EASY | 1u << DUO_PATH_LAN)
#define ROUTER_LONG (ROUTER_WIFI | 1u << DUO_PATH_BROKER)

typedef struct {
    const frame_keys_t *keys;
    unsigned allowed;                 /* one of the masks above */
    const duo_link_t *const *links;   /* any order, at most one per path */
    size_t link_count;
    uint64_t (*now_ms)(void);         /* since power on */
} router_config_t;

typedef enum {
    ROUTER_IDLE,    /* nothing to deliver */
    ROUTER_SENDING, /* trying right now, over router_state_t.path */
    ROUTER_WAITING, /* not delivered yet, will try again */
} router_activity_t;

typedef struct {
    router_activity_t activity;
    duo_path_t path;
} router_state_t;

/* The configuration must stay valid. The mailbox must be ready. */
bool router_start(const router_config_t *config);
/* Call it again and again from one task, about every 20 ms. Blocks while a frame is sent. */
void router_step(void);
/* From any task. */
router_state_t router_state(void);
