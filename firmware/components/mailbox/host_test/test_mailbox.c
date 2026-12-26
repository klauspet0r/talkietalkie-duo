/* Runs the real code on a real directory. The calls that touch the disk are replaced so that the
 * power can fail before any one of them. A write that is cut off leaves half of its data. */

#define _POSIX_C_SOURCE 200809L

#include <assert.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static jmp_buf power_off;
static int steps_left = -1; /* -1: power stays on */
static FILE *open_file;

static void step(void)
{
    if (steps_left == 0) longjmp(power_off, 1);
    if (steps_left > 0) steps_left--;
}

static FILE *test_fopen(const char *path, const char *mode)
{
    if (mode[0] == 'w') step();
    return open_file = fopen(path, mode);
}
static size_t test_fwrite(const void *data, size_t size, size_t n, FILE *f)
{
    if (steps_left == 0) fwrite(data, size, n / 2, f);
    step();
    return fwrite(data, size, n, f);
}
static int test_fsync(int fd) { step(); return fsync(fd); }
static int test_fclose(FILE *f) { open_file = NULL; return fclose(f); }
static int test_rename(const char *from, const char *to) { step(); return rename(from, to); }
static int test_unlink(const char *path) { step(); return unlink(path); }

#define fopen  test_fopen
#define fwrite test_fwrite
#define fsync  test_fsync
#define fclose test_fclose
#define rename test_rename
#define unlink test_unlink
#include "../mailbox.c"
#undef fopen
#undef fwrite
#undef fsync
#undef fclose
#undef rename
#undef unlink

#define LEN 5000

static char dir[] = "/tmp/mailboxXXXXXX";
static uint8_t data[LEN], got[LEN];
static uint64_t id;
static size_t len;

static const uint8_t *message(uint64_t n)
{
    for (int i = 0; i < LEN; i++) data[i] = (uint8_t)(n * 31 + i);
    return data;
}

static void is_message(uint64_t n)
{
    assert(id == n && len == LEN && memcmp(got, message(n), LEN) == 0);
}

static void restart(void)
{
    /* As after a real power cut, nothing in memory is left */
    s_count = 0;
    s_next_id = 0;
    pthread_mutex_init(&s_lock, NULL);
    if (open_file) test_fclose(open_file);
    assert(mailbox_init(dir));
}

static void receive(uint64_t n) { assert(mailbox_in_add(n, message(n), LEN) == MAILBOX_STORED); }
static void next_is(uint64_t n) { assert(mailbox_in_next(&id, got, LEN, &len)); is_message(n); }

/* Repeats `action` with the power failing at every step, until it runs through. */
#define AT_EVERY_POWER_CUT(prepare, action, check)      \
    for (volatile int cut = 0, done = 0; !done; cut++) { \
        restart();                                      \
        assert(mailbox_reset());                        \
        prepare;                                        \
        steps_left = cut;                               \
        if (setjmp(power_off) == 0) {                   \
            action;                                     \
            done = 1;                                   \
        }                                               \
        steps_left = -1;                                \
        restart();                                      \
        check;                                          \
        assert(!done || cut > 0);                       \
    }

static void outbox(void)
{
    assert(mailbox_reset());
    for (uint64_t n = 1; n <= MAILBOX_OUT_MAX; n++) {
        assert(mailbox_next_id(&id) && id == n);
        assert(mailbox_out_add(n, message(n), LEN));
    }
    assert(!mailbox_out_add(6, message(6), LEN) && mailbox_out_count() == MAILBOX_OUT_MAX);
    restart();
    assert(mailbox_out_count() == MAILBOX_OUT_MAX);
    assert(!mailbox_out_oldest(&id, got, LEN - 1, &len)); /* does not fit */
    for (uint64_t n = 1; n <= MAILBOX_OUT_MAX; n++) {
        assert(mailbox_out_oldest(&id, got, LEN, &len));
        is_message(n);
        assert(mailbox_out_confirm(n) && !mailbox_out_confirm(n));
    }
    assert(!mailbox_out_oldest(&id, got, LEN, &len));
    restart();
    assert(mailbox_next_id(&id) && id == 6);
}

static void inbox(void)
{
    assert(mailbox_reset() && !mailbox_in_next(&id, got, LEN, &len));
    for (uint64_t n = 1; n <= MAILBOX_IN_MAX; n++) receive(n);
    assert(mailbox_in_add(6, message(6), LEN) == MAILBOX_FULL);
    restart();
    assert(mailbox_in_add(6, message(6), LEN) == MAILBOX_FULL);
    assert(mailbox_in_add(3, message(3), LEN) == MAILBOX_DUPLICATE);

    next_is(1);
    assert(mailbox_in_heard(1) && mailbox_in_heard(1));
    next_is(2);
    receive(6); /* takes the place of the heard one */
    assert(mailbox_in_unheard() == MAILBOX_IN_MAX);
    for (uint64_t n = 2; n <= 6; n++) { next_is(n); assert(mailbox_in_heard(n)); }
    assert(mailbox_in_unheard() == 0 && !mailbox_in_heard(99));
    next_is(6); /* the last one again */
    restart();
    next_is(6);

    /* Everything seen before stays a duplicate, also when its file is long gone */
    for (uint64_t n = 1; n <= 6; n++) assert(mailbox_in_add(n, message(n), LEN) == MAILBOX_DUPLICATE);
    receive(20); /* gaps are fine: the other box may have dropped a recording */
    assert(mailbox_in_add(19, message(19), LEN) == MAILBOX_DUPLICATE);
    next_is(20);
}

static void power_cuts(void)
{
    /* An id is never handed out twice */
    AT_EVERY_POWER_CUT(assert(mailbox_next_id(&id)),
                       assert(mailbox_next_id(&id) && id == 2),
                       { uint64_t before = id; assert(mailbox_next_id(&id) && id >= 2 && (!done || id > before)); });

    /* An outgoing message is there completely or not at all; the older one is safe */
    AT_EVERY_POWER_CUT(assert(mailbox_out_add(1, message(1), LEN)),
                       assert(mailbox_out_add(2, message(2), LEN)),
                       {
                           assert(mailbox_out_oldest(&id, got, LEN, &len));
                           is_message(1);
                           assert(mailbox_out_count() == 2 || !done);
                           assert(mailbox_out_confirm(1));
                           if (mailbox_out_oldest(&id, got, LEN, &len)) is_message(2);
                           else assert(!done && mailbox_out_count() == 0);
                       });

    AT_EVERY_POWER_CUT({ assert(mailbox_out_add(1, message(1), LEN)); assert(mailbox_out_add(2, message(2), LEN)); },
                       assert(mailbox_out_confirm(1)),
                       {
                           assert(mailbox_out_oldest(&id, got, LEN, &len));
                           assert(id == 2 || (id == 1 && !done));
                           is_message(id);
                       });

    /* A full inbox with heard messages: the new one replaces the oldest heard one */
    AT_EVERY_POWER_CUT({
                           for (uint64_t n = 1; n <= MAILBOX_IN_MAX; n++) receive(n);
                           assert(mailbox_in_heard(1) && mailbox_in_heard(2));
                       },
                       receive(6),
                       {
                           assert(count('i') + count('h') == MAILBOX_IN_MAX);
                           mailbox_result_t again = mailbox_in_add(6, message(6), LEN);
                           assert(again == MAILBOX_DUPLICATE || (again == MAILBOX_STORED && !done));
                           for (uint64_t n = 3; n <= 6; n++) { next_is(n); assert(mailbox_in_heard(n)); }
                       });

    AT_EVERY_POWER_CUT(receive(1), assert(mailbox_in_heard(1)),
                       { next_is(1); assert(mailbox_in_unheard() == !done); });

    /* A reset that was cut off can simply be repeated */
    AT_EVERY_POWER_CUT({ receive(7); assert(mailbox_next_id(&id) && mailbox_out_add(id, message(id), LEN)); },
                       assert(mailbox_reset()),
                       {
                           assert(mailbox_reset());
                           assert(mailbox_next_id(&id) && id == 1 && mailbox_out_count() == 0);
                           receive(1);
                       });
}

int main(void)
{
    assert(mkdtemp(dir));
    assert(mailbox_init(dir));
    outbox();
    inbox();
    power_cuts();
    assert(mailbox_reset());
    char tmp[PATH_BYTES];
    path_of(tmp, "tmp");
    unlink(tmp);
    assert(rmdir(dir) == 0);
    return 0;
}
