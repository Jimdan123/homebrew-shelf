#pragma once
#include "catalog.h"
#include "net.h"

/* Loads all root-level CIA files from the preset Archive.org item. */
bool archiveLoad(Catalog *out, NetProgress progress, void *progressUser,
                 char *err, size_t errSize);
