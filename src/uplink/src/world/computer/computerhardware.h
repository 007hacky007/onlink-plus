
#ifndef _included_computerhardware_h
#define _included_computerhardware_h


#include "app/uplinkobject.h"

#include "world/date.h"


class Hardware : public UplinkObject			// One piece of hardware in a gateway
{

public:

	char name [64];
	Date nextdecrement;							// When it loses durability again

	int value;									// Speed, size, ... depends on the type
	int cost;
	int durability;								// 100 = new, 0 = broken

	bool defective;								// Some are, right from the start
	bool fucked;

	int TYPE;

public:

	Hardware ();
	Hardware ( char const *newname );			// Looks the rest up in the data

	void setName ( char const *newname );
	char const *getName () const;

	int GetMeanValue  () const;					// Its value, less when it is worn
	int GetRepairCost () const;

	void Wear ( int );
	void RepairItem ();

	// Common functions

	void Load ( DataFormat *data );
	DataFormat *Save ( bool &children, bool &removed );
	void Update ();
	int  GetOBJECTID () const;

};


#endif

