// The functions of dirent.h for Windows, with the kind of each entry (d_type), which
// MinGW leaves out. Also mkdir with two arguments and what else terra expects.
#ifndef MOD_DIRENT_H
#define MOD_DIRENT_H

#include <direct.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define DT_UNKNOWN 0
#define DT_DIR 4
#define DT_REG 8

struct dirent {
	unsigned char d_type;
	char d_name [260 * 3];
};

typedef struct {
	intptr_t handle;
	int waiting;	// the entry in found was not given out yet
	struct _finddata_t found;
	struct dirent entry;
} DIR;

static inline DIR *opendir ( const char *path )
{
	size_t length = strlen ( path );
	char *pattern = (char *) malloc ( length + 3 );
	DIR *dir = (DIR *) calloc ( 1, sizeof ( DIR ) );

	if ( pattern && dir ) {
		int ended = length && ( path [length - 1] == '/' || path [length - 1] == '\\' );
		sprintf ( pattern, ended ? "%s*" : "%s/*", path );
		dir->handle = _findfirst ( pattern, &dir->found );
		dir->waiting = dir->handle != -1;
	}
	free ( pattern );
	if ( dir && !dir->waiting ) {
		free ( dir );
		return NULL;
	}
	return dir;
}

static inline struct dirent *readdir ( DIR *dir )
{
	if ( !dir->waiting && _findnext ( dir->handle, &dir->found ) ) return NULL;
	dir->waiting = 0;
	dir->entry.d_type = dir->found.attrib & _A_SUBDIR ? DT_DIR : DT_REG;
	snprintf ( dir->entry.d_name, sizeof ( dir->entry.d_name ), "%s", dir->found.name );
	return &dir->entry;
}

static inline int closedir ( DIR *dir )
{
	int result = _findclose ( dir->handle );
	free ( dir );
	return result;
}

#define mkdir( path, mode ) _mkdir ( path )

#endif
