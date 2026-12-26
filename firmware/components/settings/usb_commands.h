#pragma once

#include <stdbool.h>

#define USB_LINE_MAX 2048 /* including the prefix */

typedef enum { USB_UNCHANGED, USB_CHANGED, USB_NEW_PAIRING } usb_result_t;

/* Runs one command (JSON, without the prefix) and returns the answer, to be freed by the caller.
 * NULL if there is not enough memory. */
char *usb_command(const char *json, usb_result_t *result);
