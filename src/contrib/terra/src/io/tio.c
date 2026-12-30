#include "tio.h"

#include "../talloc.h"
#include "../tnetwork.h"
#include "../structure/tlist.h"
#include "../utility/tfilesys.h"
#include "../utility/tstring.h"
#include "../utility/turi.h"

#include <string.h>

static TSList *searchPaths = 0;
static size_t archivePaths = 0;
static char *savePath = 0;
static char *appPath = 0;

static inline int TIOInitSearchPath(void)
{
	searchPaths = TSListNew();
	if (!searchPaths) return 1;

	if (appPath) {
		if (TSListInsert(searchPaths, appPath, 0)) return 1;
		archivePaths++;
	}
	if (savePath) {
		if (TSListInsert(searchPaths, savePath, 1)) return 1;
		archivePaths++;
	}
	return 0;
}

void TIOInitialize(const char *argv)
{
	searchPaths = 0;
	savePath = 0;

	if (argv) {
		appPath = TFileSysGetDirectory(argv);
		TIOInitSearchPath();
	}
}

void TIODestroy(void)
{
	TSListFree(searchPaths, TFree);
	searchPaths = 0;
	savePath = appPath = 0;
}

TPtr TIOTestPath(const char *searchPath, const char *filePath)
{
	char *fullFilename = TFileSysConcat(searchPath, filePath, 0);

	if (TFileSysFileExists(fullFilename)) return fullFilename;

	TFree(fullFilename);
	return 0;
}

char *TIOGetFilePath(const char *path, const char *mode)
{
	char *fullPath = 0;

	if (!path) return 0;

	if (TFileSysFileExists(path)) return TStringCopy(path);
	if (TFileSysIsFullPath(path)) return TStringCopy(path);

	if (mode && strchr(mode, 'w')) {
		if (savePath) fullPath = TStringConcat(savePath, path, 0);
		else fullPath = TStringCopy(path);
	} else
		fullPath = TSListForeachData(searchPaths, (TDataIterFunc) TIOTestPath, (TPtr) path);

	return fullPath;
}

static inline FILE *TIOGetFileInternal(const char *path, const char *mode)
{
	char *fullPath = TIOGetFilePath(path, mode);

	if (fullPath) {
		FILE *f = TFileSysOpen(fullPath, mode);
		TFree(fullPath);
		return f;
	}

	return 0;
}

static inline TStream *TIOGetNetworkResourceInternal(const char *uri, const char *mode)
{
	if (*mode == 'r') {
		TBuffer buffer = TNetworkGetResource(uri);
		return TStreamFromMem(&buffer.data, buffer.size, 1);
	}

	return 0;
}

TStream *TIOGetFile(const char *path, const char *mode)
{
	TStream *stream = 0;

	if (TURIIsURL(path)) stream = TIOGetNetworkResourceInternal(path, mode);
	else {
		FILE *f = TIOGetFileInternal(path, mode);
		if (f) stream = TStreamFromFilePointer(f, 1);
	}

	return stream;
}

void TIOSetSavePath(const char *path)
{
	if (savePath) {
		TFree(TSListPopIndex(searchPaths, 1));
		TFree(savePath);
	}

	savePath = TFileSysFixPath(path);
	if (savePath) {
		TSListInsert(searchPaths, savePath, 1);
		archivePaths++;
	}
}
