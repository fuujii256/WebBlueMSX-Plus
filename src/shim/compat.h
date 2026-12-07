/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus */
/* Force-included compatibility shim for building the blueMSX+ core with
 * Emscripten/clang. Maps MSVC-isms the core relies on to POSIX equivalents
 * so the submodule stays pristine (see patches/ for the few real fixes).
 */
#ifndef WEB_COMPAT_H
#define WEB_COMPAT_H

#define _GNU_SOURCE 1

#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <stdio.h>
#include <ctype.h>
#include <math.h>
#include <limits.h>

#ifndef _stricmp
#define _stricmp strcasecmp
#endif
#ifndef _strnicmp
#define _strnicmp strncasecmp
#endif
#ifndef _strdup
#define _strdup strdup
#endif
#ifndef stricmp
#define stricmp strcasecmp
#endif
#ifndef strnicmp
#define strnicmp strncasecmp
#endif
#ifndef _snprintf
#define _snprintf snprintf
#endif
#ifndef _vsnprintf
#define _vsnprintf vsnprintf
#endif
#ifndef _access
#define _access access
#endif

/* MSVC secure CRT spellings used in a few places. */
#ifndef strcpy_s
#define strcpy_s(dst, size, src) (strncpy((dst), (src), (size) - 1), (dst)[(size) - 1] = 0, 0)
#endif
#ifndef strcat_s
#define strcat_s(dst, size, src) (strncat((dst), (src), (size) - strlen(dst) - 1), 0)
#endif
#ifndef sprintf_s
#define sprintf_s snprintf
#endif

#endif /* WEB_COMPAT_H */
