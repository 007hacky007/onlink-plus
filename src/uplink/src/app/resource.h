/*

  Resource

	Files from the game's archives, by name in lower case.
	A file on disk that is not in an archive works too.

  */

#ifndef _included_resource_h
#define _included_resource_h

// ============================================================================

#include <SDL/SDL_mixer.h>

#include "tosser.h"

class BinaryReader;
class Image;
class MemMappedFile;
class TextReader;


class Resource
{

protected:

	BTree <MemMappedFile *> mappedfiles;

public:

	Resource ();
	~Resource ();

	void ParseArchive ( char const *filename, char const *password );		// Later archives replace files of earlier ones

	// These return NULL if there is no such file

	BinaryReader *GetBinaryReader ( char const *filename );
	TextReader *GetTextReader ( char const *filename );
	MemMappedFile *GetUncompressedFile ( char const *filename );		// Belongs to this object

	Image *GetImage ( char const *filename );
	Mix_Chunk *GetSound ( char const *filename );
	Mix_Music *GetMusic ( char const *filename );

	LList <char *> *ListMappedFiles ( char const *directory, char const *filter );	// NULL means all, delete the list and the names

};

#endif
