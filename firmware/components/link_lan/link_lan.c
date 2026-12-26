#include "link_lan.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "mdns.h"

#define SERVICE    "_ttduo"
#define PROTOCOL   "_tcp"
#define PORT       47110

/* Together less than 3 s, also when the other box has moved to a new address. */
#define CONNECT_MS 700
#define FIND_MS    1000
#define ADDRESS_MS 500

#define TRANSFER_MS 15000 /* for one complete frame */
#define SILENCE_MS  2000  /* nothing at all for this long: give up */

static const char *TAG = "lan";

static const frame_keys_t *s_keys;
static bool (*s_connected)(void);
static duo_link_rx_cb s_on_frame;
static void *s_ctx;
static int s_listener = -1;
static struct sockaddr_in s_other; /* port 0: not known */

static void instance_name(char name[32], char box)
{
    for (int i = 0; i < 8; i++) sprintf(name + 2 * i, "%02x", s_keys->lan[i]);
    sprintf(name + 16, "-%c", box);
}

static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

static void set_silence_limit(int s)
{
    struct timeval limit = {.tv_sec = SILENCE_MS / 1000};
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof(limit));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &limit, sizeof(limit));
}

/* ---- Receiving ---- */

static bool read_all(int s, uint8_t *data, size_t len, int64_t end)
{
    while (len > 0 && now_ms() < end) {
        int got = recv(s, data, len, 0);
        if (got <= 0) return false;
        data += got;
        len -= got;
    }
    return len == 0;
}

static void receive(int s)
{
    int64_t end = now_ms() + TRANSFER_MS;
    uint8_t size[4];
    if (!read_all(s, size, sizeof(size), end)) return;
    uint32_t len = size[0] | size[1] << 8 | size[2] << 16 | (uint32_t)size[3] << 24;
    if (len < FRAME_HEADER_BYTES + FRAME_TAG_BYTES || len > FRAME_MAX_BYTES) return;
    uint8_t *frame = malloc(len);
    if (!frame) return;
    if (read_all(s, frame, len, end)) s_on_frame(DUO_PATH_LAN, frame, len, s_ctx);
    free(frame);
}

static void server_task(void *arg)
{
    while (true) {
        int s = accept(s_listener, NULL, NULL);
        if (s < 0) {
            if (s_listener < 0) break;
            vTaskDelay(pdMS_TO_TICKS(200));
            continue;
        }
        set_silence_limit(s);
        receive(s);
        close(s);
    }
    vTaskDelete(NULL);
}

/* ---- Sending ---- */

static bool find_other(void)
{
    char name[32];
    instance_name(name, s_keys->me == DUO_BOX_A ? DUO_BOX_B : DUO_BOX_A);
    s_other = (struct sockaddr_in){.sin_family = AF_INET};

    mdns_result_t *found = NULL;
    if (mdns_query_srv(name, SERVICE, PROTOCOL, FIND_MS, &found) != ESP_OK || !found) return false;
    esp_ip4_addr_t address = {0};
    for (mdns_ip_addr_t *a = found->addr; a; a = a->next) {
        if (a->addr.type == ESP_IPADDR_TYPE_V4) address = a->addr.u_addr.ip4;
    }
    if (!address.addr && found->hostname) mdns_query_a(found->hostname, ADDRESS_MS, &address);
    if (address.addr) {
        s_other.sin_addr.s_addr = address.addr;
        s_other.sin_port = htons(found->port);
    }
    mdns_query_results_free(found);
    return s_other.sin_port != 0;
}

static int connect_other(void)
{
    if (!s_other.sin_port) return -1;
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) return -1;
    fcntl(s, F_SETFL, O_NONBLOCK);
    bool connected = connect(s, (struct sockaddr *)&s_other, sizeof(s_other)) == 0;
    if (!connected && errno == EINPROGRESS) {
        fd_set writable;
        FD_ZERO(&writable);
        FD_SET(s, &writable);
        struct timeval limit = {.tv_usec = CONNECT_MS * 1000};
        int error = 0;
        socklen_t len = sizeof(error);
        connected = select(s + 1, NULL, &writable, NULL, &limit) == 1
                 && getsockopt(s, SOL_SOCKET, SO_ERROR, &error, &len) == 0 && error == 0;
    }
    if (!connected) { /* look for the other box again, it may have a new address */
        close(s);
        s_other.sin_port = 0;
        return -1;
    }
    fcntl(s, F_SETFL, 0);
    set_silence_limit(s);
    return s;
}

static bool write_all(int s, const uint8_t *data, size_t len, int64_t end)
{
    while (len > 0 && now_ms() < end) {
        int sent = send(s, data, len, 0);
        if (sent <= 0) return false;
        data += sent;
        len -= sent;
    }
    return len == 0;
}

static bool lan_send(const uint8_t *frame, size_t len)
{
    int s = connect_other();
    if (s < 0 && find_other()) s = connect_other();
    if (s < 0) return false;
    int64_t end = now_ms() + TRANSFER_MS;
    const uint8_t size[4] = {len, len >> 8, len >> 16, len >> 24};
    bool ok = write_all(s, size, sizeof(size), end) && write_all(s, frame, len, end);
    close(s);
    return ok;
}

/* ---- Link ---- */

static bool lan_ready(void)
{
    return s_connected();
}

static bool announce(void)
{
    char name[32], host[40];
    instance_name(name, s_keys->me);
    snprintf(host, sizeof(host), "ttduo-%s", name);
    return mdns_init() == ESP_OK && mdns_hostname_set(host) == ESP_OK
        && mdns_service_add(name, SERVICE, PROTOCOL, PORT, NULL, 0) == ESP_OK;
}

static bool lan_start(duo_link_rx_cb on_frame, void *ctx)
{
    s_on_frame = on_frame;
    s_ctx = ctx;
    struct sockaddr_in me = {
        .sin_family = AF_INET, .sin_port = htons(PORT), .sin_addr.s_addr = htonl(INADDR_ANY),
    };
    int yes = 1;
    s_listener = socket(AF_INET, SOCK_STREAM, 0);
    if (s_listener < 0) return false;
    setsockopt(s_listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    if (bind(s_listener, (struct sockaddr *)&me, sizeof(me)) != 0 || listen(s_listener, 2) != 0 || !announce()
        || xTaskCreate(server_task, "lan", 4096, NULL, 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Could not start");
        close(s_listener);
        s_listener = -1;
        return false;
    }
    return true;
}

static void lan_stop(void)
{
    int listener = s_listener;
    s_listener = -1; /* ends the server task */
    close(listener);
    mdns_free();
}

const duo_link_t *link_lan(const frame_keys_t *keys, bool (*connected)(void))
{
    static const duo_link_t link = {DUO_PATH_LAN, lan_start, lan_ready, lan_send, lan_stop};
    s_keys = keys;
    s_connected = connected;
    return &link;
}
