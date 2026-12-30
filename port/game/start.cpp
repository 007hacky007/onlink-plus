/*
 * What a port does before the game opens a window: it looks for Uplink. Without it the
 * program ends here, also when somebody starts the game without the launcher.
 *
 * It also takes the place of the class that unpacks data.dat. The files come
 * out of the installed Uplink and out of reconnected.dat instead.
 */

#include "files.h"
#include "owned.h"
#include "places.h"

#include "unrar.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifdef _WIN32
#include <windows.h>
#endif

namespace
{

	std::string archives;  // of the Uplink that was found

	void end ( int code, std::string const &message )
	{
		fprintf ( stderr, "\n%s\n", message.c_str () );
#ifdef _WIN32
		if ( !getenv ( "MOD_LAUNCHER" ) ) MessageBoxA ( NULL, message.c_str (), places::NAME, MB_ICONERROR );
#endif
		exit ( code );
	}

}

// The path of a file in the folder of the program, which the game takes for its own, for free ()
char *PortStart ( char **savepath )
{

	std::string folder = places::data_folder ();

	owned::Found uplink = owned::search ( places::first_line ( folder + places::UPLINK ) );
	if ( !uplink.problem.empty () ) end ( 3, uplink.problem );
	archives = uplink.archives;

	if ( !places::exists ( places::package () ) ) end ( 4, "This file of the mod is missing:\n" + places::package () );

	if ( !*savepath ) {
		*savepath = new char [folder.size () + 1];
		strcpy ( *savepath, folder.c_str () );
	}

	return strdup ( ( places::program_folder () + "reconnected" ).c_str () );

}

char const *PortPackage ()
{

	static std::string path;
	path = places::package ();
	return path.c_str ();

}

MemMappedFile::MemMappedFile ( char const *filename, unsigned int size ) : m_size ( size )
{

	m_filename = strdup ( filename );
	m_data = new unsigned char [size] ();

}

MemMappedFile::~MemMappedFile ()
{

	delete [] m_data;
	free ( m_filename );

}

UncompressedArchive::UncompressedArchive ( char const *filename, char const * ) : m_numFiles ( 0 )
{

	std::string problem;
	std::vector<files::File> found = files::all ( archives, filename, problem );
	if ( !problem.empty () ) end ( 4, problem );

	for ( files::File const &file : found ) {
		MemMappedFile *copy = AllocNewFile ( file.name.c_str (), (unsigned int) file.data.size () );
		if ( copy && !file.data.empty () ) memcpy ( copy->m_data, file.data.data (), file.data.size () );
	}

	// UnRAR leaves an entry for the end of the archive, and the game's loop skips the last one
	AllocNewFile ( "", 0 );

}

MemMappedFile *UncompressedArchive::AllocNewFile ( char const *filename, unsigned int size )
{

	if ( m_numFiles == MAX_FILES ) return NULL;
	return m_files [m_numFiles++] = new MemMappedFile ( filename, size );

}
