/*

  Binary readers

	Read numbers and bytes, from a file or from memory.

  */

#ifndef _included_binary_stream_readers_h
#define _included_binary_stream_readers_h

// ============================================================================

#include <stdio.h>


class BinaryReader
{

public:

	bool m_eof;

protected:

	char m_filename [256];

public:

	BinaryReader ();
	virtual ~BinaryReader ();

	virtual bool IsOpen () = 0;
	virtual char *GetFileType () = 0;			// What stands after the last dot

	virtual signed char ReadS8 () = 0;
	virtual short ReadS16 () = 0;
	virtual int ReadS32 () = 0;

	virtual size_t ReadBytes ( unsigned int count, unsigned char *buffer ) = 0;

	virtual int Seek ( int offset, int origin ) = 0;
	virtual int Tell () = 0;

	size_t GetSize ();

};


// ============================================================================


class BinaryFileReader : public BinaryReader
{

protected:

	FILE *m_file;

public:

	BinaryFileReader ( char const *filename );
	~BinaryFileReader ();

	bool IsOpen ();
	char *GetFileType ();

	signed char ReadS8 ();
	short ReadS16 ();
	int ReadS32 ();

	size_t ReadBytes ( unsigned int count, unsigned char *buffer );

	int Seek ( int offset, int origin );
	int Tell ();

};


// ============================================================================


class BinaryDataReader : public BinaryReader
{

protected:

	unsigned int m_offset;
	unsigned char const *m_data;
	unsigned int m_dataSize;

public:

	BinaryDataReader ( unsigned char const *data, unsigned int dataSize, char const *filename );
	~BinaryDataReader ();

	bool IsOpen ();
	char *GetFileType ();

	signed char ReadS8 ();
	short ReadS16 ();
	int ReadS32 ();

	size_t ReadBytes ( unsigned int count, unsigned char *buffer );

	int Seek ( int offset, int origin );
	int Tell ();

};

#endif
