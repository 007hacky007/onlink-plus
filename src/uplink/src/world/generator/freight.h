
/*

  Freight

	The International Freight Database and its consignments.  Everybody can
	look them up, and change them after the login, but only until they depart

  */

#ifndef _included_freight_h
#define _included_freight_h

#include "world/date.h"

class Computer;
class FreightRecord;

#define COMPUTERNAME_FREIGHTDATABASE		"International Freight Database"

#define NUM_CONSIGNMENTS					40				// That wait for their departure


class Freight
{

public:

	static void Ensure ();									// Makes the database, if the world has none
	static void Update ();									// Old ones leave the list, and new ones come

	static FreightRecord *Find ( char const *number );
	static bool Departed ( char const *number );			// Or not there any more
	static bool Change ( char const *number, char const *field, char const *value );

	static FreightRecord *Add ();							// A new one
	static char const *RandomGoods ();
	static char const *RandomCity ();

};

void generateFreightDatabaseScreens ( Computer *comp );

// A computer of the government that is on every list, with an administrator and without locks or screens

Computer *CreatePublicDatabase ( char const *name, char const *wantedip, int tracespeed );


#endif
