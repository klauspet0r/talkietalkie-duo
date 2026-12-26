/* One file per message. The first letter says what it is, then the id as 16 hex digits:
 *   o  outgoing, not confirmed    i  incoming, unheard    h  incoming, heard
 * `next` holds the next message id. Everything is written to `tmp` first and then renamed.
 *
 * Incoming ids only ever grow and the newest incoming file is never deleted, so its id is also
 * the last id received. Nothing else has to be saved for recognising duplicates. */

#define _POSIX_C_SOURCE 200809L

#include "mailbox.h"

#include <dirent.h>
#include <errno.h>
#include <inttypes.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define PATH_BYTES 64
#define FILES_MAX  (MAILBOX_OUT_MAX + MAILBOX_IN_MAX + 1) /* one more while the oldest is replaced */

typedef struct {
    char kind;
    uint64_t id;
} entry_t;

static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER; /* the app and the router both use it */
static char s_dir[PATH_BYTES - 20];
static entry_t s_files[FILES_MAX];
static int s_count;
static uint64_t s_next_id;

static void path_of(char *path, const char *name)
{
    snprintf(path, PATH_BYTES, "%s/%s", s_dir, name);
}

static void path_of_entry(char *path, char kind, uint64_t id)
{
    snprintf(path, PATH_BYTES, "%s/%c%016" PRIx64, s_dir, kind, id);
}

static int count(char kind)
{
    int n = 0;
    for (int i = 0; i < s_count; i++) n += s_files[i].kind == kind;
    return n;
}

static entry_t *find(char kind, uint64_t id)
{
    for (int i = 0; i < s_count; i++) {
        if (s_files[i].kind == kind && s_files[i].id == id) return &s_files[i];
    }
    return NULL;
}

static entry_t *oldest(char kind)
{
    entry_t *best = NULL;
    for (int i = 0; i < s_count; i++) {
        if (s_files[i].kind == kind && (!best || s_files[i].id < best->id)) best = &s_files[i];
    }
    return best;
}

static entry_t *newest(char kind)
{
    entry_t *best = NULL;
    for (int i = 0; i < s_count; i++) {
        if (s_files[i].kind == kind && (!best || s_files[i].id > best->id)) best = &s_files[i];
    }
    return best;
}

static bool write_file(const char *path, const void *data, size_t len)
{
    char tmp[PATH_BYTES];
    path_of(tmp, "tmp");
    FILE *f = fopen(tmp, "wb");
    if (!f) return false;
    bool ok = fwrite(data, 1, len, f) == len && fflush(f) == 0 && fsync(fileno(f)) == 0;
    ok = fclose(f) == 0 && ok;
    ok = ok && rename(tmp, path) == 0;
    if (!ok) unlink(tmp);
    return ok;
}

static bool read_file(const char *path, void *data, size_t cap, size_t *len)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    *len = fread(data, 1, cap, f);
    bool ok = !ferror(f) && *len > 0 && fgetc(f) == EOF;
    fclose(f);
    return ok;
}

static bool delete_entry(entry_t *entry)
{
    char path[PATH_BYTES];
    path_of_entry(path, entry->kind, entry->id);
    if (unlink(path) != 0 && errno != ENOENT) return false;
    *entry = s_files[--s_count];
    return true;
}

static bool add_entry(char kind, uint64_t id, const uint8_t *data, size_t len)
{
    char path[PATH_BYTES];
    path_of_entry(path, kind, id);
    if (len == 0 || s_count == FILES_MAX || !write_file(path, data, len)) return false;
    s_files[s_count++] = (entry_t){kind, id};
    return true;
}

static bool load_entry(const entry_t *entry, uint64_t *id, uint8_t *data, size_t cap, size_t *len)
{
    char path[PATH_BYTES];
    path_of_entry(path, entry->kind, entry->id);
    if (!read_file(path, data, cap, len)) return false;
    *id = entry->id;
    return true;
}

static bool scan(void)
{
    DIR *dir = opendir(s_dir);
    if (!dir) return false;
    s_count = 0;
    struct dirent *file;
    while ((file = readdir(dir)) != NULL && s_count < FILES_MAX) {
        entry_t entry;
        char end;
        if (strlen(file->d_name) == 17 && strchr("oih", file->d_name[0])
            && sscanf(file->d_name, "%c%16" SCNx64 "%c", &entry.kind, &entry.id, &end) == 2) {
            s_files[s_count++] = entry;
        }
    }
    closedir(dir);

    /* Power went off between storing a new message and removing the oldest heard one */
    if (count('i') + count('h') > MAILBOX_IN_MAX && count('h') > 0) delete_entry(oldest('h'));

    char path[PATH_BYTES];
    size_t len;
    path_of(path, "next");
    if (!read_file(path, &s_next_id, sizeof(s_next_id), &len) || len != sizeof(s_next_id)) s_next_id = 1;
    entry_t *last = newest('o');
    if (last && last->id >= s_next_id) s_next_id = last->id + 1;
    return true;
}

bool mailbox_init(const char *dir)
{
    if (strlen(dir) >= sizeof(s_dir)) return false;
    pthread_mutex_lock(&s_lock);
    strcpy(s_dir, dir);
    bool ok = scan();
    pthread_mutex_unlock(&s_lock);
    return ok;
}

bool mailbox_reset(void)
{
    pthread_mutex_lock(&s_lock);
    bool ok = true;
    while (ok && s_count > 0) ok = delete_entry(&s_files[0]);
    char path[PATH_BYTES];
    path_of(path, "next");
    if (ok) ok = unlink(path) == 0 || errno == ENOENT;
    if (ok) s_next_id = 1;
    pthread_mutex_unlock(&s_lock);
    return ok;
}

bool mailbox_next_id(uint64_t *id)
{
    pthread_mutex_lock(&s_lock);
    char path[PATH_BYTES];
    path_of(path, "next");
    uint64_t next = s_next_id + 1;
    bool ok = write_file(path, &next, sizeof(next));
    if (ok) {
        *id = s_next_id;
        s_next_id = next;
    }
    pthread_mutex_unlock(&s_lock);
    return ok;
}

bool mailbox_out_add(uint64_t id, const uint8_t *frame, size_t len)
{
    pthread_mutex_lock(&s_lock);
    bool ok = count('o') < MAILBOX_OUT_MAX && !find('o', id) && add_entry('o', id, frame, len);
    pthread_mutex_unlock(&s_lock);
    return ok;
}

bool mailbox_out_oldest(uint64_t *id, uint8_t *frame, size_t cap, size_t *len)
{
    pthread_mutex_lock(&s_lock);
    entry_t *entry = oldest('o');
    bool ok = entry && load_entry(entry, id, frame, cap, len);
    pthread_mutex_unlock(&s_lock);
    return ok;
}

bool mailbox_out_confirm(uint64_t id)
{
    pthread_mutex_lock(&s_lock);
    entry_t *entry = find('o', id);
    bool ok = entry && delete_entry(entry);
    pthread_mutex_unlock(&s_lock);
    return ok;
}

int mailbox_out_count(void)
{
    pthread_mutex_lock(&s_lock);
    int n = count('o');
    pthread_mutex_unlock(&s_lock);
    return n;
}

mailbox_result_t mailbox_in_add(uint64_t id, const uint8_t *body, size_t len)
{
    pthread_mutex_lock(&s_lock);
    mailbox_result_t result;
    entry_t *unheard = newest('i'), *heard = newest('h');
    if ((unheard && id <= unheard->id) || (heard && id <= heard->id)) {
        result = MAILBOX_DUPLICATE;
    } else if (count('i') >= MAILBOX_IN_MAX) {
        result = MAILBOX_FULL;
    } else if (!add_entry('i', id, body, len)) {
        result = MAILBOX_FAILED;
    } else {
        result = MAILBOX_STORED;
        if (count('i') + count('h') > MAILBOX_IN_MAX) delete_entry(oldest('h'));
    }
    pthread_mutex_unlock(&s_lock);
    return result;
}

bool mailbox_in_next(uint64_t *id, uint8_t *body, size_t cap, size_t *len)
{
    pthread_mutex_lock(&s_lock);
    entry_t *entry = oldest('i');
    if (!entry) entry = newest('h');
    bool ok = entry && load_entry(entry, id, body, cap, len);
    pthread_mutex_unlock(&s_lock);
    return ok;
}

bool mailbox_in_heard(uint64_t id)
{
    pthread_mutex_lock(&s_lock);
    entry_t *entry = find('i', id);
    bool ok = find('h', id) != NULL;
    if (entry) {
        char from[PATH_BYTES], to[PATH_BYTES];
        path_of_entry(from, 'i', id);
        path_of_entry(to, 'h', id);
        ok = rename(from, to) == 0;
        if (ok) entry->kind = 'h';
    }
    pthread_mutex_unlock(&s_lock);
    return ok;
}

int mailbox_in_unheard(void)
{
    pthread_mutex_lock(&s_lock);
    int n = count('i');
    pthread_mutex_unlock(&s_lock);
    return n;
}
