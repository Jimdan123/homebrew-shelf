#pragma once
#include <stdbool.h>
#include <stddef.h>

/* Gets each piece of the download. Return false to stop. */
typedef bool (*NetSink)(void *user, const void *data, size_t len);
/* Called often during a transfer. total is 0 if unknown. Return false to cancel. */
typedef bool (*NetProgress)(void *user, unsigned long long now, unsigned long long total);

bool netInit(void);
void netExit(void);

/* HTTPS download with certificate checks. Follows redirects. */
bool netDownload(const char *url, NetSink sink, NetProgress progress, void *user,
                 char *err, size_t errSize);
