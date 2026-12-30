/*

  File helpers of a C library that is linked into the game. Only declared here.

  */

#ifndef _included_filesys_h
#define _included_filesys_h

#include <stdio.h>

extern "C"
{

	unsigned char TFileSysFileExists ( char const *path );
	unsigned char TFileSysIsDirectory ( char const *path );
	unsigned char TFileSysCreateDirectory ( char const *path );
	FILE *TFileSysOpen ( char const *path, char const *mode );
	int TFileSysMoveFile ( char const *path, char const *newpath );
	int TFileSysDelete ( char const *path );

}


#endif
