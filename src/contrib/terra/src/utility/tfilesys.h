#ifndef __TFILESYS__
#define __TFILESYS__

#include "../tdefine.h"

enum TFILESYS_LIST_FLAGS {
	TFILESYS_FULLPATH = 1,	// names start with the directory
	TFILESYS_RECURSIVE = 2
};

#ifdef __cplusplus
extern "C" {
#endif

// Ends with a null pointer. Only files are listed, never directories.
char **TFileSysListDirectory(const char *_dir, const char *_filter, uint8 flags);

uint8 TFileSysIsDirectory(const char *path);
uint8 TFileSysFileExists(const char *path);
uint8 TFileSysIsPathValid(const char *path);
uint8 TFileSysIsFullPath(const char *path);

char *TFileSysFixPath(const char *path);

// Ends with a null pointer. "." and ".." are followed.
char *TFileSysConcat(const char *_firstComponent, ...);

char *TFileSysGetDirectory(const char *_fullFilePath);
const char *TFileSysGetExtension(const char *_fullFilePath);
char *TFileSysRemoveExtension(const char *_fullFileName);

size_t TFileSysGetFileSize(const char *path);
size_t TFileSysGetFileSizeFP(FILE *f);
int TFileSysIsReadOnly(FILE *f);

FILE *TFileSysOpen(const char *path, const char *mode);

uint8 TFileSysCreateDirectory(const char *path);

// For a file, 0 means it worked. For a directory the result is always 1.
int TFileSysDelete(const char *path);

int TFileSysMoveFile(const char *path, const char *newPath);

#ifdef __cplusplus
}
#endif

#endif
