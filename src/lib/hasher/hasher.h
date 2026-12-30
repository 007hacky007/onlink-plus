
#ifndef _included_hasher_h
#define _included_hasher_h

#include <stdio.h>

extern unsigned int state [4];

void encode ( unsigned char *output, unsigned int *input, unsigned int len );		// Low byte first, len counts bytes


// All results are new texts of 32 characters

char *getMd2Hash ( char const *text );
char *getMd4Hash ( char const *text );
char *getMd5Hash ( char const *text );
char *getShaHash ( char const *text );

char *getMd2Hash ( FILE *file );
char *getMd4Hash ( FILE *file );
char *getMd5Hash ( FILE *file );
char *getShaHash ( FILE *file );

#endif
