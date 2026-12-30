/*

  DataFormat

	One saved object: a table name, an ID and a set of named values.
	Objects are stored through this instead of being written to a FILE.

  */

#ifndef _included_dataformat_h
#define _included_dataformat_h

#include "tosser.h"


class DataFormat
{

public:

	enum inttypes { TYPE_INTEGER = 0, TYPE_STRING = 1, TYPE_REAL = 2 };

	struct Content
	{
		char *value;
		char const *type;

		Content ( char *newvalue, char const *newtype ) : value ( newvalue ), type ( newtype ) {}
		~Content () { delete [] value; }
	};

	bool hasid;

protected:

	char *name;
	long id;
	BTree <Content *> contents;

public:

	DataFormat ();
	DataFormat ( char const *newname );
	DataFormat ( char const *newname, long newid );
	~DataFormat ();

	void setName ( char const *newname );
	char const *getName () const;
	void setID ( long newid );
	long getID ();

	char const *getData ( char const *key ) const;
	char const *getDataType ( char const *key ) const;
	int getInt ( char const *key ) const;							// 0 when it is missing
	double getReal ( char const *key ) const;						// The same
	DArray <char const *> *getDataKeys () const;

	void insert ( char const *key, char const *value, inttypes type );
	void insert ( char const *key, int value );
	void insert ( char const *key, unsigned long value );
#ifdef _WIN64
	void insert ( char const *key, unsigned long long value );	// size_t
#endif
	void insert ( char const *key, bool value );
	void insert ( char const *key, double value );
	void insert ( char const *key, float value );
	void insert ( char const *key, long value );

};


#endif
