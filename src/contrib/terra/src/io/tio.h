#ifndef __TIO__
#define __TIO__

#include "../tdefine.h"
#include "tstream.h"

#ifdef __cplusplus
extern "C" {
#endif

// argv is the first argument of the program. Its directory is searched first.
void TIOInitialize(const char *argv);
void TIODestroy(void);

TPtr TIOTestPath(const char *searchPath, const char *filePath);

// Looks for the file itself, then in all directories. To write, it gives a path below the save path.
char *TIOGetFilePath(const char *path, const char *mode);

// Also takes an http address, which it loads.
TStream *TIOGetFile(const char *path, const char *mode);

void TIOSetSavePath(const char *path);

#ifdef __cplusplus
}
#endif

#endif
