/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus */
/* File access on the Emscripten virtual FS (MEMFS). Machine
 * definitions and databases are preloaded at /Machines, /Databases;
 * user media dropped on the page lands in /media. File dialogs do
 * not exist on web: they return NULL (cancel). */
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <limits.h>

#include "ArchFile.h"
#include "Properties.h"

int archCreateDirectory(const char* pathname)
{
    return mkdir(pathname, 0777) == 0;
}

const char* archGetCurrentDirectory(void)
{
    static char cwd[PATH_MAX];
    if (!getcwd(cwd, sizeof(cwd))) strcpy(cwd, "/");
    return cwd;
}

void archSetCurrentDirectory(const char* pathname)
{
    chdir(pathname);
}

int archFileExists(const char* fileName)
{
    struct stat st;
    return fileName && stat(fileName, &st) == 0;
}

int archFileDelete(const char* fileName)
{
    return unlink(fileName) == 0;
}

/* --- Dialogs: no-ops returning "cancelled". Media comes from drag &
 * drop / URL parameters through webInsertMedia instead. --- */
char* archFilenameGetOpenRom(Properties* p, int s, RomType* t)
{ (void)p; (void)s; (void)t; return NULL; }
char* archFilenameGetOpenDisk(Properties* p, int d, int a)
{ (void)p; (void)d; (void)a; return NULL; }
char* archFilenameGetOpenCas(Properties* p) { (void)p; return NULL; }
char* archFilenameGetNewCas(Properties* p) { (void)p; return NULL; }
char* archFilenameGetOpenHarddisk(Properties* p, int d, int a)
{ (void)p; (void)d; (void)a; return NULL; }
char* archFilenameGetSaveCas(Properties* p, int* t)
{ (void)p; (void)t; return NULL; }
char* archFileSave(char* a, char* b, char* c, char* d, int* e, char* f)
{ (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; return NULL; }
char* archFilenameGetOpenState(Properties* p) { (void)p; return NULL; }
char* archFilenameGetOpenCapture(Properties* p) { (void)p; return NULL; }
char* archFilenameGetSaveState(Properties* p) { (void)p; return NULL; }
char* archFilenameGetSaveCapture(Properties* p, const char* a, const char* b,
                                 const char* c, const char* d, const char* e)
{ (void)p; (void)a; (void)b; (void)c; (void)d; (void)e; return NULL; }
char* archDirnameGetOpenDirDisk(Properties* p, int d, int* f)
{ (void)p; (void)d; (void)f; return NULL; }
char* archFilenameGetOpenRomZip(Properties* p, int s, const char* a,
                                const char* b, int c, int* d, int* e)
{ (void)p; (void)s; (void)a; (void)b; (void)c; (void)d; (void)e; return NULL; }
char* archFilenameGetOpenDiskZip(Properties* p, int s, const char* a,
                                 const char* b, int c, int* d)
{ (void)p; (void)s; (void)a; (void)b; (void)c; (void)d; return NULL; }
char* archFilenameGetOpenCasZip(Properties* p, const char* a,
                                const char* b, int c, int* d)
{ (void)p; (void)a; (void)b; (void)c; (void)d; return NULL; }
char* archFilenameGetOpenAnyZip(Properties* p, const char* a,
                                const char* b, int c, int* d, int* e)
{ (void)p; (void)a; (void)b; (void)c; (void)d; (void)e; return NULL; }
