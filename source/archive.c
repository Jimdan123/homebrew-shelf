#include "archive.h"
#include "install.h"
#include "net.h"
#include "ui.h"
#include <3ds.h>
#include <jansson.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define META_LIMIT (8 * 1024 * 1024)
#define ITEM_DEFAULT "GBA-CIA-3DS"

typedef struct { char *data; size_t used, capacity; } Memory;

static bool memorySink(void *user, const void *data, size_t len) {
    Memory *m = user;
    if (len > m->capacity - m->used) return false;
    memcpy(m->data + m->used, data, len);
    m->used += len;
    return true;
}

static bool metadataProgress(void *user, unsigned long long now, unsigned long long total) {
    (void)user;
    hidScanInput();
    if (hidKeysDown() & KEY_B) return false;
    uiProgress("Reading Archive.org", NULL, now, total);
    return true;
}

static bool installProgress(void *user, unsigned long long now, unsigned long long total) {
    (void)user;
    hidScanInput();
    if (hidKeysDown() & KEY_B) return false;
    uiProgress("Installing CIA", NULL, now, total);
    return true;
}

static void waitMessage(const char *title, bool good, const char *body) {
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & (KEY_A | KEY_B)) break;
        uiMessage(title, good, body, "A / B  OK");
    }
}

static bool keyboardText(const char *hint, const char *initial, char *out, size_t outSize) {
    SwkbdState kb;
    char seed[256];
    snprintf(seed, sizeof(seed), "%s", initial ? initial : "");
    memset(out, 0, outSize);
    swkbdInit(&kb, SWKBD_TYPE_NORMAL, 2, (int)outSize - 1);
    swkbdSetHintText(&kb, hint);
    if (seed[0]) swkbdSetInitialText(&kb, seed);
    return swkbdInputText(&kb, out, outSize) == SWKBD_BUTTON_CONFIRM;
}

static bool validIdentifier(const char *s) {
    if (!s || !*s || strlen(s) > 100) return false;
    for (; *s; s++)
        if (!isalnum((unsigned char)*s) && *s != '-' && *s != '_' && *s != '.') return false;
    return true;
}

static bool validCiaName(const char *s) {
    size_t n = s ? strlen(s) : 0;
    if (n < 5 || n > 240 || strcasecmp(s + n - 4, ".cia")) return false;
    return !strstr(s, "..") && !strchr(s, '/') && !strchr(s, '\\');
}

static char *urlEncode(const char *s) {
    static const char hex[] = "0123456789ABCDEF";
    size_t n = strlen(s);
    char *out = malloc(n * 3 + 1), *p = out;
    if (!out) return NULL;
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') *p++ = (char)c;
        else { *p++ = '%'; *p++ = hex[c >> 4]; *p++ = hex[c & 15]; }
    }
    *p = 0;
    return out;
}

static bool findCiaSize(const char *json, size_t len, const char *wanted,
                        unsigned long long *size, char *err, size_t errSize) {
    json_error_t je;
    json_t *root = json_loadb(json, len, 0, &je);
    if (!json_is_object(root)) {
        snprintf(err, errSize, "Archive.org returned invalid metadata");
        if (root) json_decref(root);
        return false;
    }
    json_t *files = json_object_get(root, "files");
    bool found = false;
    size_t i;
    json_t *file;
    json_array_foreach(files, i, file) {
        const char *name = json_string_value(json_object_get(file, "name"));
        if (!name || strcmp(name, wanted)) continue;
        const char *s = json_string_value(json_object_get(file, "size"));
        json_t *number = json_object_get(file, "size");
        if (s) *size = strtoull(s, NULL, 10);
        else if (json_is_integer(number) && json_integer_value(number) >= 0)
            *size = (unsigned long long)json_integer_value(number);
        else *size = 0;
        found = true;
        break;
    }
    json_decref(root);
    if (!found) snprintf(err, errSize, "That CIA filename was not found in this Archive.org item");
    return found;
}

void archiveInstall(void) {
    char item[104] = ITEM_DEFAULT, filename[256] = "", err[256] = "";
    char metaUrl[256];

    if (!keyboardText("Archive.org item identifier", ITEM_DEFAULT, item, sizeof(item))) return;
    if (!validIdentifier(item)) {
        waitMessage("Invalid item", false, "Use letters, numbers, dash, underscore or dot only.");
        return;
    }

    snprintf(metaUrl, sizeof(metaUrl), "https://archive.org/metadata/%s", item);
    Memory meta = {malloc(META_LIMIT), 0, META_LIMIT};
    if (!meta.data) {
        waitMessage("Out of memory", false, "Could not allocate memory for Archive.org metadata.");
        return;
    }
    aptSetHomeAllowed(false);
    aptSetSleepAllowed(false);
    bool got = netDownload(metaUrl, memorySink, metadataProgress, &meta, err, sizeof(err));
    aptSetHomeAllowed(true);
    aptSetSleepAllowed(true);
    if (!got) {
        free(meta.data);
        waitMessage("Metadata failed", false, err[0] ? err : "Could not read Archive.org metadata.");
        return;
    }

    if (!keyboardText("Exact .cia filename from the Archive.org Files list", "", filename, sizeof(filename))) {
        free(meta.data);
        return;
    }
    if (!validCiaName(filename)) {
        free(meta.data);
        waitMessage("Invalid filename", false, "Enter one CIA filename ending in .cia, without folders.");
        return;
    }

    unsigned long long size = 0;
    if (!findCiaSize(meta.data, meta.used, filename, &size, err, sizeof(err))) {
        free(meta.data);
        waitMessage("CIA not found", false, err);
        return;
    }
    free(meta.data);

    char *encodedItem = urlEncode(item), *encodedFile = urlEncode(filename);
    if (!encodedItem || !encodedFile) {
        free(encodedItem); free(encodedFile);
        waitMessage("Out of memory", false, "Could not prepare the download URL.");
        return;
    }
    size_t urlLen = strlen(encodedItem) + strlen(encodedFile) + 64;
    char *url = malloc(urlLen);
    if (!url) {
        free(encodedItem); free(encodedFile);
        waitMessage("Out of memory", false, "Could not prepare the download URL.");
        return;
    }
    snprintf(url, urlLen, "https://archive.org/download/%s/%s", encodedItem, encodedFile);
    free(encodedItem); free(encodedFile);

    uiMessage("Ready to install", true, filename, "A Install   B Cancel");
    u32 key = 0;
    while (aptMainLoop() && !key) {
        hidScanInput();
        key = hidKeysDown() & (KEY_A | KEY_B);
    }
    if (key == KEY_A) {
        err[0] = 0;
        aptSetHomeAllowed(false);
        aptSetSleepAllowed(false);
        bool ok = installFromUrl(url, size, installProgress, err, sizeof(err));
        aptSetHomeAllowed(true);
        aptSetSleepAllowed(true);
        waitMessage(ok ? "Installed!" : "Install failed", ok,
                    ok ? "The CIA was installed. Check your HOME Menu."
                       : (err[0] ? err : "The CIA could not be installed."));
    }
    free(url);
}
