#pragma once
/* Messages in flash. Survives a restart at any moment. Plain C, testable on a PC. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MAILBOX_OUT_MAX 5
#define MAILBOX_IN_MAX  5

/* `dir` is an existing, writable directory. */
bool mailbox_init(const char *dir);
/* Deletes everything and starts the message ids again. Used for a new pairing. */
bool mailbox_reset(void);

/* Outbox: sealed frames, waiting for confirmation. */
bool mailbox_next_id(uint64_t *id); /* saved before it returns, never handed out twice */
bool mailbox_out_add(uint64_t id, const uint8_t *frame, size_t len);
bool mailbox_out_oldest(uint64_t *id, uint8_t *frame, size_t cap, size_t *len);
bool mailbox_out_confirm(uint64_t id);
int mailbox_out_count(void);

/* Inbox: opened voice bodies. */
typedef enum {
    MAILBOX_STORED,    /* confirm it */
    MAILBOX_DUPLICATE, /* already had it: confirm again */
    MAILBOX_FULL,      /* all unheard: do not confirm */
    MAILBOX_FAILED,    /* do not confirm */
} mailbox_result_t;

mailbox_result_t mailbox_in_add(uint64_t id, const uint8_t *body, size_t len);
/* The oldest unheard message, otherwise the last one heard. False if there is none. */
bool mailbox_in_next(uint64_t *id, uint8_t *body, size_t cap, size_t *len);
bool mailbox_in_heard(uint64_t id);
int mailbox_in_unheard(void);
