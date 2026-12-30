/*

  Darwinia

	The digital world on the project server of Darwin Research Associates.
	Its ten islands are the files DarwiniaData0 to DarwiniaData9 there.
	Green and red (infected) Darwinians live and fight on them, and the
	souls of the dead are born again.

  */

#ifndef _included_darwinia_h
#define _included_darwinia_h

#include "app/uplinkobject.h"

#define DARWINIA_NUMISLANDS			10

#define DARWINIA_ISLAND_RECEIVER	6					// Collects the souls
#define DARWINIA_ISLAND_PATTERN		7					// Decides the colour of the reborn
#define DARWINIA_ISLAND_BIOSPHERE	8					// Where they are reborn

#define ISLAND_STATUS_NORMAL		0
#define ISLAND_STATUS_INFECTED		1
#define ISLAND_STATUS_DELETED		2

#define DARWINIAN_GREEN				0
#define DARWINIAN_RED				1

// ============================================================================


class Island : public UplinkObject
{

public:

	int status;
	int incubators;
	int squads;
	int engineers;
	int population [2];							// Green, red

public:

	Island ();
	~Island ();

	void SetStatus     ( int newstatus );
	void SetIncubators ( int newincubators );
	void SetSquads     ( int newsquads );
	void SetEngineers  ( int newengineers );
	void SetGreens     ( int newgreens );
	void SetReds       ( int newreds );

	// Common functions

	void Load ( DataFormat *data );
	DataFormat *Save ( bool &children, bool &removed );

};


// ============================================================================


class Darwinia : public UplinkObject
{

protected:

	Island islands [DARWINIA_NUMISLANDS];
	int souls;									// Waiting to be processed
	int processed;								// Waiting to be reborn
	float infection;							// Part of the reborn that is red
	bool faith;									// Faith was released here
	int lostsouls;								// On deleted islands

public:

	bool deleted;

protected:

	void DestroyDarwinia ();

	void Migrate ( int island );
	void Migrate ( int from, int to, int colour );

public:

	Darwinia ();
	void DirtyIslands ();						// In their order, that is how they are found again
	~Darwinia ();

	void SetStatus ( int island, int newstatus );

	int GetGreenPopulation ( int island );
	int GetRedPopulation   ( int island );
	int GetIncubators      ( int island );
	int GetSquads          ( int island );
	int GetEngineers       ( int island );
	int GetSouls           ();
	int GetProcessedSouls  ();
	int GetStatus          ( int island );
	float GetPatternInfection ();

	void TriggerVirus ();
	void TriggerFaith ();
	void InsertSquad    ( int island );
	void InsertEngineer ( int island );

	// Common functions

	void Deleteme ( bool children );
	void Load ( DataFormat *data );
	DataFormat *Save ( bool &children, bool &removed );
	void Update ();

};


#endif
