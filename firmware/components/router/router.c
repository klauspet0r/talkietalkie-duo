#include "router.h"

#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#include "mailbox.h"

#define PATHS             3 /* in the order they are tried */
#define HELLO_WAIT_MS     1000
#define LAN_CONFIRM_MS    10000
#define RADIO_CONFIRM_MS  60000
#define NEAR_PAUSE_MS     10000              /* nobody answered: 10 s, doubling up to 10 min */
#define NEAR_PAUSE_MAX_MS (10 * 60 * 1000)
#define FAR_PAUSE_MS      (10 * 60 * 1000)   /* handed to the broker: 10 min, doubling up to 6 h */
#define FAR_PAUSE_MAX_MS  (6 * 60 * 60 * 1000)
#define RETRY_SOON_MS     30000              /* shortest pause when the other box shows up */
#define INBOX_FRAMES      4                  /* received and not yet looked at */
#define MAX_BODY          (FRAME_MAX_BYTES - FRAME_HEADER_BYTES - FRAME_TAG_BYTES)

enum { HELLO_ASK = 0, HELLO_ANSWER = 1 };

typedef struct {
    duo_path_t path;
    size_t len;
    uint8_t *frame;
} received_t;

typedef enum { STEP_PAUSE, STEP_TRY, STEP_HELLO, STEP_CONFIRM } step_t;

static const router_config_t *s_config;
static const duo_link_t *s_links[PATHS];
static bool s_was_ready[PATHS];

/* Everything below the lock is shared with the links' tasks and the app. */
static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
static received_t s_received[INBOX_FRAMES];
static int s_received_count;
static router_state_t s_state;

static uint8_t *s_frame, *s_body;
static size_t s_frame_len;
static step_t s_step;
static int s_path;
static uint64_t s_until;      /* end of the current wait */
static uint64_t s_paused_at;
static uint32_t s_pause_ms;   /* the last pause, 0: start again with the shortest */
static bool s_far;            /* this attempt went to the broker */
static bool s_answered;       /* a hello was answered on s_path */
static bool s_refused;        /* a message did not fit into the inbox */
static duo_path_t s_refused_path;

static void set_state(router_activity_t activity, duo_path_t path)
{
    pthread_mutex_lock(&s_lock);
    s_state = (router_state_t){activity, path};
    pthread_mutex_unlock(&s_lock);
}

router_state_t router_state(void)
{
    pthread_mutex_lock(&s_lock);
    router_state_t state = s_state;
    pthread_mutex_unlock(&s_lock);
    return state;
}

/* Runs in the link's task, so it only keeps a copy. */
static void on_frame(duo_path_t path, const uint8_t *frame, size_t len, void *ctx)
{
    (void)ctx;
    if (len < FRAME_HEADER_BYTES + FRAME_TAG_BYTES || len > FRAME_MAX_BYTES) return;
    pthread_mutex_lock(&s_lock);
    if (s_received_count < INBOX_FRAMES) {
        uint8_t *copy = malloc(len);
        if (copy) {
            memcpy(copy, frame, len);
            s_received[s_received_count++] = (received_t){path, len, copy};
        }
    }
    pthread_mutex_unlock(&s_lock);
}

static bool take_received(received_t *out)
{
    pthread_mutex_lock(&s_lock);
    bool any = s_received_count > 0;
    if (any) {
        *out = s_received[0];
        memmove(s_received, s_received + 1, --s_received_count * sizeof(*s_received));
    }
    pthread_mutex_unlock(&s_lock);
    return any;
}

static bool usable(int path)
{
    return s_links[path] && s_links[path]->ready();
}

static bool send_small(int path, frame_type_t type, uint64_t id, const uint8_t *body, size_t body_len)
{
    uint8_t frame[FRAME_HEADER_BYTES + 1 + FRAME_TAG_BYTES];
    size_t len = frame_seal(s_config->keys, type, id, body, body_len, frame, sizeof(frame));
    return len > 0 && usable(path) && s_links[path]->send(frame, len);
}

static bool send_hello(int path, uint8_t kind)
{
    return send_small(path, FRAME_HELLO, 0, &kind, 1);
}

/* The outbox moved on. */
static void start_over(void)
{
    s_step = STEP_PAUSE;
    s_until = 0;
    s_pause_ms = 0;
}

/* The other box may be reachable now, so do not wait for hours. An old recorded hello can trigger
 * this as well, therefore some pause remains. */
static void retry_soon(void)
{
    uint64_t soon = s_paused_at + RETRY_SOON_MS;
    if (s_step == STEP_PAUSE && s_pause_ms > 0 && soon < s_until) {
        s_until = soon;
        s_pause_ms = 0;
    }
}

static void handle(const received_t *in)
{
    frame_type_t type;
    uint64_t id;
    size_t len;
    if (!frame_open(s_config->keys, in->frame, in->len, &type, &id, s_body, MAX_BODY, &len)) return;

    if (type == FRAME_VOICE) {
        mailbox_result_t result = mailbox_in_add(id, s_body, len);
        if (result == MAILBOX_STORED || result == MAILBOX_DUPLICATE) {
            send_small(in->path, FRAME_CONFIRM, id, NULL, 0);
        } else if (result == MAILBOX_FULL) {
            s_refused = true;
            s_refused_path = in->path;
        }
    } else if (type == FRAME_CONFIRM) {
        if (mailbox_out_confirm(id)) start_over();
    } else if (len == 1 && s_body[0] == HELLO_ASK) {
        send_hello(in->path, HELLO_ANSWER);
        retry_soon();
    } else if (len == 1 && s_body[0] == HELLO_ANSWER) {
        if (s_step == STEP_HELLO && (int)in->path == s_path) s_answered = true;
    }
}

/* Every path was tried. */
static void pause_sending(void)
{
    uint32_t first = s_far ? FAR_PAUSE_MS : NEAR_PAUSE_MS;
    uint32_t most = s_far ? FAR_PAUSE_MAX_MS : NEAR_PAUSE_MAX_MS;
    s_pause_ms = s_pause_ms < first ? first : s_pause_ms > most / 2 ? most : s_pause_ms * 2;
    s_paused_at = s_config->now_ms();
    s_until = s_paused_at + s_pause_ms;
    s_step = STEP_PAUSE;
    set_state(ROUTER_WAITING, s_state.path);
}

static void wait_for(step_t step, uint32_t ms)
{
    s_step = step;
    s_until = s_config->now_ms() + ms;
}

static void next_path(void)
{
    s_path++;
    s_step = STEP_TRY;
}

static void send_message(void)
{
    set_state(ROUTER_SENDING, (duo_path_t)s_path);
    bool sent = s_links[s_path]->send(s_frame, s_frame_len);
    if (sent && s_path == DUO_PATH_LAN) {
        wait_for(STEP_CONFIRM, LAN_CONFIRM_MS);
    } else if (sent && s_path == DUO_PATH_RADIO) {
        wait_for(STEP_CONFIRM, RADIO_CONFIRM_MS);
    } else {
        s_far = sent; /* the broker keeps it, the other box may be off for days */
        next_path();
    }
}

static void deliver(void)
{
    if (mailbox_out_count() == 0) {
        set_state(ROUTER_IDLE, s_state.path);
        start_over();
        return;
    }
    bool waited = s_config->now_ms() >= s_until;
    switch (s_step) {
    case STEP_PAUSE: {
        if (!waited) return;
        s_path = 0;
        s_far = false;
        uint64_t id;
        if (mailbox_out_oldest(&id, s_frame, FRAME_MAX_BYTES, &s_frame_len)) s_step = STEP_TRY;
        else pause_sending();
        break;
    }
    case STEP_TRY:
        while (s_path < PATHS && !usable(s_path)) s_path++;
        if (s_path == PATHS) {
            pause_sending();
        } else if (s_path == DUO_PATH_BROKER) {
            send_message();
        } else {
            s_answered = false;
            if (send_hello(s_path, HELLO_ASK)) wait_for(STEP_HELLO, HELLO_WAIT_MS);
            else next_path();
        }
        break;
    case STEP_HELLO:
        if (s_answered) send_message();
        else if (waited) next_path();
        break;
    case STEP_CONFIRM:
        if (waited) next_path();
        break;
    }
}

bool router_start(const router_config_t *config)
{
    s_config = config;
    s_frame = malloc(FRAME_MAX_BYTES);
    s_body = malloc(MAX_BODY);
    if (!s_frame || !s_body) return false;
    for (size_t i = 0; i < config->link_count; i++) {
        const duo_link_t *link = config->links[i];
        if ((config->allowed & 1u << link->path) && link->start(on_frame, NULL)) s_links[link->path] = link;
    }
    return true;
}

void router_step(void)
{
    received_t in;
    while (take_received(&in)) {
        handle(&in);
        free(in.frame);
    }

    /* Say hello on every path that has just come up: the other box may have something for us. */
    for (int path = 0; path < PATHS; path++) {
        bool ready = usable(path);
        if (ready && !s_was_ready[path]) {
            send_hello(path, HELLO_ASK);
            retry_soon();
        }
        s_was_ready[path] = ready;
    }

    /* There is room again: the hello makes the other box send the refused message soon. */
    if (s_refused && mailbox_in_unheard() < MAILBOX_IN_MAX) {
        s_refused = false;
        send_hello(s_refused_path, HELLO_ASK);
    }

    deliver();
}
