/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus */
/* archGlob on POSIX directory reading. Pattern form used by the core
 * is "<dir>/<wildcard>" (e.g. machine enumeration). Matching is
 * case-insensitive fnmatch on the basename; results are full paths. */
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
#include <fnmatch.h>
#include <stdio.h>

#include "ArchGlob.h"

ArchGlob* archGlob(const char* pattern, int flags)
{
    char dir[1024];
    const char* slash;
    const char* wild;
    DIR* d;
    struct dirent* ent;
    ArchGlob* glob;
    int cap = 16;
    (void)flags;

    slash = strrchr(pattern, '/');
    if (slash) {
        size_t len = (size_t)(slash - pattern);
        if (len >= sizeof(dir)) len = sizeof(dir) - 1;
        memcpy(dir, pattern, len);
        dir[len] = 0;
        if (dir[0] == 0) strcpy(dir, "/");
        wild = slash + 1;
    } else {
        strcpy(dir, ".");
        wild = pattern;
    }

    glob = (ArchGlob*)calloc(1, sizeof(ArchGlob));
    glob->pathVector = (char**)calloc(cap, sizeof(char*));
    glob->count = 0;

    d = opendir(dir);
    if (!d) return glob;
    while ((ent = readdir(d)) != NULL) {
        char full[1280];
        if (ent->d_name[0] == '.' &&
            (ent->d_name[1] == 0 || (ent->d_name[1] == '.' && ent->d_name[2] == 0)))
            continue;
        if (fnmatch(wild, ent->d_name, FNM_CASEFOLD) != 0)
            continue;
        if (glob->count >= cap) {
            cap *= 2;
            glob->pathVector = (char**)realloc(glob->pathVector, cap * sizeof(char*));
        }
        snprintf(full, sizeof(full), "%s/%s", dir, ent->d_name);
        glob->pathVector[glob->count++] = strdup(full);
    }
    closedir(d);
    return glob;
}

void archGlobFree(ArchGlob* globHandle)
{
    int i;
    if (!globHandle) return;
    for (i = 0; i < globHandle->count; i++)
        free(globHandle->pathVector[i]);
    free(globHandle->pathVector);
    free(globHandle);
}
