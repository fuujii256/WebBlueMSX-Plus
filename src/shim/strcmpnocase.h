/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus */
/* Case shim: PacketFileSystem.c includes "strcmpnocase.h" but the
 * file on disk is StrcmpNoCase.h (MSVC/NTFS is case-insensitive). */
#include "StrcmpNoCase.h"
