#include "tfilesys.h"

#include "tstring.h"
#include "../talloc.h"
#include "../tencoding.h"
#include "../structure/tarray.h"
#include "../structure/tstack.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdarg.h>
#include <string.h>
#include <sys/stat.h>

// Compares a name with a pattern of '*' and '?', without regard to case.
static inline uint8 FilterMatch(const char *_filename, const char *_filter)
{
	if (!strcmp(_filter, "*")) return 1;

	while (*_filter && *_filename) {
		if (*_filter == '*') {
			char lowerFilter = tolower(*++_filter);
			while (tolower(*_filename) != lowerFilter && *_filename) _filename++;
			if (*_filename) {
				_filename++;
				_filter++;
			}
		} else {
			if (*_filter != '?' && tolower(*_filename) != tolower(*_filter)) return 0;
			_filename++;
			_filter++;
		}
	}

	return !*_filename && !*_filter;
}

char **TFileSysListDirectory(const char *_dir, const char *_filter, uint8 flags)
{
	TStack *stack, *folderStack;
	size_t size;
	char *path;
	char **results = 0;
	struct dirent *entry;
	DIR *dir;

	stack = TStackNew();
	folderStack = TStackNew();

	if (!_filter || !*_filter) _filter = "*";
	if (!_dir || !*_dir) _dir = ".";
	path = TFileSysFixPath(_dir);

	do {
		if ((dir = opendir(path))) {
			while ((entry = readdir(dir))) {
				if (FilterMatch(entry->d_name, _filter)) {
					if (entry->d_type != DT_DIR) {
						if (flags & TFILESYS_FULLPATH)
							TStackPush(stack, TStringConcat(path, entry->d_name, 0));
						else
							TStackPush(stack, TStringCopy(entry->d_name));
					} else if (flags & TFILESYS_RECURSIVE) {
						if (memcmp(entry->d_name, ".", 2) && memcmp(entry->d_name, "..", 3))
							TStackPush(folderStack, TStringConcat(path, entry->d_name, "/", 0));
					}
				}
			}
			closedir(dir);
		}

		errno = 0;
		TFree(path);
		path = TStackPop(folderStack);
	} while (path);

	size = TStackCount(stack);
	if (size) {
		results = TAlloc(sizeof(char *) * (size + 1));
		if (results) {
			results[size] = 0;
			while (size--) results[size] = TStackPop(stack);
		}
	}

	TStackFree(stack, TFree);
	TStackFree(folderStack, TFree);
	errno = 0;
	return results;
}

uint8 TFileSysIsDirectory(const char *path)
{
	struct stat s;

	if (!stat(path, &s)) return (s.st_mode & S_IFDIR) != 0;

	errno = 0;
	return 0;
}

uint8 TFileSysFileExists(const char *path)
{
	int res = access(path, F_OK);
	errno = 0;
	return res == 0;
}

static inline uint8 TFileSysIsAbsoluteWindowsNetworkPath(const char *path)
{
	return path[0] == '\\' && path[1] == '\\';
}

uint8 TFileSysIsPathValid(const char *path)
{
	struct stat s;

	errno = 0;
	return stat(path, &s) == 0;
}

uint8 TFileSysIsFullPath(const char *path)
{
	if (!path || !TFileSysIsPathValid(path)) return 0;
	return *path == '/';
}

// Gives a copy with "/" between all parts, and one at the end of a directory.
char *TFileSysFixPath(const char *path)
{
	char *newPath;
	size_t size;
	char isFolder;

	if (!path) return 0;

	size = strlen(path) + 1;
	if (TFileSysIsPathValid(path)) isFolder = TFileSysIsDirectory(path);
	else isFolder = path[size - 2] != '*' && !TFileSysGetExtension(path);

	if (isFolder) {
		char ending = path[size - 2];
		if (ending == '/' || ending == '\\') isFolder = 0;
		else isFolder = 1;
	}

	newPath = TAllocZero(size + isFolder);
	if (!newPath) return 0;
	memcpy(newPath, path, size);

	if (TFileSysIsAbsoluteWindowsNetworkPath(path)) {
		TStringReplaceInplace(newPath, "/", "\\", 0);
		if (isFolder) newPath[size - 1] = '\\';
	} else {
		TStringReplaceInplace(newPath, "\\", "/", 0);
		if (isFolder) newPath[size - 1] = '/';
	}

	return newPath;
}

// Cuts the last part off a path.
static inline void TFileSysGetParentInternal(const char *buf)
{
	char *finalSlash = strrchr(buf, '/');

	if (finalSlash) {
		if (!finalSlash[1]) {
			char *tmp = finalSlash;
			*finalSlash = 0;
			finalSlash = strrchr(buf, '/');
			if (!finalSlash) {
				*tmp = '/';
				return;
			}
		}
		finalSlash[1] = 0;
	}
}

char *TFileSysConcat(const char *_firstComponent, ...)
{
	const char *component;
	va_list components;
	size_t size;
	char *result, *ptr;
	uint8 endslash;

	if (!_firstComponent) return 0;

	size = strlen(_firstComponent) + 1;
	endslash = _firstComponent[size - 2] == '/';
	result = TStringCopy(_firstComponent);

	va_start(components, _firstComponent);
	while ((component = va_arg(components, const char *))) {
		if (*component == '/') {
			size_t llen;

			if (endslash && !*++component) continue;

			llen = strlen(component);
			ptr = TRAlloc(result, size + llen);
			if (!ptr) goto TFileSysConcatError;

			result = ptr;
			ptr += size - 1;
			size += llen;
			memcpy(ptr, component, llen + 1);
			endslash = component[llen - 1] == '/';
		} else if (!strcmp(component, "..")) {
			TFileSysGetParentInternal(result);

			size = strlen(result) + 1;
			ptr = TRAlloc(result, size);
			if (!ptr) goto TFileSysConcatError;

			result = ptr;
			endslash = result[size - 2] == '/';
		} else if (strcmp(component, ".")) {
			size_t llen = strlen(component);
			if (!endslash) llen++;

			ptr = TRAlloc(result, size + llen);
			if (!ptr) goto TFileSysConcatError;

			result = ptr;
			ptr += size - 1;
			size += llen;
			if (!endslash) *ptr++ = '/';
			else llen++;
			memcpy(ptr, component, llen);
			endslash = component[llen - 2] == '/';
		}
	}
	va_end(components);

	return result;

TFileSysConcatError:
	TFree(result);
	return 0;
}

char *TFileSysGetDirectory(const char *_fullFilePath)
{
	char *finalSlash = strrchr(_fullFilePath, '/');

	if (finalSlash) return TStringNCopy(_fullFilePath, finalSlash - _fullFilePath + 1);
	return 0;
}

const char *TFileSysGetExtension(const char *_fullFilePath)
{
	const char *result = strrchr(_fullFilePath, '.');

	return result && !strchr(result, '/') ? result + 1 : 0;
}

char *TFileSysRemoveExtension(const char *_fullFileName)
{
	char *dot = strrchr(_fullFileName, '.');

	if (dot) return TStringSCopy(_fullFileName, dot - _fullFileName + 1);
	return 0;
}

size_t TFileSysGetFileSize(const char *path)
{
	int rc;
	struct stat stats;

	rc = stat(path, &stats);
	if (!rc) return stats.st_size;

	errno = 0;
	return 0;
}

size_t TFileSysGetFileSizeFP(FILE *f)
{
	struct stat stats;
	int fd, rc;

	fd = fileno(f);
	rc = fstat(fd, &stats);
	if (!rc) return stats.st_size;

	errno = 0;
	return 0;
}

// Finds out by writing the next character again.
int TFileSysIsReadOnly(FILE *f)
{
	char buf = fgetc(f);

	if (buf != EOF) fseek(f, -1, SEEK_CUR);
	else buf = 0;

	if (fputc(buf, f) == EOF) return 1;

	fseek(f, -1, SEEK_CUR);
	errno = 0;
	return 0;
}

FILE *TFileSysOpen(const char *path, const char *mode)
{
	FILE *f;

	if (!path) return 0;
	if (!mode) mode = "r";

	f = fopen(path, mode);
	errno = 0;
	return f;
}

uint8 TFileSysCreateDirectory(const char *path)
{
	if (access(path, R_OK | W_OK)) {
		if (mkdir(path, 0755)) {
			int result = errno;
			errno = 0;
			return result != EEXIST;
		}
	}
	return 0;
}

int TFileSysDelete(const char *path)
{
	if (TFileSysIsDirectory(path)) {
		TArray *paths = TArrayNew(1);
		int next = 0;
		char *_dir;

		TArrayAppend(paths, TStringCopy(path));

		while ((_dir = TArrayGet(paths, next++))) {
			struct dirent *entry;
			DIR *dir = opendir(_dir);

			if (dir) {
				while ((entry = readdir(dir))) {
					if (entry->d_type != DT_DIR) {
						char *fullPath = TStringConcatSeparator("/", _dir, entry->d_name, 0);
						unlink(fullPath);
						TFree(fullPath);
					} else if (memcmp(entry->d_name, ".", 2) && memcmp(entry->d_name, "..", 3))
						TArrayAppend(paths, TStringConcatSeparator("/", _dir, entry->d_name, 0));
				}
				closedir(dir);
			}
			errno = 0;
		}

		while ((_dir = TArrayRemove(paths, paths->len - 1))) {
			rmdir(_dir);
			TFree(_dir);
		}

		TArrayFree(paths, 0);
		return 1;
	}

	return unlink(path);
}

int TFileSysMoveFile(const char *path, const char *newPath)
{
	return rename(path, newPath);
}
