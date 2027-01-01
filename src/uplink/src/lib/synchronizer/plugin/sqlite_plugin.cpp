#include "stdafx.h"

#include <string>

#include <crisscross/string_utils.h>

#include "gucci.h"
#include "filesys.h"

#include "app/app.h"
#include "app/globals.h"

#include "app/text_stream_readers.h"

#include "lib/synchronizer/plugin/sqlite_plugin.h"


LoadData::LoadData ( sqlite3 *db, TableData *tbl, bool ordered )
{

	UplinkAssert ( tbl );

	statement = NULL;
	nextid = -1;

	std::string query = "SELECT * FROM \"";
	query += tbl->name;
	if ( ordered ) query += "\" ORDER BY COALESCE(\"sup_ref\",\"key\");";
	else query += "\";";

	int result = sqlite3_prepare_v2 ( db, query.c_str (), -1, &statement, NULL );
	if ( result != SQLITE_OK ) UplinkAssert ( false );

}

LoadData::~LoadData ()
{

	if ( statement ) sqlite3_finalize ( statement );
	statement = NULL;

	for ( std::map <long, DataFormat *>::iterator it = objects.begin (); it != objects.end (); ++it )
		delete it->second;

}

void LoadData::Keep ( DataFormat *object )
{

	DataFormat *&place = objects [ object->getID () ];
	if ( place != object ) delete place;
	place = object;

}

DataFormat *LoadData::Take ( long id )
{

	std::map <long, DataFormat *>::iterator it = objects.find ( id );
	if ( it == objects.end () ) return NULL;

	DataFormat *object = it->second;
	objects.erase ( it );
	return object;

}

int ExecQuery ( sqlite3 *db, char const *query, unsigned char important )
{

	int result = sqlite3_exec ( db, query, NULL, NULL, NULL );

	if ( result != SQLITE_OK ) {
		if ( important )
			UplinkAbortArgs ( "SQLITE failed to execute query %s. Reason: %s", query, sqlite3_errmsg ( db ) );
		App::Output ( "SQLITE failed to execute query %s. Reason: %s", query, sqlite3_errmsg ( db ) );
	}

	return result;

}

// As a text of a query

static std::string quoted ( char const *value )
{

	std::string text = "'";

	for ( ; *value; ++value ) {
		if ( *value == '\'' ) text += '\'';
		text += *value;
	}

	return text + "'";

}

bool alterTable ( sqlite3 *db, char const *table, char const *column, char const *type )
{

	size_t size = strlen ( table ) + strlen ( column ) + strlen ( type ) + 25;
	char *query = new char [size];
	snprintf ( query, size, "ALTER TABLE \"%s\" ADD \"%s\" %s;", table, column, type );
	int result = ExecQuery ( db, query, false );
	delete [] query;
	return result == SQLITE_OK;

}

void checkQuery ( sqlite3 *db, TableData *table, DataFormat *data )
{

	char const *name = data->getName ();
	bool changed = false;

	DArray <char const *> *ids = data->getDataKeys ();

	size_t count = ids->size ();
	for ( size_t i = 0; i < count; ++i ) {
		if ( ids->valid ( i ) ) {
			char const *cname = ids->get ( i );
			if ( !strstr ( table->sql, cname ) ) {
				char const *type = data->getDataType ( cname );
				UplinkAssert ( type );
				UplinkAssert ( alterTable(db, name, cname, type) );
				changed = true;
			}
		}
	}

	delete ids;

	if ( changed ) {

		delete [] table->sql;

		sqlite3_stmt *statement;
		int result = sqlite3_prepare_v2 ( db, "SELECT sql FROM sqlite_master WHERE type LIKE 'table' AND tbl_name LIKE ?;", -1, &statement, NULL );
		if ( result != SQLITE_OK ) UplinkAssert ( false );

		sqlite3_bind_text ( statement, 1, name, -1, NULL );
		if ( sqlite3_step ( statement ) != SQLITE_DONE )
			table->sql = cc_newstr ( (char const *) sqlite3_column_text ( statement, 0 ) );
		sqlite3_finalize ( statement );

	}

}

void getRow ( sqlite3_stmt *stmnt, DataFormat *elem )
{

	UplinkAssert ( stmnt );
	UplinkAssert ( elem );

	int count = sqlite3_column_count ( stmnt );

	for ( int i = 0; i < count; ++i ) {
		char const *name = sqlite3_column_name ( stmnt, i );
		if ( !elem->hasid && strcmp ( name, "id" ) == 0 )
			elem->setID ( sqlite3_column_int ( stmnt, i ) );
		else
			elem->insert ( name, (char const *) sqlite3_column_text ( stmnt, i ), DataFormat::TYPE_STRING );
	}

}

// Reads the rest of a collection and links its objects with "next"

void packData ( LoadData *load, DataFormat *first )
{

	char const *reference = first->getData ( "sup_ref" );
	if ( !reference ) return;

	DataFormat *previous = first;

	do {

		int result = sqlite3_step ( load->statement );

		if ( result != SQLITE_ROW ) {
			if ( result != SQLITE_DONE )
				UplinkAbortArgs ( "SQLITE failed to load data. Reason: %s", sqlite3_errmsg ( sqlite3_db_handle ( load->statement ) ) );
			sqlite3_finalize ( load->statement );
			load->statement = NULL;
			return;
		}

		DataFormat *data = new DataFormat ();
		getRow ( load->statement, data );
		load->Keep ( data );

		char const *other = data->getData ( "sup_ref" );

		if ( other && strcmp ( other, reference ) == 0 )
			previous->insert ( "next", data->getID () );
		else
			load->nextid = data->getID ();

		previous = data;

	} while ( load->nextid == -1 );

}

sqlite_plugin::sqlite_plugin ()
{
	db = NULL;
	filename = NULL;
}

sqlite_plugin::~sqlite_plugin ()
{
	close ();
}

char const *sqlite_plugin::fileExtension ()
{
	return ".db";
}

bool sqlite_plugin::open ( char const *newfilename, bool create )
{

	close ();

	unsigned int size = strlen ( newfilename ) + 5;
	filename = new char [size];
	snprintf ( filename, size, "%s%s", newfilename, fileExtension () );

	if ( !TFileSysFileExists ( filename ) ) {

		if ( create ) {
			FILE *file = TFileSysOpen ( filename, "w" );
			if ( file ) {
				fclose ( file );
			}
			else {
				delete [] filename;
				filename = NULL;
				return false;
			}
		}
		else {
			delete [] filename;
			filename = NULL;
			return false;
		}

	}

	int result = sqlite3_open_v2 ( filename, &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_NOMUTEX, NULL );

	if ( result != SQLITE_OK ) {
		App::Output ( "SQLITE failed to open the database. Error: %d. Reason: %s", result, sqlite3_errstr ( result ) );
		sqlite3_close ( db );
		db = NULL;
		delete [] filename;
		filename = NULL;
		return false;
	}

	ExecQuery ( db, "PRAGMA foreign_keys = ON", true );

	// In a file, so that the last save is still there when the game stops while it writes

	ExecQuery ( db, "PRAGMA journal_mode = DELETE", true );
	ExecQuery ( db, "PRAGMA synchronous = OFF", true );

	loadTablesData ();

	return true;

}

bool sqlite_plugin::copy ( char const *copyname )
{

	sqlite3 *target = NULL;
	bool done = false;

	if ( db && sqlite3_open_v2 ( copyname, &target, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_NOMUTEX, NULL ) == SQLITE_OK ) {
		sqlite3_backup *backup = sqlite3_backup_init ( target, "main", db, "main" );
		if ( backup ) {
			done = sqlite3_backup_step ( backup, -1 ) == SQLITE_DONE;
			sqlite3_backup_finish ( backup );
		}
	}
	sqlite3_close ( target );
	return done;

}

bool sqlite_plugin::hasCompany ( char const *name )
{

	std::string query = "SELECT 1 FROM \"company\" WHERE \"name\" = " + quoted ( name ) + ";";
	sqlite3_stmt *statement = NULL;
	bool found = sqlite3_prepare_v2 ( db, query.c_str (), -1, &statement, NULL ) == SQLITE_OK && sqlite3_step ( statement ) == SQLITE_ROW;
	sqlite3_finalize ( statement );
	return found;

}

void sqlite_plugin::replaceText ( char const *from, char const *to )
{

	std::string queries;
	sqlite3_stmt *statement = NULL;
	char const *columns = "SELECT t.name, c.name FROM sqlite_master t, pragma_table_info ( t.name ) c WHERE t.type = 'table' AND t.name NOT LIKE 'sqlite%';";
	if ( sqlite3_prepare_v2 ( db, columns, -1, &statement, NULL ) != SQLITE_OK ) UplinkAssert ( false );

	while ( sqlite3_step ( statement ) == SQLITE_ROW ) {
		std::string table = (char const *) sqlite3_column_text ( statement, 0 );
		std::string column = (char const *) sqlite3_column_text ( statement, 1 );
		queries += "UPDATE \"" + table + "\" SET \"" + column + "\" = replace ( \"" + column + "\", " + quoted ( from ) + ", " + quoted ( to ) +
				   " ) WHERE instr ( \"" + column + "\", " + quoted ( from ) + " ) > 0;";
	}

	sqlite3_finalize ( statement );

	prepare ();
	ExecQuery ( db, queries.c_str (), true );
	finalize ();

}

void sqlite_plugin::close ()
{

	if ( db ) sqlite3_close ( db );
	db = NULL;

	clearTablesData ();
	clearLoad ();

	delete [] filename;
	filename = NULL;

}

void sqlite_plugin::loadTablesData ()
{

	UplinkAssert ( db );

	sqlite3_stmt *statement;
	int result = sqlite3_prepare_v2 ( db, "SELECT tbl_name,sql,seq FROM sqlite_master LEFT OUTER JOIN sqlite_sequence ss ON tbl_name LIKE ss.name WHERE type LIKE 'table';", -1, &statement, NULL );
	if ( result != SQLITE_OK ) return;

	while ( sqlite3_step ( statement ) != SQLITE_DONE ) {

		char const *sql = (char const *) sqlite3_column_text ( statement, 1 );
		int rows = sqlite3_column_int ( statement, 2 );

		TableData *table = new TableData ( sql, rows );
		table->name = cc_newstr ( (char const *) sqlite3_column_text ( statement, 0 ) );
		tables.insert ( table->name, table );

	}

	sqlite3_finalize ( statement );

}

void sqlite_plugin::clearTablesData ()
{

	DArray <TableData *> *all = tables.ConvertToDArray ();

	for ( int i = all->size () - 1; i >= 0; --i )
		if ( all->valid ( i ) )
			delete all->get ( i );

	tables.empty ();
	delete all;

}

void sqlite_plugin::clearLoad ()
{

	if ( loads.size () > 0 ) {

		DArray <LoadData *> *all = loads.ConvertToDArray ();

		for ( int i = all->size () - 1; i >= 0; --i )
			if ( all->valid ( i ) )
				delete all->get ( i );

		delete all;

	}

	loads.empty ();

}

TableData *sqlite_plugin::createTable ( DataFormat *data )
{

	UplinkAssert ( data );

	std::string query = "CREATE TABLE \"";
	query += data->getName ();
	query += "\" (\"id\" INTEGER PRIMARY KEY AUTOINCREMENT";

	DArray <char const *> *ids = data->getDataKeys ();

	size_t count = ids->size ();
	for ( size_t i = 0; i < count; ++i ) {
		if ( ids->valid ( i ) ) {
			UplinkAssert ( ids->get(i) );
			query += ",\"";
			query += ids->get ( i );
			query += "\" ";
			char const *type = data->getDataType ( ids->get ( i ) );
			query += type;
			query += *type == 'T' ? " DEFAULT NULL" : " DEFAULT 0";
		}
	}

	delete ids;

	query += ");";

	TableData *table = NULL;
	ExecQuery ( db, query.c_str (), true );
	table = new TableData ( query.c_str (), 0 );
	table->name = cc_newstr ( data->getName () );
	tables.insert ( data->getName (), table );

	return table;

}

int sqlite_plugin::insert ( DataFormat *data )
{

	UplinkAssert ( db );
	UplinkAssert ( data );

	char const *name = data->getName ();
	UplinkAssert ( name );

	TableData *table = tables.find ( name, NULL );

	if ( !table ) {
		table = createTable ( data );
		table->checked = true;
		if ( data->getData ( "sup_ref" ) ) table->checkedref = true;
	}
	else if ( !table->checked || ( !table->checkedref && data->getData ( "sup_ref" ) ) ) {
		table->checked = true;
		if ( data->getData ( "sup_ref" ) ) table->checkedref = true;
		checkQuery ( db, table, data );
	}

	std::string query = "INSERT INTO \"";
	std::string values = " VALUES (";

	query += name;
	query += "\" (\"id\"";

	long id = data->getID ();
	if ( id == 0 ) {
		values += "NULL";
	}
	else {
		char text [21];
		snprintf ( text, sizeof ( text ), "%ld", id );
		values += text;
	}

	DArray <char const *> *ids = data->getDataKeys ();

	size_t count = ids->size ();
	for ( size_t i = 0; i < count; ++i ) {
		if ( ids->valid ( i ) ) {
			UplinkAssert ( ids->get(i) );
			query += ",\"";
			query += ids->get ( i );
			query += "\"";
			char const *value = data->getData ( ids->get ( i ) );
			if ( value ) {
				values += ",";
				values += quoted ( value );
			}
			else {
				values += ",NULL";
			}
		}
	}

	delete ids;

	query += ")";
	query += values;
	query += ");";

	ExecQuery ( db, query.c_str (), true );

	return sqlite3_last_insert_rowid ( db );

}

int sqlite_plugin::update ( DataFormat *data )
{

	UplinkAssert ( db );
	UplinkAssert ( data );

	char const *name = data->getName ();
	UplinkAssert ( name );

	TableData *table = tables.find ( name, NULL );

	if ( !table ) {
		char message [256];
		snprintf ( message, sizeof ( message ), "Couldn't find table %s in database file %s", name, filename );
		UplinkAbort ( message );
	}

	if ( !table->checked || ( !table->checkedref && data->getData ( "sup_ref" ) ) ) {
		table->checked = true;
		if ( data->getData ( "sup_ref" ) ) table->checkedref = true;
		checkQuery ( db, table, data );
	}

	std::string query = "UPDATE \"";
	query += name;
	query += "\" SET ";

	DArray <char const *> *ids = data->getDataKeys ();

	size_t count = ids->size ();
	for ( size_t i = 0; i < count; ++i ) {
		if ( ids->valid ( i ) ) {
			UplinkAssert ( ids->get(i) );
			query += "\"";
			query += ids->get ( i );
			query += "\"=";
			char const *value = data->getData ( ids->get ( i ) );
			if ( value ) {
				query += quoted ( value );
				query += ",";
			}
			else {
				query += "NULL,";
			}
		}
	}

	delete ids;

	query.replace ( query.length () - 1, 1, " " );

	char where [32];
	snprintf ( where, sizeof ( where ), "WHERE id = %ld", data->getID () );
	query += where;

	if ( ExecQuery ( db, query.c_str (), false ) != SQLITE_OK )
		return insert ( data );

	return data->getID ();

}

void sqlite_plugin::remove ( DataFormat *data )
{

	if ( !tables.find ( data->getName (), NULL ) ) return;

	std::string query = "DELETE FROM \"";
	query += data->getName ();
	query += "\" WHERE \"";

	long id = data->getID ();

	if ( id != 0 ) {
		char text [21];
		snprintf ( text, sizeof ( text ), "%ld", id );
		query += "id\" = ";
		query += text;
		query += ";";
	}
	else {
		char const *reference = data->getData ( "sup_ref" );
		char const *key = data->getData ( "key" );
		query += "sup_ref\" = ";
		if ( !reference ) {
			query += "NULL";
		}
		else {
			query += quoted ( reference );
		}
		if ( key ) {
			query += " AND \"key\" = ";
			query += quoted ( key );
		}
		query += ";";
	}

	ExecQuery ( db, query.c_str (), true );

}

int sqlite_plugin::insertObject ( DataFormat *data, bool removed )
{

	if ( removed ) {
		remove ( data );
		return 0;
	}

	if ( data->getID () != 0 ) return update ( data );

	return insert ( data );

}

DataFormat *sqlite_plugin::getNextData ( LoadData *load, bool pack )
{

	// The last one can be waiting although everything has been read

	if ( !load->statement && load->nextid == -1 ) return NULL;

	DataFormat *data;

	if ( load->nextid == -1 ) {

		int result = sqlite3_step ( load->statement );

		if ( result == SQLITE_DONE ) {
			sqlite3_finalize ( load->statement );
			load->statement = NULL;
			return NULL;
		}

		if ( result != SQLITE_ROW )
			UplinkAbortArgs ( "SQLITE failed to load data. Reason: %s", sqlite3_errmsg ( db ) );

		data = new DataFormat ();
		getRow ( load->statement, data );
		load->nextid = -1;

	}
	else {

		DataFormat *match = load->Take ( load->nextid );
		load->nextid = -1;
		UplinkAssert ( match );
		data = match;

	}

	if ( pack && load->statement ) packData ( load, data );

	return data;

}

DataFormat *sqlite_plugin::loadObject ( char const *table, int id )
{

	UplinkAssert ( table );

	LoadData *ld = loads.find ( table, NULL );

	if ( !ld ) {
		TableData *data = tables.find ( table, NULL );
		if ( !data ) return NULL;
		ld = new LoadData ( db, data, strstr ( data->sql, "sup_ref" ) != NULL );
		loads.insert ( table, ld );
		UplinkAssert ( ld );
	}

	if ( id <= 0 ) return NULL;

	DataFormat *object = ld->Take ( id );
	if ( object ) return object;

	while ( !object ) {

		object = getNextData ( ld, true );
		if ( !object ) return NULL;

		if ( object->getID () == id ) continue;

		ld->Keep ( object );

		char const *reference = object->getData ( "sup_ref" );
		if ( reference )
			ld->references [reference] = object->getID ();
		if ( object->getID () > id )
			return NULL;

		object = NULL;

	}

	return object;

}

DataFormat *sqlite_plugin::loadObject ( char const *table, char const *super_ref )
{

	UplinkAssert ( table );
	UplinkAssert ( super_ref );

	LoadData *ld = loads.find ( table, NULL );

	if ( !ld ) {
		TableData *data = tables.find ( table, NULL );
		if ( !data || !strstr ( data->sql, "sup_ref" ) ) return NULL;
		ld = new LoadData ( db, data, true );
		loads.insert ( table, ld );
		UplinkAssert ( ld );
	}

	DataFormat *object;
	std::map <std::string, long>::iterator first = ld->references.find ( super_ref );

	if ( first != ld->references.end () ) {
		object = ld->Take ( first->second );
		ld->references.erase ( first );
		if ( object ) return object;
	}

	do {

		object = getNextData ( ld, true );
		if ( !object ) return NULL;

		char const *reference = object->getData ( "sup_ref" );

		if ( !reference ) {
			ld->Keep ( object );
			object = NULL;
		}
		else if ( strcmp ( reference, super_ref ) != 0 ) {
			ld->Keep ( object );
			ld->references [reference] = object->getID ();
			object = NULL;
		}

	} while ( !object );

	return object;

}

DataFormat *sqlite_plugin::loadNextObject ( char const *table )
{

	UplinkAssert ( table );

	LoadData *ld = loads.find ( table, NULL );

	if ( !ld ) {
		TableData *data = tables.find ( table, NULL );
		if ( !data ) return NULL;
		ld = new LoadData ( db, data, true );
		loads.insert ( table, ld );
		UplinkAssert ( ld );
	}

	return getNextData ( ld, false );

}

// Runs the queries of a patch file, from the given version on.
// A line "-5" starts version 5.

size_t sqlite_plugin::patch ( TextReader *file, size_t version )
{

	UplinkAssert ( file );

	size_t reached = 0;

	while ( reached <= version && file->ReadLine () ) {
		if ( file->m_line [0] == '-' )
			reached = atoi ( file->m_line + 1 );
	}

	while ( file->ReadLine () ) {

		char const *line = file->m_line;
		int length = strlen ( line );

		if ( line [0] == '/' && line [1] == '/' ) continue;
		if ( line [0] == '-' ) {
			reached = atoi ( line + 1 );
			continue;
		}
		if ( length < 3 ) continue;

		std::string query ( line, length - 1 );
		if ( query [ length - 2 ] == '\r' ) query.erase ( length - 2 );

		ExecQuery ( db, query.c_str (), false );

	}

	clearTablesData ();
	loadTablesData ();

	return reached;

}
