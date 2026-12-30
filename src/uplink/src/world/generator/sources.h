/*

  Sources

	The software companies keep the next version of some programs on their internal
	servers: as source code, or as a patch.  The compilers make a program of it

  */

#ifndef _included_sources_h
#define _included_sources_h

#include "world/date.h"

// Types of files, the colours of the memory screen have always been there

#define DATATYPE_SOURCE			4
#define DATATYPE_OBJECT			5
#define DATATYPE_PATCH			6


struct ProgramSource
{
	char const *title;							// Of the program
	int version;								// Better than any in the shop
	int softwareTYPE;
	int size;									// Of the program
	bool patch;									// A patch for the version before, otherwise source code
};


class Sources
{

protected:

	Date next;									// Of the next look
	bool looked;

public:

	Sources ();

	void Update ();								// Puts the files into their places, and again if one was destroyed

	// Access control servers know the best version of the shops. One that was patched may run as well
	static float KnownVersion ( char const *title, float version );

	static int NumPrograms ();
	static ProgramSource const *GetProgram ( int index );
	static ProgramSource const *FindFile ( char const *filename, char const *extension );	// NULL if it is no such file

};


#endif
