/* The router is box A. This file plays the clock, the mailbox, all three paths and box B. */

#include "../../frame/frame.c"
#include "../router.c"

#include <assert.h>

static frame_keys_t box_a, box_b;
static uint64_t now;
static uint64_t clock_ms(void) { return now; }

/* ---- Mailbox: ids are enough ---- */
static int out_first, out_last; /* waiting: out_first..out_last */
static uint64_t in_last;
static int in_unheard, in_stored;

int mailbox_out_count(void) { return out_last - out_first + 1; }
bool mailbox_out_oldest(uint64_t *id, uint8_t *frame, size_t cap, size_t *len)
{
    *id = out_first;
    *len = frame_seal(&box_a, FRAME_VOICE, out_first, (const uint8_t *)"voice", 5, frame, cap);
    return *len > 0;
}
bool mailbox_out_confirm(uint64_t id)
{
    if (mailbox_out_count() == 0 || (int)id != out_first) return false;
    out_first++;
    return true;
}
int mailbox_in_unheard(void) { return in_unheard; }
mailbox_result_t mailbox_in_add(uint64_t id, const uint8_t *body, size_t len)
{
    assert(len == 5 && memcmp(body, "voice", 5) == 0);
    if (id <= in_last) return MAILBOX_DUPLICATE;
    if (in_unheard == MAILBOX_IN_MAX) return MAILBOX_FULL;
    in_last = id;
    in_unheard++;
    in_stored++;
    return MAILBOX_STORED;
}

/* ---- Paths and box B ---- */
typedef struct {
    bool up;             /* our side */
    bool reaches;        /* box B is there */
    bool loses_confirms;
    bool started;
    int calls;           /* start, ready or send */
    int voices, hellos, confirms; /* sent by A */
    uint64_t last_voice_at;
} fake_t;
static fake_t fake[PATHS];
static duo_link_rx_cb deliver_to_a;

static void from_b(duo_path_t path, frame_type_t type, uint64_t id, const void *body, size_t len)
{
    uint8_t frame[64];
    size_t n = frame_seal(&box_b, type, id, body, len, frame, sizeof(frame));
    deliver_to_a(path, frame, n, NULL);
}

static bool fake_start(duo_path_t path, duo_link_rx_cb cb)
{
    fake[path].calls++;
    deliver_to_a = cb;
    return fake[path].started = true;
}

static bool fake_ready(duo_path_t path)
{
    fake[path].calls++;
    return fake[path].up;
}

static bool fake_send(duo_path_t path, const uint8_t *frame, size_t len)
{
    fake_t *f = &fake[path];
    frame_type_t type;
    uint64_t id;
    uint8_t body[64];
    size_t body_len;
    f->calls++;
    assert(f->started && f->up);
    assert(frame_open(&box_b, frame, len, &type, &id, body, sizeof(body), &body_len));
    if (type == FRAME_VOICE) { f->voices++; f->last_voice_at = now; }
    if (type == FRAME_HELLO) f->hellos++;
    if (type == FRAME_CONFIRM) f->confirms++;
    if (!f->reaches) return path == DUO_PATH_BROKER; /* the broker takes it anyway */
    if (type == FRAME_VOICE && !f->loses_confirms) from_b(path, FRAME_CONFIRM, id, NULL, 0);
    if (type == FRAME_HELLO && body[0] == HELLO_ASK) from_b(path, FRAME_HELLO, 0, "\1", 1);
    return true;
}

#define FAKE_LINK(name, p)                                                              \
    static bool name##_start(duo_link_rx_cb cb, void *ctx) { (void)ctx; return fake_start(p, cb); } \
    static bool name##_ready(void) { return fake_ready(p); }                            \
    static bool name##_send(const uint8_t *f, size_t n) { return fake_send(p, f, n); }  \
    static void name##_stop(void) {}                                                    \
    static const duo_link_t name = {p, name##_start, name##_ready, name##_send, name##_stop};
FAKE_LINK(lan, DUO_PATH_LAN)
FAKE_LINK(radio, DUO_PATH_RADIO)
FAKE_LINK(broker, DUO_PATH_BROKER)
static const duo_link_t *const links[] = {&broker, &radio, &lan};

static router_config_t config = {.keys = &box_a, .links = links, .link_count = 3, .now_ms = clock_ms};

static void run(uint64_t ms)
{
    for (uint64_t end = now + ms; now < end; now += 20) router_step();
}

/* All paths up and box B reachable everywhere, unless changed afterwards */
static void begin(unsigned allowed)
{
    received_t left;
    while (take_received(&left)) free(left.frame);
    free(s_frame);
    free(s_body);
    memset(s_links, 0, sizeof(s_links));
    memset(s_was_ready, 0, sizeof(s_was_ready));
    memset(fake, 0, sizeof(fake));
    for (int i = 0; i < PATHS; i++) fake[i].up = fake[i].reaches = true;
    s_refused = false;
    start_over();
    out_first = 1;
    out_last = 0;
    in_last = in_unheard = in_stored = 0;
    now += 1000000;
    config.allowed = allowed;
    assert(router_start(&config));
}

static void record(void) { out_last++; }

static void picks_the_best_path(void)
{
    begin(ROUTER_LONG);
    assert(router_state().activity == ROUTER_IDLE);
    record();
    record();
    run(500);
    assert(mailbox_out_count() == 0 && fake[DUO_PATH_LAN].voices == 2);
    assert(fake[DUO_PATH_RADIO].voices == 0 && fake[DUO_PATH_BROKER].voices == 0);
    assert(router_state().activity == ROUTER_IDLE);

    begin(ROUTER_LONG);
    fake[DUO_PATH_LAN].reaches = false;
    record();
    run(500);
    assert(mailbox_out_count() == 0 && fake[DUO_PATH_RADIO].voices == 1 && fake[DUO_PATH_BROKER].voices == 0);

    begin(ROUTER_LONG);
    fake[DUO_PATH_LAN].up = fake[DUO_PATH_RADIO].reaches = false;
    record();
    run(500);
    assert(mailbox_out_count() == 0 && fake[DUO_PATH_BROKER].voices == 1);
    assert(router_state().path == DUO_PATH_BROKER);
}

static void stays_off_the_internet(void)
{
    const unsigned modes[] = {ROUTER_EASY, ROUTER_WIFI};
    for (int i = 0; i < 2; i++) {
        begin(modes[i]);
        fake[DUO_PATH_LAN].reaches = fake[DUO_PATH_RADIO].reaches = false;
        record();
        run(60 * 60 * 1000);
        from_b(DUO_PATH_RADIO, FRAME_HELLO, 0, "\0", 1);
        run(60 * 1000);
        assert(mailbox_out_count() == 1);
        assert(fake[DUO_PATH_BROKER].calls == 0); /* not even started or asked */
        assert((fake[DUO_PATH_LAN].calls == 0) == (modes[i] == ROUTER_EASY));
    }
}

static void falls_back_without_confirmation(void)
{
    begin(ROUTER_LONG);
    fake[DUO_PATH_LAN].loses_confirms = fake[DUO_PATH_RADIO].loses_confirms = true;
    fake[DUO_PATH_BROKER].loses_confirms = true;
    record();
    run(500);
    assert(router_state().activity == ROUTER_SENDING && router_state().path == DUO_PATH_LAN);
    run(LAN_CONFIRM_MS);
    assert(router_state().activity == ROUTER_SENDING && router_state().path == DUO_PATH_RADIO);
    assert(fake[DUO_PATH_BROKER].voices == 0);
    run(RADIO_CONFIRM_MS);
    assert(fake[DUO_PATH_LAN].voices == 1 && fake[DUO_PATH_RADIO].voices == 1 && fake[DUO_PATH_BROKER].voices == 1);
    assert(router_state().activity == ROUTER_WAITING && mailbox_out_count() == 1);

    /* The confirmation comes hours late and still counts */
    from_b(DUO_PATH_BROKER, FRAME_CONFIRM, 1, NULL, 0);
    run(100);
    assert(mailbox_out_count() == 0 && router_state().activity == ROUTER_IDLE);
}

static void pauses_grow(void)
{
    /* Nobody there: 10 s, 20 s, 40 s … 10 min */
    begin(ROUTER_EASY);
    fake[DUO_PATH_RADIO].reaches = false;
    record();
    run(5000);
    int before = fake[DUO_PATH_RADIO].hellos;
    assert(router_state().activity == ROUTER_WAITING);
    run(3 * 60 * 1000);
    int early = fake[DUO_PATH_RADIO].hellos - before;
    assert(early >= 3 && early <= 5);
    run(3 * 60 * 60 * 1000);
    before = fake[DUO_PATH_RADIO].hellos;
    run(60 * 60 * 1000);
    assert(fake[DUO_PATH_RADIO].hellos - before >= 5 && fake[DUO_PATH_RADIO].hellos - before <= 7);

    /* At the broker: 10 min, 20 min … 6 h */
    begin(ROUTER_LONG);
    for (int i = 0; i < PATHS; i++) fake[i].reaches = false;
    record();
    run(9 * 60 * 1000);
    assert(fake[DUO_PATH_BROKER].voices == 1);
    run(2 * 60 * 1000);
    assert(fake[DUO_PATH_BROKER].voices == 2);
    run(24ull * 60 * 60 * 1000);
    before = fake[DUO_PATH_BROKER].voices;
    run(24ull * 60 * 60 * 1000);
    assert(fake[DUO_PATH_BROKER].voices - before == 4);

    /* The other box is switched on: a hello is enough */
    fake[DUO_PATH_BROKER].reaches = true;
    from_b(DUO_PATH_BROKER, FRAME_HELLO, 0, "\0", 1);
    run(100);
    assert(mailbox_out_count() == 0);
}

static void hellos_cannot_keep_it_busy(void)
{
    begin(ROUTER_LONG);
    for (int i = 0; i < PATHS; i++) fake[i].reaches = false;
    record();
    run(5000);
    int before = fake[DUO_PATH_BROKER].voices;
    for (int i = 0; i < 600; i++) {
        from_b(DUO_PATH_BROKER, FRAME_HELLO, 0, "\0", 1);
        run(1000);
    }
    assert(fake[DUO_PATH_BROKER].voices - before <= 600 / 30);
}

static void everything_down(void)
{
    begin(ROUTER_LONG);
    for (int i = 0; i < PATHS; i++) fake[i].up = false;
    record();
    run(60 * 60 * 1000);
    assert(mailbox_out_count() == 1 && router_state().activity == ROUTER_WAITING);
    for (int i = 0; i < PATHS; i++) assert(fake[i].voices == 0 && fake[i].hellos == 0);
    fake[DUO_PATH_BROKER].up = true; /* tries again soon after a path comes up */
    run(31000);
    assert(mailbox_out_count() == 0);
}

static void receives_once_and_confirms_every_time(void)
{
    begin(ROUTER_LONG);
    run(100);
    from_b(DUO_PATH_LAN, FRAME_VOICE, 1, "voice", 5);
    from_b(DUO_PATH_BROKER, FRAME_VOICE, 1, "voice", 5);
    run(100);
    assert(in_stored == 1 && fake[DUO_PATH_LAN].confirms == 1 && fake[DUO_PATH_BROKER].confirms == 1);

    /* Full: no confirmation, so box B keeps it. With room again, a hello asks for it */
    in_unheard = MAILBOX_IN_MAX;
    from_b(DUO_PATH_LAN, FRAME_VOICE, 2, "voice", 5);
    run(1000);
    int hellos = fake[DUO_PATH_LAN].hellos;
    assert(fake[DUO_PATH_LAN].confirms == 1);
    in_unheard--;
    run(1000);
    assert(fake[DUO_PATH_LAN].hellos == hellos + 1);
    from_b(DUO_PATH_LAN, FRAME_VOICE, 2, "voice", 5);
    run(100);
    assert(in_stored == 2 && fake[DUO_PATH_LAN].confirms == 2);
}

static void ignores_forgeries(void)
{
    begin(ROUTER_LONG);
    fake[DUO_PATH_LAN].loses_confirms = true;
    record();
    run(500);
    uint8_t secret[32] = {9}, frame[64];
    frame_keys_t stranger;
    assert(frame_derive_keys(secret, DUO_BOX_B, &stranger));
    size_t len = frame_seal(&stranger, FRAME_CONFIRM, 1, NULL, 0, frame, sizeof(frame));
    deliver_to_a(DUO_PATH_LAN, frame, len, NULL);
    len = frame_seal(&box_a, FRAME_CONFIRM, 1, NULL, 0, frame, sizeof(frame)); /* our own, sent back */
    deliver_to_a(DUO_PATH_LAN, frame, len, NULL);
    for (int i = 0; i < 100; i++) deliver_to_a(DUO_PATH_LAN, frame, i % 44, NULL);
    deliver_to_a(DUO_PATH_LAN, frame, FRAME_MAX_BYTES + 1, NULL);
    run(100);
    assert(mailbox_out_count() == 1);
}

int main(void)
{
    uint8_t secret[32] = {1};
    assert(frame_derive_keys(secret, DUO_BOX_A, &box_a) && frame_derive_keys(secret, DUO_BOX_B, &box_b));
    picks_the_best_path();
    stays_off_the_internet();
    falls_back_without_confirmation();
    pauses_grow();
    hellos_cannot_keep_it_busy();
    everything_down();
    receives_once_and_confirms_every_time();
    ignores_forgeries();
    free(s_frame);
    free(s_body);
    return 0;
}
