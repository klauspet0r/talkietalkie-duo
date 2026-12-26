#include "../transfer.c"

#include <assert.h>
#include <stdlib.h>

static const uint8_t RADIO[8] = {1, 2, 3, 4, 5, 6, 7, 8};
static uint8_t packet[RADIO_PACKET + 1];
static uint8_t *frame;
static assembly_t a;

/* Sends like link_radio.c does, over a channel that loses `loss` percent both ways. */
static int send_with_loss(size_t len, uint32_t id, int loss)
{
    transfer_t t = {id, transfer_count(len)};
    uint8_t arrived[RADIO_BITS] = {0};
    int packets = 0, handed_over = 0;
    for (int round = 0; round < 200; round++) {
        bool open = false;
        for (int i = 0; i < t.count; i++) {
            if (transfer_has(arrived, i)) continue;
            open = true;
            packets++;
            size_t n = transfer_data(packet, RADIO, t, frame, len, i);
            if (rand() % 100 < loss) continue;
            uint8_t *exact = malloc(n);
            memcpy(exact, packet, n);
            handed_over += assembly_add(&a, RADIO, exact, n, false) == PACKET_COMPLETE;
            free(exact);
        }
        if (!open) {
            assert(handed_over == 1 && a.len == len && memcmp(a.frame, frame, len) == 0);
            return packets;
        }
        size_t n = assembly_status(&a, RADIO, packet, 6);
        if (a.t.transfer == id && rand() % 100 >= loss) assert(transfer_read_status(packet, n, RADIO, t, arrived));
    }
    assert(!"never complete");
    return 0;
}

static void complete_frames(void)
{
    const size_t sizes[] = {44, 45, RADIO_FRAGMENT - 1, RADIO_FRAGMENT, RADIO_FRAGMENT + 1, 480052, FRAME_MAX_BYTES};
    uint32_t id = 1;
    for (size_t i = 0; i < sizeof(sizes) / sizeof(*sizes); i++) {
        assert(send_with_loss(sizes[i], id++, 0) == transfer_count(sizes[i]));
        for (int k = 0; k < 20; k++) send_with_loss(sizes[i], id++, 30);
    }
    /* Repeats only what is missing: with 10 percent loss far less than sending twice */
    assert(send_with_loss(480052, id++, 10) < transfer_count(480052) * 13 / 10);
}

static void wrong_packets(void)
{
    transfer_t t = {77, transfer_count(5000)};
    size_t n = transfer_data(packet, RADIO, t, frame, 5000, 1);
    a.t = (transfer_t){0};
    for (size_t cut = 0; cut < n; cut++) assert(assembly_add(&a, RADIO, packet, cut, false) == PACKET_IGNORED);
    assert(assembly_add(&a, RADIO, packet, n + 1, false) == PACKET_IGNORED);
    assert(assembly_add(&a, RADIO, packet, n, true) == PACKET_IGNORED); /* large, but only small allowed */
    packet[0] ^= 1;
    assert(assembly_add(&a, RADIO, packet, n, false) == PACKET_IGNORED); /* another pair */
    packet[0] ^= 1;
    assert(assembly_add(&a, RADIO, packet, n, false) == PACKET_STORED);

    uint8_t arrived[RADIO_BITS] = {0};
    n = assembly_status(&a, RADIO, packet, 6);
    assert(transfer_read_status(packet, n, RADIO, t, arrived) && transfer_has(arrived, 1) && !transfer_has(arrived, 0));
    assert(!transfer_read_status(packet, n, RADIO, (transfer_t){78, t.count}, arrived));
    packet[14] = 0xF8, packet[15] = 0xFF; /* far behind the end */
    assert(!transfer_read_status(packet, n, RADIO, t, arrived));
}

static void random_packets(void)
{
    /* Plausible headers with random numbers; the address sanitizer watches the buffers */
    for (int i = 0; i < 300000; i++) {
        size_t n = rand() % (RADIO_PACKET + 1);
        if (rand() % 2) n = RADIO_PACKET;
        uint8_t *p = malloc(n ? n : 1);
        for (size_t k = 0; k < n && k < 40; k++) p[k] = rand();
        if (n >= RADIO_HEADER) {
            memcpy(p, RADIO, 8);
            p[8] = rand() % 3, p[9] = p[10] = p[11] = 0;
            p[12] = rand() % 2, p[13] = 0;
            p[15] = rand() % 2, p[17] = rand() % 2;
        }
        uint8_t arrived[RADIO_BITS];
        assembly_add(&a, RADIO, p, n, rand() % 2);
        transfer_read_status(p, n, RADIO, a.t, arrived);
        assert(a.have <= a.t.count && a.len <= FRAME_MAX_BYTES);
        free(p);
    }
}

static void channel_hint(void)
{
    assembly_t one = {.t = {123, 1}, .arrived = {1}};
    for (int ch = 0; ch <= 15; ch++) {
        uint8_t arrived[RADIO_BITS] = {0};
        size_t n = assembly_status(&one, RADIO, packet, ch);
        assert(n == RADIO_HEADER + 1);
        assert(transfer_read_status(packet, n, RADIO, one.t, arrived));
        assert(transfer_has(arrived, 0));
        assert(transfer_channel(one.t, arrived) == (ch <= 13 ? ch : 0));
    }
    uint8_t bits[RADIO_BITS] = {0x61};
    assert(!transfer_channel((transfer_t){123, 8}, bits));
    bits[0] = 0x60;
    assert(!transfer_channel(one.t, bits));
}

int main(void)
{
    frame = malloc(FRAME_MAX_BYTES);
    a.frame = malloc(FRAME_MAX_BYTES);
    for (size_t i = 0; i < FRAME_MAX_BYTES; i++) frame[i] = rand();
    channel_hint();
    complete_frames();
    wrong_packets();
    random_packets();
    free(frame);
    free(a.frame);
    return 0;
}
