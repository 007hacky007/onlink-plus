#ifdef WIN32
#include <windows.h>
#endif

#include <stdio.h>
#include <string.h>

#include <iostream>

#include "utility/tfilesys.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/text_stream_readers.h"

#include "mmgr.h"


static const int s_offsets [] = { 31, 7, 9, 1, 11, 2, 5, 5, 3, 17, 40, 12, 35, 22, 27, 2 };


// ============================================================================


TextReader::TextReader ()
:	m_offsetIndex ( 0 ),
	m_fileEncrypted ( -1 ),
	m_maxLineLen ( 128 ),
	m_lineNum ( 0 )
{

	m_filename [0] = '\0';
	m_line = new char [m_maxLineLen + 1];
	m_line [0] = '\0';
	SetDefaultSeperatorChars ();

}

TextReader::~TextReader ()
{

	delete [] m_line;

}

void TextReader::DoubleMaxLineLen ()
{

	UplinkAssert ( m_maxLineLen < 65536 );

	char *newLine = new char [m_maxLineLen * 2 + 1];
	memcpy ( newLine, m_line, m_maxLineLen + 1 );
	delete [] m_line;
	m_line = newLine;
	m_maxLineLen *= 2;

}

void TextReader::CleanLine ()
{

	if ( m_fileEncrypted ) {

		int len = strlen ( m_line );

		if ( m_fileEncrypted == -1 ) {

			if ( strncasecmp ( m_line, "redshirt2", 9 ) == 0 ) {

				m_fileEncrypted = 1;
				for ( int i = 9; i < len; ++i )
					m_line [i - 9] = m_line [i];
				len -= 9;

			}
			else
				m_fileEncrypted = 0;

		}

		if ( m_fileEncrypted ) {

			for ( int i = 0; i < len; ++i ) {

				if ( m_line [i] > 32 ) {

					m_offsetIndex++;
					m_offsetIndex %= 16;
					int j = m_line [i] - s_offsets [m_offsetIndex];
					if ( j < 33 ) j += 95;
					m_line [i] = j;

				}

			}

		}

	}

	char *c = m_line;
	int numAdjacentAngleBracketsFound = 0;

	while ( *c != '\0' ) {

		if ( *c == '<' || *c == '>' ) {
			numAdjacentAngleBracketsFound++;
			UplinkAssert ( numAdjacentAngleBracketsFound < 3 );
		}
		else if ( *c == '#' ) {
			*c = '\0';
			break;
		}
		else
			numAdjacentAngleBracketsFound = 0;

		c++;

	}

}

void TextReader::SetSeperatorChars ( char const *seperators )
{

	strncpy ( m_seperatorChars, seperators, sizeof ( m_seperatorChars ) - 1 );

}

void TextReader::SetDefaultSeperatorChars ()
{

	strcpy ( m_seperatorChars, " \t\n\r:," );

}

bool TextReader::TokenAvailable ()
{

	unsigned int index = m_tokenIndex;

	while ( m_line [index] != '\0' ) {

		if ( strchr ( m_seperatorChars, m_line [index] ) == NULL )
			return true;

		++index;

	}

	return false;

}

char *TextReader::GetFilename ()
{

	return m_filename;

}

char *TextReader::GetNextToken ()
{

	int index = m_tokenIndex;

	while ( m_line [index] != '\0' && strchr ( m_seperatorChars, m_line [index] ) )
		++index;

	if ( m_line [index] == '\0' ) return NULL;

	m_tokenIndex = index;

	while ( m_line [index] != '\0' ) {

		if ( m_line [m_tokenIndex] == '\0' ) break;				// The next token would be behind the line

		if ( strchr ( m_seperatorChars, m_line [m_tokenIndex] ) ) {
			m_line [m_tokenIndex] = '\0';
			m_tokenIndex++;
			break;
		}

		m_tokenIndex++;

	}

	return &m_line [index];

}

char *TextReader::GetRestOfLine ()
{

	int index = m_tokenIndex;

	if ( m_line [index] == '\0' ) return NULL;

	while ( m_line [index] != '\0' && strchr ( m_seperatorChars, m_line [index] ) != NULL )
		++index;

	return &m_line [index];

}


// ============================================================================


TextFileReader::TextFileReader ( char const *filename )
{

	strncpy ( m_filename, filename, sizeof ( m_filename ) - 1 );
	m_file = TFileSysOpen ( filename, "r" );

}

TextFileReader::TextFileReader ( std::string const &filename )
{

	strncpy ( m_filename, filename.c_str (), sizeof ( m_filename ) - 1 );
	m_file = TFileSysOpen ( filename.c_str (), "r" );

}

TextFileReader::~TextFileReader ()
{

	if ( m_file ) fclose ( m_file );

}

bool TextFileReader::IsOpen ()
{

	return m_file != NULL && m_line != NULL;

}

bool TextFileReader::ReadLine ()
{

	bool eof = false;
	m_tokenIndex = 0;

	if ( fgets ( m_line, m_maxLineLen + 1, m_file ) == NULL )
		eof = true;

	bool complete = false;

	while ( !complete && !eof ) {

		if ( strchr ( m_line, '\n' ) != NULL )
			complete = true;

		else {
			unsigned int oldLineLen = m_maxLineLen;
			DoubleMaxLineLen ();
			if ( fgets ( &m_line [oldLineLen], oldLineLen + 1, m_file ) == NULL )
				eof = true;
		}

	}

	CleanLine ();
	m_lineNum++;

	return !eof;

}


// ============================================================================


TextDataReader::TextDataReader ( char const *data, unsigned int dataSize, char const *filename )
:	m_data ( data ),
	m_dataSize ( dataSize ),
	m_offset ( 0 )
{

	strncpy ( m_filename, filename, sizeof ( m_filename ) - 1 );

}

bool TextDataReader::IsOpen ()
{

	return true;

}

bool TextDataReader::ReadLine ()
{

	bool eof = false;
	m_tokenIndex = 0;

	unsigned int i;
	for ( i = m_offset; i < m_dataSize; ++i )
		if ( m_data [i] == '\n' )
			break;

	if ( i == m_dataSize ) {
		i = m_dataSize - 1;
		eof = true;
	}

	unsigned int lineLen = i - m_offset + 1;

	while ( lineLen > m_maxLineLen )
		DoubleMaxLineLen ();

	memcpy ( m_line, &m_data [m_offset], lineLen );
	m_line [lineLen] = '\0';
	m_offset += lineLen;

	CleanLine ();
	m_lineNum++;

	return !eof;

}
