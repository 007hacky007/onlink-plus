#ifndef _included_sqlite_plugin_h
#define _included_sqlite_plugin_h

#include <map>
#include <string>

#include <sqlite3.h>

#include <crisscross/string_utils.h>

#include "tosser.h"
#include "lib/synchronizer/plugin/plugin.h"
#include "lib/synchronizer/dataformat.h"


struct TableData
{

	char *name;
	bool checked;				// Has every column that an object needs
	bool checkedref;			// The same, for an object in a collection
	char *sql;					// The query that created it
	long rows;					// Highest row ID when the file was opened

	TableData ( char const *newsql, long newrows )
		: name ( NULL ), checked ( false ), checkedref ( false ), sql ( cc_newstr ( newsql ) ), rows ( newrows ) {}
	~TableData () { delete [] name; delete [] sql; }

};


struct LoadData
{

	sqlite3_stmt *statement;
	std::map <long, DataFormat *> objects;		// Read, but not asked for yet. By row ID
	std::map <std::string, long> references;	// First object read of each collection
	int nextid;									// Object to return next, or -1

	LoadData ( sqlite3 *db, TableData *tbl, bool ordered );
	~LoadData ();

	void Keep ( DataFormat *object );			// Until it is asked for
	DataFormat *Take ( long id );				// NULL if it is not here

};


class sqlite_plugin : public Plugin
{

protected:

	sqlite3 *db;
	char *filename;
	BTree <TableData *> tables;
	BTree <LoadData *> loads;

protected:

	void loadTablesData ();
	void clearTablesData ();
	TableData *createTable ( DataFormat *data );
	DataFormat *getNextData ( LoadData *load, bool pack );

	int  insert ( DataFormat *data );
	int  update ( DataFormat *data );
	void remove ( DataFormat *data );

public:

	sqlite_plugin ();
	~sqlite_plugin ();

	static char const *fileExtension ();

	bool open ( char const *newfilename, bool create );
	bool isOpened () { return db != NULL; }
	size_t patch ( TextReader *file, size_t version );

	void prepare () { sqlite3_exec ( db, "BEGIN TRANSACTION", NULL, NULL, NULL ); }
	int  insertObject ( DataFormat *data, bool removed );
	void finalize () { sqlite3_exec ( db, "END TRANSACTION", NULL, NULL, NULL ); }

	DataFormat *loadObject ( char const *table, int id );
	DataFormat *loadObject ( char const *table, char const *super_ref );
	DataFormat *loadNextObject ( char const *table );
	void clearLoad ();

	bool hasCompany ( char const *name );
	void replaceText ( char const *from, char const *to );

	bool copy ( char const *copyname );
	void close ();

};


#endif
