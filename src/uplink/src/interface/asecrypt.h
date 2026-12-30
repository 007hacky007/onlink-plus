/*

  Garbled text

	A server protected by encryption shows its text garbled,
	until the player bypasses the encryption.

  */


#ifndef _included_asecrypt_h
#define _included_asecrypt_h


char const *AseCrypt ( char const *text, unsigned char key );				// Can return the text itself

void AseEclRegisterButton  ( int x, int y, int width, int height, char const *caption, char const *tooltip, char const *name );
void Ase2EclRegisterButton ( int x, int y, int width, int height, char const *caption, char const *tooltip, char const *name );	// Only the tooltip

void AseGciDrawText ( int x, int y, char const *text );
void AseGciDrawText ( int x, int y, char const *text, int STYLE );


#endif
