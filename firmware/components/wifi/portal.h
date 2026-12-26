#pragma once
/* Everything of the setup page that reads what strangers send. Plain C, testable on a PC. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PORTAL_DNS_MAX  512
#define PORTAL_FORM_MAX 400

/* Turns a DNS question into the answer "that is me" in place, so that phones open the page by
 * themselves. Returns the new length, 0 to stay silent. `cap` is at least PORTAL_DNS_MAX. */
size_t portal_dns_answer(uint8_t *packet, size_t len, size_t cap, const uint8_t ip[4]);

/* `n=<number>&p=<password>`, as sent by the form. */
bool portal_read_form(const char *form, int networks, int *network, char password[65]);

/* Text for use in HTML. `out` needs 6 bytes per character and one more. */
void portal_escape(const char *text, char *out);
