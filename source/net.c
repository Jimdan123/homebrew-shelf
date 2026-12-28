#include "net.h"
#include <3ds.h>
#include <curl/curl.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>

#define SOC_BUFFER_SIZE 0x100000
#define SOC_ALIGN 0x1000
#ifndef CA_FILE
#define CA_FILE "romfs:/cacert.pem"
#endif

static u32 *socBuffer;
static bool socReady, curlReady;

typedef struct {
    NetSink sink;
    NetProgress progress;
    void *user;
} Transfer;

bool netInit(void) {
    socBuffer = memalign(SOC_ALIGN, SOC_BUFFER_SIZE);
    if (!socBuffer) return false;
    if (R_FAILED(socInit(socBuffer, SOC_BUFFER_SIZE))) return false;
    socReady = true;
    curlReady = curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK;
    return curlReady;
}

void netExit(void) {
    if (curlReady) curl_global_cleanup();
    if (socReady) socExit();
    free(socBuffer);
}

static size_t onData(char *data, size_t size, size_t n, void *p) {
    Transfer *t = p;
    return t->sink(t->user, data, size * n) ? size * n : 0;
}

static int onProgress(void *p, curl_off_t total, curl_off_t now, curl_off_t ut, curl_off_t un) {
    (void)ut;
    (void)un;
    Transfer *t = p;
    return t->progress(t->user, (unsigned long long)now, (unsigned long long)total) ? 0 : 1;
}

bool netDownload(const char *url, NetSink sink, NetProgress progress, void *user,
                 char *err, size_t errSize) {
    CURL *c = curl_easy_init();
    if (!c) {
        snprintf(err, errSize, "Could not start curl");
        return false;
    }
    Transfer t = {sink, progress, user};
    char detail[CURL_ERROR_SIZE] = "";

    curl_easy_setopt(c, CURLOPT_URL, url);
    curl_easy_setopt(c, CURLOPT_USERAGENT, "homebrew-shelf/1.2");
    curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, "https");
    curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS_STR, "https");
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L); /* GitHub releases redirect */
    curl_easy_setopt(c, CURLOPT_MAXREDIRS, 5L);
    curl_easy_setopt(c, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(c, CURLOPT_CAINFO, CA_FILE);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 30L);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 1L); /* give up after 30 s of nothing */
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 30L);
    curl_easy_setopt(c, CURLOPT_BUFFERSIZE, 65536L);
    curl_easy_setopt(c, CURLOPT_ERRORBUFFER, detail);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, onData);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &t);
    curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, onProgress);
    curl_easy_setopt(c, CURLOPT_XFERINFODATA, &t);

    CURLcode r = curl_easy_perform(c);
    if (r == CURLE_ABORTED_BY_CALLBACK)
        snprintf(err, errSize, "Cancelled");
    else if (r == CURLE_PEER_FAILED_VERIFICATION)
        snprintf(err, errSize, "Could not verify the server. Check that the 3DS date and time are right.");
    else if (r != CURLE_OK)
        snprintf(err, errSize, "%s", detail[0] ? detail : curl_easy_strerror(r));
    curl_easy_cleanup(c);
    return r == CURLE_OK;
}
