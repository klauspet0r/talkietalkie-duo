/* The commands of docs/PROTOCOL.md. Never log anything in here: lines carry secrets. */

#include "usb_commands.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "esp_app_desc.h"
#include "esp_mac.h"
#include "mbedtls/base64.h"
#include "mbedtls/platform_util.h"
#include "settings.h"

static const char *const MODES[] = {[DUO_MODE_EASY] = "easy", [DUO_MODE_WIFI] = "wifi", [DUO_MODE_LONG] = "long"};
static const char *(*s_wifi_test)(const char *ssid);

void settings_usb_wifi_test(const char *(*test)(const char *ssid))
{
    s_wifi_test = test;
}

/* cJSON calls itself for every level, the longest valid command has three. */
static bool too_deep(const char *json)
{
    int depth = 0;
    bool text = false;
    for (; *json; json++) {
        if (text && *json == '\\' && json[1]) json++;
        else if (*json == '"') text = !text;
        else if (!text && (*json == '{' || *json == '[') && ++depth > 4) return true;
        else if (!text && (*json == '}' || *json == ']')) depth--;
    }
    return false;
}

/* Absent is fine and changes nothing. False if it is no text or too long. */
static bool take_text(const cJSON *from, const char *name, char *to, size_t cap)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(from, name);
    if (!item) return true;
    if (!cJSON_IsString(item) || strlen(item->valuestring) >= cap) return false;
    memset(to, 0, cap);
    strcpy(to, item->valuestring);
    return true;
}

static bool valid_password(const char *password)
{
    size_t len = strlen(password);
    if (len == 64) return strspn(password, "0123456789abcdefABCDEF") == 64;
    return len == 0 || (len >= 8 && len <= 63);
}

static const char *stored_password(const settings_t *settings, const char *ssid)
{
    for (int i = 0; i < settings->wifi_count; i++) {
        if (strcmp(settings->wifi[i].ssid, ssid) == 0) return settings->wifi[i].password;
    }
    return NULL;
}

static bool take_wifi(const cJSON *list, const settings_t *old, settings_t *new)
{
    if (!list) return true;
    if (!cJSON_IsArray(list) || cJSON_GetArraySize(list) > SETTINGS_WIFI_MAX) return false;
    memset(new->wifi, 0, sizeof(new->wifi));
    new->wifi_count = 0;
    const cJSON *entry;
    cJSON_ArrayForEach(entry, list) {
        settings_wifi_t *wifi = &new->wifi[new->wifi_count++];
        if (!cJSON_IsObject(entry) || !take_text(entry, "ssid", wifi->ssid, sizeof(wifi->ssid))
            || !wifi->ssid[0]) return false;
        if (!cJSON_HasObjectItem(entry, "password")) {
            const char *password = stored_password(old, wifi->ssid);
            if (!password) return false;
            strcpy(wifi->password, password);
        } else if (!take_text(entry, "password", wifi->password, sizeof(wifi->password))
                   || !valid_password(wifi->password)) {
            return false;
        }
    }
    return true;
}

static bool take_pairing(const cJSON *command, settings_t *new)
{
    const cJSON *secret = cJSON_GetObjectItemCaseSensitive(command, "secret");
    const cJSON *box = cJSON_GetObjectItemCaseSensitive(command, "box");
    if (!secret && !box) return true;
    /* The letter decides which key is used for sending, so it only changes with a secret. */
    if (!cJSON_IsString(secret) || !cJSON_IsString(box)) return false;
    if (strcmp(box->valuestring, "a") != 0 && strcmp(box->valuestring, "b") != 0) return false;
    size_t len;
    if (mbedtls_base64_decode(new->secret, sizeof(new->secret), &len, (const uint8_t *)secret->valuestring,
                              strlen(secret->valuestring)) != 0 || len != sizeof(new->secret)) return false;
    new->box = (duo_box_t)box->valuestring[0];
    new->paired = true;
    return true;
}

static bool take_mode(const cJSON *command, settings_t *new)
{
    const cJSON *mode = cJSON_GetObjectItemCaseSensitive(command, "mode");
    if (!mode) return true;
    if (!cJSON_IsString(mode)) return false;
    for (int i = 0; i < 3; i++) {
        if (strcmp(mode->valuestring, MODES[i]) == 0) {
            new->mode = (duo_mode_t)i;
            return true;
        }
    }
    return false;
}

static bool take_broker(const cJSON *command, settings_t *new)
{
    if (cJSON_HasObjectItem(command, "broker")) {
        memset(new->broker_user, 0, sizeof(new->broker_user));
        memset(new->broker_password, 0, sizeof(new->broker_password));
    }
    if (!take_text(command, "broker", new->broker_uri, sizeof(new->broker_uri))
        || !take_text(command, "broker_user", new->broker_user, sizeof(new->broker_user))
        || !take_text(command, "broker_password", new->broker_password, sizeof(new->broker_password))) return false;
    const char *uri = new->broker_uri;
    return !uri[0] || (strncmp(uri, "mqtts://", 8) == 0 && uri[8]) || (strncmp(uri, "mqtt://", 7) == 0 && uri[7]);
}

static const char *set(const cJSON *command, usb_result_t *result)
{
    settings_t old, new;
    settings_get(&old);
    new = old;

    const char *error = NULL;
    if (!take_pairing(command, &new) || !take_mode(command, &new) || !take_broker(command, &new)
        || !take_wifi(cJSON_GetObjectItemCaseSensitive(command, "wifi"), &old, &new)) error = "bad_request";
    else if (!new.paired) error = "not_paired";
    else if (settings_save(&new) != ESP_OK) error = "storage";
    else {
        bool same = old.paired && old.box == new.box && memcmp(old.secret, new.secret, sizeof(old.secret)) == 0;
        *result = same ? USB_CHANGED : USB_NEW_PAIRING;
    }
    mbedtls_platform_zeroize(&old, sizeof(old));
    mbedtls_platform_zeroize(&new, sizeof(new));
    return error;
}

static const char *test_wifi(const cJSON *command)
{
    const cJSON *ssid = cJSON_GetObjectItemCaseSensitive(command, "ssid");
    if (!cJSON_IsString(ssid)) return "bad_request";
    settings_t settings;
    settings_get(&settings);
    bool known = stored_password(&settings, ssid->valuestring) != NULL;
    mbedtls_platform_zeroize(&settings, sizeof(settings));
    if (!known) return "unknown_wifi";
    return s_wifi_test ? s_wifi_test(ssid->valuestring) : "not_ready";
}

static void info(cJSON *answer)
{
    settings_t settings;
    settings_get(&settings);
    char device[13] = "", box[2] = "", pair[9] = "";
    uint8_t mac[6];
    if (esp_read_mac(mac, ESP_MAC_WIFI_STA) == ESP_OK) {
        for (int i = 0; i < 6; i++) sprintf(device + 2 * i, "%02x", mac[i]);
    }
    if (settings.paired) {
        frame_keys_t keys;
        box[0] = settings.box;
        if (frame_derive_keys(settings.secret, settings.box, &keys)) {
            for (int i = 0; i < 4; i++) sprintf(pair + 2 * i, "%02x", keys.pair[i]);
        }
        mbedtls_platform_zeroize(&keys, sizeof(keys));
    }
    cJSON_AddStringToObject(answer, "version", esp_app_get_description()->version);
    cJSON_AddStringToObject(answer, "device", device);
    cJSON_AddStringToObject(answer, "box", box);
    cJSON_AddStringToObject(answer, "mode", MODES[settings.mode]);
    cJSON_AddStringToObject(answer, "pair", pair);
    cJSON *wifi = cJSON_AddArrayToObject(answer, "wifi");
    for (int i = 0; i < settings.wifi_count; i++) {
        cJSON_AddItemToArray(wifi, cJSON_CreateString(settings.wifi[i].ssid));
    }
    cJSON_AddStringToObject(answer, "broker", settings.broker_uri);
    mbedtls_platform_zeroize(&settings, sizeof(settings));
}

char *usb_command(const char *json, usb_result_t *result)
{
    *result = USB_UNCHANGED;
    cJSON *command = too_deep(json) ? NULL : cJSON_Parse(json);
    cJSON *answer = cJSON_CreateObject();
    cJSON *ok = cJSON_AddTrueToObject(answer, "ok");
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(command, "cmd");
    const char *cmd = cJSON_IsString(item) ? item->valuestring : "";

    const char *error = NULL;
    if (strcmp(cmd, "info") == 0) info(answer);
    else if (strcmp(cmd, "set") == 0) error = set(command, result);
    else if (strcmp(cmd, "test_wifi") == 0) error = test_wifi(command);
    else error = "bad_request";

    if (error && ok) {
        cJSON_SetBoolValue(ok, false);
        cJSON_AddStringToObject(answer, "error", error);
    }
    char *text = cJSON_PrintUnformatted(answer);
    cJSON_Delete(answer);
    cJSON_Delete(command);
    return text;
}
