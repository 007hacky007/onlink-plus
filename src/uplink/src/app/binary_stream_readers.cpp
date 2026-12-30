#include <stdio.h>
#include <string.h>

#include <iostream>

#include "utility/tfilesys.h"

#include "app/binary_stream_readers.h"

#include "mmgr.h"


// ============================================================================


BinaryReader::BinaryReader ()
:	m_eof ( false )
{

	m_filename [0] = '\0';

}

BinaryReader::~BinaryReader ()
{
}

size_t BinaryReader::GetSize ()
{

	int position = Tell ();
	Seek ( 0, SEEK_END );
	int size = Tell ();
	Seek ( position, SEEK_SET );

	return size;

}


// ============================================================================


BinaryFileReader::BinaryFileReader ( char const *filename )
{

	if ( filename ) {
		strncpy ( m_filename, filename, sizeof ( m_filename ) - 1 );
		m_file = TFileSysOpen ( filename, "rb" );
	}

}

BinaryFileReader::~BinaryFileReader ()
{

	fclose ( m_file );

}

bool BinaryFileReader::IsOpen ()
{

	return m_file != NULL;

}

char *BinaryFileReader::GetFileType ()
{

	char *extension = strrchr ( m_filename, '.' );
	if ( extension ) return extension + 1;

	return &m_filename [strlen ( m_filename )];

}

signed char BinaryFileReader::ReadS8 ()
{

	int value = fgetc ( m_file );
	if ( value == EOF ) m_eof = true;

	return value;

}

short BinaryFileReader::ReadS16 ()
{

	int b1 = fgetc ( m_file );
	int b2 = fgetc ( m_file );

	if ( b1 == EOF || b2 == EOF ) m_eof = true;

	return ( b2 << 8 ) | b1;

}

int BinaryFileReader::ReadS32 ()
{

	int b1 = fgetc ( m_file );
	int b2 = fgetc ( m_file );
	int b3 = fgetc ( m_file );
	int b4 = fgetc ( m_file );

	if ( b1 == EOF || b2 == EOF || b3 == EOF || b4 == EOF ) m_eof = true;

	return ( b4 << 24 ) | ( b3 << 16 ) | ( b2 << 8 ) | b1;

}

size_t BinaryFileReader::ReadBytes ( unsigned int count, unsigned char *buffer )
{

	unsigned int numread = fread ( buffer, 1, count, m_file );
	if ( numread < count ) m_eof = true;

	return numread;

}

int BinaryFileReader::Seek ( int offset, int origin )
{

	return fseek ( m_file, offset, origin );

}

int BinaryFileReader::Tell ()
{

	return ftell ( m_file );

}


// ============================================================================


BinaryDataReader::BinaryDataReader ( unsigned char const *data, unsigned int dataSize, char const *filename )
:	m_offset ( 0 ),
	m_data ( data ),
	m_dataSize ( dataSize )
{

	strncpy ( m_filename, filename, sizeof ( m_filename ) - 1 );

}

BinaryDataReader::~BinaryDataReader ()
{
}

bool BinaryDataReader::IsOpen ()
{

	return true;

}

char *BinaryDataReader::GetFileType ()
{

	char *extension = strrchr ( m_filename, '.' );
	if ( extension ) return extension + 1;

	return &m_filename [strlen ( m_filename )];

}

signed char BinaryDataReader::ReadS8 ()
{

	if ( m_offset >= m_dataSize ) {
		m_eof = true;
		return EOF;
	}

	return m_data [m_offset++];

}

short BinaryDataReader::ReadS16 ()
{

	if ( m_offset >= m_dataSize - 1 ) {
		m_eof = true;
		return 0;
	}

	int b1 = m_data [m_offset++];
	int b2 = m_data [m_offset++];

	return ( b2 << 8 ) | b1;

}

int BinaryDataReader::ReadS32 ()
{

	if ( m_offset >= m_dataSize - 3 ) {
		m_eof = true;
		return 0;
	}

	int b1 = m_data [m_offset++];
	int b2 = m_data [m_offset++];
	int b3 = m_data [m_offset++];
	int b4 = m_data [m_offset++];

	return ( b4 << 24 ) | ( b3 << 16 ) | ( b2 << 8 ) | b1;

}

size_t BinaryDataReader::ReadBytes ( unsigned int count, unsigned char *buffer )
{

	if ( m_eof ) return 0;

	for ( unsigned int i = 0; i < count; ++i ) {

		buffer [i] = ReadS8 ();

		if ( m_offset >= m_dataSize ) {
			m_eof = true;
			return i + 1;
		}

	}

	return count;

}

int BinaryDataReader::Seek ( int offset, int origin )
{

	switch ( origin ) {

		case SEEK_CUR :
			m_offset += offset;
			break;

		case SEEK_END :
			m_offset = m_dataSize - offset;
			break;

		case SEEK_SET :
			m_offset = offset;
			break;

	}

	m_eof = m_offset >= m_dataSize;

	return 0;

}

int BinaryDataReader::Tell ()
{

	return m_offset;

}
