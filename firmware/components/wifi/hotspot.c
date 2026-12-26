/* The hotspot is open because the box cannot show a password. Someone nearby could read the Wi-Fi
 * password while it is sent, so the hotspot opens by key only and closes after 5 minutes. */

#include "wifi.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "esp_http_server.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "internal.h"
#include "lwip/sockets.h"
#include "portal.h"
#include "settings.h"

#define OPEN_MS      (5 * 60 * 1000)
#define NETWORKS_MAX 16
#define HOME         "http://192.168.4.1/"

static volatile bool s_open;
static TaskHandle_t s_task;
static char s_names[NETWORKS_MAX][33];
static int s_names_count;

/* Written by the page, read by the hotspot task after it was notified. */
static int s_chosen;
static char s_password[65];
static const char *volatile s_message = "";

static const char HEAD[] =
    "<!doctype html><html lang=en><meta charset=utf-8><meta name=viewport content='width=device-width'>"
    "<title>TalkieTalkie Duo</title><style>body{max-width:24rem;margin:2rem auto;padding:0 1rem;"
    "background:#fff1d6;color:#17130f;font:1.125rem/1.5 system-ui}select,input,button{width:100%;"
    "box-sizing:border-box;margin:.25rem 0 1rem;padding:.75rem;border:2px solid;border-radius:0;font:inherit}"
    "button{background:#f33d18;font-weight:700}</style><h1>Connect your box</h1>";

static void find_networks(void)
{
    wifi_scan_config_t scan = {0};
    uint16_t count = 40;
    wifi_ap_record_t *found = calloc(count, sizeof(*found));
    s_names_count = 0;
    if (found && esp_wifi_scan_start(&scan, true) == ESP_OK
        && esp_wifi_scan_get_ap_records(&count, found) == ESP_OK) {
        for (int i = 0; i < count && s_names_count < NETWORKS_MAX; i++) { /* strongest first */
            const char *name = (const char *)found[i].ssid;
            bool known = !name[0];
            for (int k = 0; k < s_names_count; k++) known |= strcmp(s_names[k], name) == 0;
            if (!known) strlcpy(s_names[s_names_count++], name, sizeof(s_names[0]));
        }
    }
    free(found);
}

static esp_err_t show_page(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_sendstr_chunk(req, HEAD);
    if (s_message[0]) {
        httpd_resp_sendstr_chunk(req, "<p><strong>");
        httpd_resp_sendstr_chunk(req, s_message);
        httpd_resp_sendstr_chunk(req, "</strong></p>");
    }
    httpd_resp_sendstr_chunk(req, "<form method=post action=/><label for=n>Wi-Fi</label><select id=n name=n>");
    for (int i = 0; i < s_names_count; i++) {
        char option[32], name[6 * 32 + 1];
        snprintf(option, sizeof(option), "<option value=%d>", i);
        portal_escape(s_names[i], name);
        httpd_resp_sendstr_chunk(req, option);
        httpd_resp_sendstr_chunk(req, name);
        httpd_resp_sendstr_chunk(req, "</option>");
    }
    httpd_resp_sendstr_chunk(req, "</select><label for=p>Password</label><input id=p name=p type=password "
                                  "maxlength=64 autocomplete=off><button>Connect</button></form>");
    return httpd_resp_sendstr_chunk(req, NULL);
}

static esp_err_t take_form(httpd_req_t *req)
{
    char form[PORTAL_FORM_MAX + 1];
    if (req->content_len > PORTAL_FORM_MAX) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Too long");
    size_t len = 0;
    while (len < req->content_len) {
        int got = httpd_req_recv(req, form + len, req->content_len - len);
        if (got <= 0) return ESP_FAIL;
        len += got;
    }
    form[len] = '\0';

    int chosen;
    char password[65];
    bool ok = portal_read_form(form, s_names_count, &chosen, password);
    memset(form, 0, sizeof(form));
    if (!ok) {
        s_message = "A Wi-Fi password has 8 to 63 letters, digits or signs. Please try again.";
        return show_page(req);
    }
    s_chosen = chosen;
    strcpy(s_password, password);
    httpd_resp_set_type(req, "text/html");
    httpd_resp_sendstr_chunk(req, HEAD);
    httpd_resp_sendstr_chunk(req, "<p>The box tries to connect now. This page may lose its connection.</p>"
        "<p><strong>The blue light goes out:</strong> it worked, you are done.</p>"
        "<p><strong>The light stays blue for more than 30 seconds:</strong> it did not work. Join the Talkie "
        "hotspot again and check the password.</p>");
    esp_err_t err = httpd_resp_sendstr_chunk(req, NULL);
    xTaskNotifyGive(s_task);
    return err;
}

/* Phones ask for a page of their own to see whether there is internet. Sending them here makes the
 * setup page open by itself. */
static esp_err_t send_home(httpd_req_t *req, httpd_err_code_t error)
{
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", HOME);
    return httpd_resp_sendstr(req, "Open " HOME);
}

static void dns_task(void *arg)
{
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in from = {.sin_family = AF_INET, .sin_port = htons(53), .sin_addr.s_addr = htonl(INADDR_ANY)};
    struct timeval wait = {.tv_usec = 500 * 1000};
    static uint8_t packet[PORTAL_DNS_MAX];
    if (s >= 0 && bind(s, (struct sockaddr *)&from, sizeof(from)) == 0) {
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof(wait));
        while (s_open) {
            socklen_t from_len = sizeof(from);
            int len = recvfrom(s, packet, sizeof(packet), 0, (struct sockaddr *)&from, &from_len);
            if (len <= 0) continue;
            size_t answer = portal_dns_answer(packet, len, sizeof(packet), (const uint8_t[]){192, 168, 4, 1});
            if (answer) sendto(s, packet, answer, 0, (struct sockaddr *)&from, from_len);
        }
    }
    if (s >= 0) close(s);
    vTaskDelete(NULL);
}

static httpd_handle_t start_page(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = 6144;
    config.lru_purge_enable = true;
    httpd_handle_t server;
    if (httpd_start(&server, &config) != ESP_OK) return NULL;
    httpd_register_uri_handler(server, &(httpd_uri_t){.uri = "/", .method = HTTP_GET, .handler = show_page});
    httpd_register_uri_handler(server, &(httpd_uri_t){.uri = "/", .method = HTTP_POST, .handler = take_form});
    httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, send_home);
    return server;
}

/* Saved networks stay. NULL if it was stored. */
static const char *add_network(const char *ssid, const char *password)
{
    settings_t settings;
    settings_get(&settings);
    int at = 0;
    while (at < settings.wifi_count && strcmp(settings.wifi[at].ssid, ssid) != 0) at++;
    if (at == SETTINGS_WIFI_MAX) return "This box already knows four networks. Change them with the setup page on a computer.";
    if (at == settings.wifi_count) settings.wifi_count++;
    strlcpy(settings.wifi[at].ssid, ssid, sizeof(settings.wifi[at].ssid));
    strlcpy(settings.wifi[at].password, password, sizeof(settings.wifi[at].password));
    return settings_save(&settings) == ESP_OK ? NULL : "The box could not save this. Please try again.";
}

static const char *connect_to_chosen(void)
{
    const char *error = wifi_join(s_names[s_chosen], s_password);
    if (!error) error = add_network(s_names[s_chosen], s_password);
    else if (strcmp(error, "wrong_password") == 0) error = "The Wi-Fi did not accept this password.";
    else if (strcmp(error, "no_address") == 0) error = "The router did not answer properly. Restart it and try again.";
    else error = "The box could not reach this Wi-Fi. Move it closer and try again.";
    memset(s_password, 0, sizeof(s_password));
    return error;
}

static void hotspot_task(void *arg)
{
    wifi_take(portMAX_DELAY);
    find_networks();

    uint8_t mac[6];
    wifi_config_t config = {.ap = {.authmode = WIFI_AUTH_OPEN, .max_connection = 2}};
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
    config.ap.ssid_len = snprintf((char *)config.ap.ssid, sizeof(config.ap.ssid), "Talkie-%02X%02X", mac[4], mac[5]);
    s_message = "";
    if (esp_wifi_set_mode(WIFI_MODE_APSTA) == ESP_OK && esp_wifi_set_config(WIFI_IF_AP, &config) == ESP_OK) {
        httpd_handle_t server = start_page();
        xTaskCreate(dns_task, "dns", 3072, NULL, 4, NULL);
        int64_t end = esp_timer_get_time() + OPEN_MS * 1000LL;
        bool done = !server;
        while (!done) {
            int64_t left_ms = (end - esp_timer_get_time()) / 1000;
            if (left_ms <= 0 || !ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(left_ms))) break;
            vTaskDelay(pdMS_TO_TICKS(1000)); /* the answer page still has to reach the phone */
            const char *error = connect_to_chosen();
            if (error) s_message = error;
            else done = true;
        }
        if (server) httpd_stop(server);
    }
    esp_wifi_set_mode(WIFI_MODE_STA);
    wifi_give();
    s_open = false;
    vTaskDelete(NULL);
}

bool wifi_hotspot_is_open(void)
{
    return s_open;
}

void wifi_hotspot_open(void)
{
    if (s_open) return;
    s_open = true;
    if (xTaskCreate(hotspot_task, "hotspot", 6144, NULL, 4, &s_task) != pdPASS) s_open = false;
}
