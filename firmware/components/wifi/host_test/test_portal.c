#include "../portal.c"

#include <assert.h>
#include <stdio.h>

static const uint8_t IP[4] = {192, 168, 4, 1};

static void dns(void)
{
    const uint8_t question[] = "\x12\x34\x01\x00\x00\x01\x00\x00\x00\x00\x00\x00\x03www\x01" "a\x00\x00\x01\x00\x01";
    const size_t len = sizeof(question) - 1;
    uint8_t packet[PORTAL_DNS_MAX];

    memcpy(packet, question, len);
    assert(portal_dns_answer(packet, len, sizeof(packet), IP) == len + 16);
    assert(packet[0] == 0x12 && packet[2] & 0x80 && packet[7] == 1 && !memcmp(packet + len + 12, IP, 4));

    memcpy(packet, question, len);
    packet[len - 3] = 28; /* IPv6: known, no address */
    assert(portal_dns_answer(packet, len, sizeof(packet), IP) == len && packet[7] == 0);

    /* Cut off anywhere; the exact copy lets the address sanitizer see reads past the end */
    for (size_t n = 0; n < len; n++) {
        uint8_t *cut = malloc(n ? n : 1);
        memcpy(cut, question, n);
        assert(portal_dns_answer(cut, n, n, IP) == 0);
        free(cut);
    }

    /* Labels that point outside, no room for the answer, answers instead of questions */
    memset(packet, 63, sizeof(packet));
    memcpy(packet, question, 12);
    assert(portal_dns_answer(packet, sizeof(packet), sizeof(packet), IP) == 0);
    memset(packet + 12, 1, sizeof(packet) - 12);
    packet[sizeof(packet) - 6] = 0;
    packet[sizeof(packet) - 5] = 0;
    assert(portal_dns_answer(packet, sizeof(packet), sizeof(packet), IP) == 0);
    memcpy(packet, question, len);
    packet[2] = 0x81;
    assert(portal_dns_answer(packet, len, sizeof(packet), IP) == 0);
}

static void form(void)
{
    int n = -1;
    char p[65];
    assert(portal_read_form("n=2&p=a+b%26%3D%25%2Bcd", 3, &n, p) && n == 2 && !strcmp(p, "a b&=%+cd"));
    assert(portal_read_form("n=0&p=", 1, &n, p) && n == 0 && !p[0]);
    const char *bad[] = {"", "n=", "n=&p=12345678", "n=3&p=12345678", "n=-1&p=12345678", "n=1", "p=12345678&n=1",
                         "n=1&p=short", "n=1&p=1234567%", "n=1&p=1234567%4", "n=1&p=1234567%zz", "n=1&p=1234567%00",
                         "n=99999999999999999999&p=12345678", "n=1&p=1234567%C3%BC"};
    for (size_t i = 0; i < sizeof(bad) / sizeof(*bad); i++) assert(!portal_read_form(bad[i], 3, &n, p));

    char text[100] = "n=1&p=";
    memset(text + 6, 'a', 64);
    assert(portal_read_form(text, 3, &n, p) && n == 1 && strlen(p) == 64); /* a key in hex */
    text[10] = 'x';
    assert(!portal_read_form(text, 3, &n, p));
    memset(text + 6, 'a', 65);
    assert(!portal_read_form(text, 3, &n, p));
}

static void escape(void)
{
    char out[6 * 32 + 1];
    portal_escape("<script>\"'&", out);
    assert(!strcmp(out, "&lt;script&gt;&quot;&#39;&amp;"));
    char worst[33];
    memset(worst, '"', 32);
    worst[32] = '\0';
    portal_escape(worst, out);
    assert(strlen(out) == 6 * 32);
}

int main(void)
{
    dns();
    form();
    escape();
    return 0;
}
