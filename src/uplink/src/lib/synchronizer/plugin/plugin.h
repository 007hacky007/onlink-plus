/*

  Plugin

	A file format that saved objects can be stored in.
	SQLite is the only one.

  */

#ifndef _included_plugin_h
#define _included_plugin_h

#include <stddef.h>

class DataFormat;
class TextReader;


enum plugin_t { PLUGIN_SQLITE = 0 };


class Plugin
{

public:

	size_t type;

public:

	Plugin ();
	virtual ~Plugin ();

	static Plugin *newPlugin ( size_t newtype );
	static char const *getExtension ( size_t type );

	virtual bool open ( char const *filename, bool create ) = 0;
	virtual bool isOpened () { return false; }
	virtual size_t patch ( TextReader *file, size_t version ) = 0;		// Returns the version reached

	virtual void prepare () {}											// Before and after writing
	virtual int  insertObject ( DataFormat *data, bool removed ) = 0;	// Returns the row ID
	virtual void finalize () {}

	virtual DataFormat *loadObject ( char const *table, int id ) = 0;
	virtual DataFormat *loadObject ( char const *table, char const *super_ref ) = 0;
	virtual DataFormat *loadNextObject ( char const *table ) = 0;
	virtual void clearLoad () = 0;

	virtual bool hasCompany ( char const *name ) = 0;
	virtual void replaceText ( char const *from, char const *to ) = 0;	// In everything that is saved, before anything is loaded

	virtual bool copy ( char const *copyname ) = 0;						// Of the whole file, not while it is written
	virtual void close () = 0;

};


#endif
