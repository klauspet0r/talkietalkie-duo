#include "portal.h"

#include <stdlib.h>
#include <string.h>

size_t portal_dns_answer(uint8_t *packet, size_t len, size_t cap, const uint8_t ip[4])
{
    enum { HEADER = 12, ANSWER = 16 };
    if (len < HEADER || (packet[2] & 0xF8) != 0 || packet[4] != 0 || packet[5] != 1) return 0;

    size_t at = HEADER;
    while (at < len && packet[at] != 0) {
        if (packet[at] > 63) return 0;
        at += packet[at] + 1;
    }
    if (at + 5 > len) return 0;
    bool ipv4 = packet[at + 1] == 0 && packet[at + 2] == 1;
    size_t end = at + 5;
    if (end + ANSWER > cap) return 0;

    packet[2] |= 0x84; /* answer, authoritative */
    packet[3] = 0;
    memset(packet + 6, 0, 6);
    if (!ipv4) return end; /* exists, but not in this form */
    packet[7] = 1;
    const uint8_t answer[ANSWER] = {0xC0, HEADER, 0, 1, 0, 1, 0, 0, 0, 10, 0, 4, ip[0], ip[1], ip[2], ip[3]};
    memcpy(packet + end, answer, ANSWER);
    return end + ANSWER;
}

static int hex(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    c |= 0x20;
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

bool portal_read_form(const char *form, int networks, int *network, char password[65])
{
    if (strncmp(form, "n=", 2) != 0) return false;
    char *end;
    long n = strtol(form + 2, &end, 10);
    if (end == form + 2 || n < 0 || n >= networks || strncmp(end, "&p=", 3) != 0) return false;

    size_t len = 0;
    for (const char *in = end + 3; *in && *in != '&'; in++) {
        char c = *in == '+' ? ' ' : *in;
        if (c == '%') {
            int high = hex(in[1]), low = high < 0 ? -1 : hex(in[2]);
            if (low < 0) return false;
            c = (char)(high << 4 | low);
            in += 2;
        }
        if (len == 64 || c < ' ' || c > '~') return false;
        password[len++] = c;
    }
    password[len] = '\0';
    *network = (int)n;
    if (len == 64) return strspn(password, "0123456789abcdefABCDEF") == 64;
    return len == 0 || len >= 8;
}

void portal_escape(const char *text, char *out)
{
    for (; *text; text++) {
        const char *safe = *text == '&' ? "&amp;" : *text == '<' ? "&lt;" : *text == '>' ? "&gt;"
                         : *text == '"' ? "&quot;" : *text == '\'' ? "&#39;" : NULL;
        if (safe) {
            strcpy(out, safe);
            out += strlen(safe);
        } else {
            *out++ = *text;
        }
    }
    *out = '\0';
}
