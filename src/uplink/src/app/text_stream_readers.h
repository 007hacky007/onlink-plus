/*

  Text readers

	Read a text line by line and token by token, from a file or from memory.
	A line can be encrypted ( redshirt2 ), and # starts a comment.

  */

#ifndef _included_text_stream_readers_h
#define _included_text_stream_readers_h

// ============================================================================

#include <stdio.h>

#include <string>


class TextReader
{

protected:

	char m_seperatorChars [16];
	char m_filename [256];
	int m_offsetIndex;
	int m_fileEncrypted;						// -1 until the first line is read

public:

	int m_tokenIndex;
	char *m_line;
	unsigned int m_maxLineLen;
	int m_lineNum;

protected:

	void DoubleMaxLineLen ();
	void CleanLine ();							// Decrypts it and removes the comment

public:

	TextReader ();
	virtual ~TextReader ();

	virtual bool IsOpen () = 0;
	virtual bool ReadLine () = 0;				// false = that was the last line

	bool TokenAvailable ();
	char *GetNextToken ();						// NULL if there are no more on this line
	char *GetRestOfLine ();

	char *GetFilename ();

	void SetSeperatorChars ( char const *seperators );
	void SetDefaultSeperatorChars ();

};


// ============================================================================


class TextFileReader : public TextReader
{

protected:

	FILE *m_file;

public:

	TextFileReader ( char const *filename );
	TextFileReader ( std::string const &filename );
	~TextFileReader ();

	bool IsOpen ();
	bool ReadLine ();

};


// ============================================================================


class TextDataReader : public TextReader
{

protected:

	char const *m_data;
	unsigned int m_dataSize;
	unsigned int m_offset;

public:

	TextDataReader ( char const *data, unsigned int dataSize, char const *filename );

	bool IsOpen ();
	bool ReadLine ();

};

#endif
