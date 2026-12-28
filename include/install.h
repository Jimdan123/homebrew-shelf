#pragma once
#include "catalog.h"
#include "net.h"

/* Streams a CIA from the URL straight into the system installer (SD card).
 * expectedSize is the catalog's size in bytes, used for the free-space check. */
bool installFromUrl(const char *url, unsigned long long expectedSize, NetProgress progress,
                    char *err, size_t errSize);

/* Marks the catalog entries that are already on the SD card. */
void markInstalled(Catalog *c);
