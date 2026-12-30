// The values of one saved object

#include <stdio.h>
#include <stdlib.h>

#include <crisscross/string_utils.h>

#include "lib/synchronizer/dataformat.h"


static char const types [][5] = { "INT", "TEXT", "REAL" };


DataFormat::DataFormat ()
{
	name = NULL;
	id = 0;
	hasid = false;
}

DataFormat::DataFormat ( char const *newname )
{
	name = cc_newstr ( newname );
	id = 0;
	hasid = false;
}

DataFormat::DataFormat ( char const *newname, long newid )
{
	name = cc_newstr ( newname );
	id = newid;
	hasid = true;
}

DataFormat::~DataFormat ()
{
	delete [] name;

	DArray <Content *> *all = contents.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i )
		if ( all->valid ( i ) )
			delete all->get ( i );
	delete all;

	contents.empty ();
}

void DataFormat::setName ( char const *newname )
{
	delete [] name;
	name = cc_newstr ( newname );
}

char const *DataFormat::getName () const
{
	return name;
}

void DataFormat::setID ( long newid )
{
	id = newid;
	hasid = true;
}

long DataFormat::getID ()
{
	return id;
}

char const *DataFormat::getData ( char const *key ) const
{
	Content *content = contents.find ( key, NULL );
	return content ? content->value : NULL;
}

int DataFormat::getInt ( char const *key ) const
{
	char const *value = getData ( key );
	return value ? atoi ( value ) : 0;
}

double DataFormat::getReal ( char const *key ) const
{
	char const *value = getData ( key );
	return value ? atof ( value ) : 0.0;
}

char const *DataFormat::getDataType ( char const *key ) const
{
	Content *content = contents.find ( key, NULL );
	return content ? content->type : NULL;
}

DArray <char const *> *DataFormat::getDataKeys () const
{
	return contents.ConvertIndexToDArray ();
}

void DataFormat::insert ( char const *key, char const *value, inttypes type )
{
	Content *content = contents.find ( key, NULL );

	if ( content ) {
		delete [] content->value;
		content->value = cc_newstr ( value );
	}
	else {
		char *copy = cc_newstr ( value );
		contents.insert ( key, new Content ( copy, types [type] ) );
	}
}

void DataFormat::insert ( char const *key, int value )
{
	char text [12];
	snprintf ( text, sizeof ( text ), "%d", value );
	insert ( key, text, TYPE_INTEGER );
}

void DataFormat::insert ( char const *key, unsigned long value )
{
	char text [12];
	snprintf ( text, sizeof ( text ), "%lu", value );
	insert ( key, text, TYPE_INTEGER );
}

#ifdef _WIN64
void DataFormat::insert ( char const *key, unsigned long long value )
{
	insert ( key, (unsigned long) value );
}

#endif
void DataFormat::insert ( char const *key, bool value )
{
	char text [2];
	snprintf ( text, sizeof ( text ), value ? "1" : "0" );
	insert ( key, text, TYPE_INTEGER );
}

void DataFormat::insert ( char const *key, double value )
{
	char text [330];					// The longest number has 309 digits before the point
	snprintf ( text, sizeof ( text ), "%f", value );
	insert ( key, text, TYPE_REAL );
}

void DataFormat::insert ( char const *key, float value )
{
	char text [330];					// The longest number has 309 digits before the point
	snprintf ( text, sizeof ( text ), "%f", value );
	insert ( key, text, TYPE_REAL );
}

void DataFormat::insert ( char const *key, long value )
{
	char text [24];
	snprintf ( text, sizeof ( text ), "%ld", value );
	insert ( key, text, TYPE_INTEGER );
}
