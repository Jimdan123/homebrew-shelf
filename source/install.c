#include "install.h"
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHUNK (128 * 1024)
#define SPACE_MARGIN (16ULL * 1024 * 1024)

typedef struct {
    u8 *buf;
    size_t used;
    u64 written;
    Handle cia;
    bool open;
    char *err;
    size_t errSize;
    NetProgress progress;
} Install;

static u32 le32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
static u32 be32(const u8 *p) { return (u32)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

/* Reads the title ID from the CIA's ticket and refuses anything that is not an
 * ordinary application, so a bad file can never touch system titles. */
static bool checkHeader(Install *in) {
    const char *why = NULL;
    if (in->used < 0x20 || le32(in->buf) != 0x2020) {
        why = "This file is not a CIA";
    } else {
        u64 ticket = 0x2040 + (((u64)le32(in->buf + 8) + 63) & ~63ULL);
        if (ticket + 0x1E4 > in->used || be32(in->buf + ticket) != 0x00010004) {
            why = "The CIA header looks damaged";
        } else {
            u32 high = be32(in->buf + ticket + 0x1DC);
            if (high != 0x00040000 && high != 0x00040002)
                why = "Not a normal app, so it was not installed";
        }
    }
    if (why) snprintf(in->err, in->errSize, "%s", why);
    return !why;
}

static bool flushChunk(Install *in) {
    if (!in->used) return true;
    if (!in->open) {
        if (!checkHeader(in)) return false;
        Result r = AM_StartCiaInstall(MEDIATYPE_SD, &in->cia);
        if (R_FAILED(r)) {
            snprintf(in->err, in->errSize, "Could not start the install (%08lX)", (unsigned long)r);
            return false;
        }
        in->open = true;
    }
    u32 done = 0;
    Result r = FSFILE_Write(in->cia, &done, in->written, in->buf, in->used, FS_WRITE_FLUSH);
    if (R_FAILED(r) || done != in->used) {
        if (R_FAILED(r) && R_DESCRIPTION(r) == RD_ALREADY_EXISTS)
            snprintf(in->err, in->errSize, "This version is already installed");
        else
            snprintf(in->err, in->errSize, "Install write failed (%08lX)", (unsigned long)r);
        return false;
    }
    in->written += done;
    in->used = 0;
    return true;
}

static bool onData(void *user, const void *data, size_t len) {
    Install *in = user;
    const u8 *p = data;
    while (len) {
        size_t n = CHUNK - in->used;
        if (n > len) n = len;
        memcpy(in->buf + in->used, p, n);
        in->used += n;
        p += n;
        len -= n;
        if (in->used == CHUNK && !flushChunk(in)) return false;
    }
    return true;
}

static bool onProgress(void *user, unsigned long long now, unsigned long long total) {
    return ((Install *)user)->progress(NULL, now, total);
}

bool installFromUrl(const char *url, unsigned long long expectedSize, NetProgress progress,
                    char *err, size_t errSize) {
    FS_ArchiveResource sd;
    if (R_SUCCEEDED(FSUSER_GetArchiveResource(&sd, SYSTEM_MEDIATYPE_SD))) {
        u64 freeBytes = (u64)sd.freeClusters * sd.clusterSize;
        if (freeBytes < expectedSize + SPACE_MARGIN) {
            snprintf(err, errSize, "Not enough free space on the SD card");
            return false;
        }
    }

    Install in = {.err = err, .errSize = errSize, .progress = progress};
    in.buf = malloc(CHUNK);
    if (!in.buf) {
        snprintf(err, errSize, "Out of memory");
        return false;
    }

    char netErr[256] = "";
    err[0] = 0;
    bool ok = netDownload(url, onData, onProgress, &in, netErr, sizeof(netErr));
    if (ok) {
        ok = flushChunk(&in);
        if (ok && !in.open) {
            snprintf(err, errSize, "The download was empty");
            ok = false;
        }
    } else if (!err[0]) { /* keep an install error if there is one: it is the cause */
        snprintf(err, errSize, "%s", netErr);
    }

    if (in.open) {
        if (ok) {
            Result r = AM_FinishCiaInstall(in.cia);
            if (R_FAILED(r)) {
                snprintf(err, errSize, "Could not finish the install (%08lX)", (unsigned long)r);
                ok = false;
            }
        } else {
            AM_CancelCIAInstall(in.cia);
        }
    }
    free(in.buf);
    return ok;
}

void markInstalled(Catalog *c) {
    u32 count = 0, read = 0;
    if (R_FAILED(AM_GetTitleCount(MEDIATYPE_SD, &count)) || !count) return;
    u64 *ids = malloc(count * sizeof(u64));
    if (!ids) return;
    if (R_SUCCEEDED(AM_GetTitleList(&read, MEDIATYPE_SD, count, ids))) {
        for (size_t i = 0; i < c->count; i++) {
            Entry *e = &c->items[i];
            u64 want = 0x0004000000000000ULL | (u64)e->uniqueId << 8;
            e->installed = false;
            for (u32 t = 0; e->uniqueId && t < read && !e->installed; t++) e->installed = ids[t] == want;
        }
    }
    free(ids);
}
