#include <stdio.h>
#include <string.h>

#include <iostream>

#include <SDL/SDL.h>
#include <SDL/SDL_image.h>
#include <SDL/SDL_mixer.h>

#include <crisscross/crisscross.h>
#include <crisscross/core_io_reader.h>
#include <crisscross/filereader.h>

#include "utility/tstring.h"

#include "unrar.h"

#include "image.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/binary_stream_readers.h"
#include "app/file_utils.h"
#include "app/resource.h"
#include "app/text_stream_readers.h"

#include "mmgr.h"


Resource::Resource ()
{
}

Resource::~Resource ()
{

	DArray <MemMappedFile *> *files = mappedfiles.ConvertToDArray ();

	for ( size_t i = 0; i < files->size (); ++i )
		if ( files->valid (i) && files->get (i) )
			delete files->get (i);

	delete files;

	mappedfiles.empty ();

}

void Resource::ParseArchive ( char const *filename, char const *password )
{

	if ( !FileExists ( filename ) ) return;

	try {

		UncompressedArchive *archive = new UncompressedArchive ( filename, password );

		for ( size_t i = 0; i < archive->m_numFiles - 1; ++i ) {

			MemMappedFile *file = archive->m_files [i];

			if ( file->m_size > 0 ) {

				char *name = TStringLwr ( file->m_filename );

				MemMappedFile *old = mappedfiles.find ( name );
				if ( old ) {
					mappedfiles.erase ( name );
					delete old;
				}

				mappedfiles.insert ( name, file );

			}

		}

		delete archive;

	}
	catch ( ... ) {}

}

MemMappedFile *Resource::GetUncompressedFile ( char const *filename )
{

	MemMappedFile *file = NULL;

	file = mappedfiles.find ( filename, NULL );

	if ( !file ) {

		char fullfilename [2048];
		sprintf ( fullfilename, "%s%s", app->GetApplicationSupportPath (), filename );

		if ( FileExists ( fullfilename ) ) {

			CrissCross::IO::FileReader *reader = new CrissCross::IO::FileReader ();
			reader->Open ( fullfilename );
			int64_t length = reader->Length ();
			file = new MemMappedFile ( fullfilename, length );
			reader->ReadBlock ( file->m_data, length );
			reader->Close ();
			delete reader;
			mappedfiles.insert ( filename, file );

		}

	}

	return file;

}

BinaryReader *Resource::GetBinaryReader ( char const *filename )
{

	char fullfilename [256];
	sprintf ( fullfilename, "%s%s", app->GetApplicationSupportPath (), filename );

	BinaryReader *reader = NULL;

	if ( FileExists ( fullfilename ) )
		reader = new BinaryFileReader ( fullfilename );

	if ( !reader && FileExists ( filename ) )
		reader = new BinaryFileReader ( filename );

	if ( !reader ) {
		MemMappedFile *file = GetUncompressedFile ( filename );
		if ( file )
			reader = new BinaryDataReader ( file->m_data, file->m_size, filename );
	}

	return reader;
}

Image *Resource::GetImage ( char const *filename )
{

	MemMappedFile *file = GetUncompressedFile ( filename );
	if ( !file ) return NULL;

	SDL_RWops *rw = SDL_RWFromMem ( file->m_data, file->m_size );
	SDL_Surface *surf = IMG_Load_RW ( rw, 0 );
	UplinkAssert ( surf );

	Image *image = new Image ( surf );
	SDL_FreeSurface ( surf );

	return image;

}

Mix_Chunk *Resource::GetSound ( char const *filename )
{

	MemMappedFile *file = GetUncompressedFile ( filename );
	if ( !file ) return NULL;

	return Mix_LoadWAV_RW ( SDL_RWFromMem ( file->m_data, file->m_size ), 0 );

}

Mix_Music *Resource::GetMusic ( char const *filename )
{

	MemMappedFile *file = GetUncompressedFile ( filename );
	if ( !file ) return NULL;

	return Mix_LoadMUS_RW ( SDL_RWFromMem ( file->m_data, file->m_size ) );

}

TextReader *Resource::GetTextReader ( char const *filename )
{

	TextReader *reader = NULL;
	char fullfilename [256];
	fullfilename [0] = '\0';
	sprintf ( fullfilename, "%s", filename );

	if ( FileExists ( fullfilename ) )
		reader = new TextFileReader ( fullfilename );

	if ( !reader ) {

		sprintf ( fullfilename, "%s", filename );
		MemMappedFile *file = GetUncompressedFile ( fullfilename );
		if ( file )
			reader = new TextDataReader ( (char *) file->m_data, file->m_size, fullfilename );

	}

	return reader;

}

LList <char *> *Resource::ListMappedFiles ( char const *directory, char const *filter )
{

	DArray <char const *> *names = mappedfiles.ConvertIndexToDArray ();
	LList <char *> *result = new LList <char *> ();

	for ( size_t i = 0; i < names->size (); ++i ) {

		if ( !names->valid (i) ) continue;

		char const *name = names->get (i);

		if ( directory && !strstr ( name, directory ) ) continue;
		if ( filter && !strstr ( name, filter ) ) continue;

		result->insert ( cc_newstr ( name ) );

	}

	delete names;

	return result;

}
