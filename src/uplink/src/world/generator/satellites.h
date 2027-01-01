/*

  Satellites

	Ten satellites cross the map, and seven places have no cable: whoever
	wants to go there needs one of them overhead.  The line to it comes from
	a rented ground station or from a dish of the player.
	Where they are follows from the date, see orbits.h

  */

#ifndef _included_satellites_h
#define _included_satellites_h

#include <string>
#include <vector>

#include <crisscross/mutex.h>

#include "game/data/satellitedata.h"

#include "world/date.h"
#include "world/generator/orbits.h"

class Company;
class Computer;
class Connection;
class DataFormat;


class Satellites
{

public:

	enum { RELAY, WEATHER, COMMUNICATION, SPY, LANTERN, NUMBERS };					// Kinds of satellites
	enum { PLATFORM, POLAR, SHIP, BUNKER };											// Kinds of places
	enum { TRANSPONDER = 1, CAMERA = 2, ORBIT = 4, POWER = 8, MEMORY = 16, LOG = 32 };	// What can be done in one

	struct Satellite
	{
		std::string ip;
		Orbits::Orbit orbit;														// And how somebody has changed it
		bool found;																	// Was locked once.  Only matters for those that are not listed
		Satellite () : found (false) {}
	};

	struct Place
	{
		int kind;
		std::string ip;
		float x, y;																	// The home of a ship, which moves around it
		bool known;																	// To the player, or to everybody
	};

	struct Rent																		// Or a pass that was only marked for the clock
	{
		int slot, receiver;
		long start, end;
		long alarm;																	// The clock goes back to normal
		bool paid, rung;
	};

protected:

	std::vector <Satellite> satellites;												// NUM_SATELLITES, one for each orbit
	std::vector <std::string> stations;												// Addresses, NUM_STATIONS
	std::vector <Place> places;
	std::vector <Rent> rents;
	mutable CrissCross::System::Mutex m;											// All this is saved by another thread

	// What the SDR_Tuner holds.  Not saved, after loading nothing is connected

	int lockslot, lockreceiver, lockversion;
	bool warned, opening;

protected:

	static void Dirty ();
	void MakeStations ();
	void MakeSatellites ();
	void MakePlaces ();
	void MoveAll ();																// The dots on the map
	bool AddRent ( int receiver, int slot, long when, bool paid );
	void UpdateRents ();
	void UpdateLine ();
	void Cut ( char const *reason );

public:

	Satellites ();

	// What is what

	static int Kind ( int slot );
	static bool Listed ( int slot );												// Everybody may use it, for a rent
	static int Controls ( int slot );												// A sum
	int SlotOf ( char const *ip ) const;											// -1 = is no satellite
	int StationOf ( char const *ip ) const;
	int PlaceOf ( char const *ip ) const;
	bool Any ( char const *ip ) const;												// Nothing that does not know about them may use these
	bool Secret ( char const *ip ) const;											// The player has not found it yet

	Satellite const &Get ( int slot ) const { return satellites [slot]; }
	Place const &GetPlace ( int place ) const { return places [place]; }
	std::string const &Station ( int station ) const { return stations [station]; }
	Computer *Comp ( int slot ) const;
	std::string Name ( int slot ) const;

	// Where and when

	static Orbits::Spot SpotOf ( char const *ip );									// On the map, of anything that does not move
	Orbits::Spot Position ( int slot, long seconds ) const;
	Orbits::Spot PlaceSpot ( int place, long seconds ) const;
	std::vector <Orbits::Pass> Passes ( int slot, Orbits::Spot const &a, Orbits::Spot const &b, float radius, int least, long from, long until ) const;
	static float HoldOf ( int version );											// Radius that the SDR_Tuner v1 to v3 holds
	static double LongestWait ( std::vector <Orbits::Pass> const &passes, long from, long until );		// Hours

	// Who can hear them: a station with a rented pass, or the dish.  The number NUM_STATIONS is the dish

	int DishLevel () const;															// 0 = none, 1 = Tracking Dish, 2 = Phased Array
	Orbits::Spot ReceiverSpot ( int receiver ) const;
	std::string ReceiverName ( int receiver ) const;
	std::vector <int> Receivers () const;
	static int TunerVersion ();														// In the memory of the gateway, 0 = none
	static float BestHold ();														// With that one, or with v1

	// Passes that were rented or marked

	std::vector <Orbits::Pass> Timetable ( int receiver, size_t most ) const;		// For the tuner of the player
	std::vector <int> Reaches ( int receiver, Orbits::Pass const &pass ) const;		// Known places
	bool RentPass ( int station, int slot, long when );								// A second in the pass.  False = no money, not possible
	bool Mark ( int receiver, int slot, long when );
	Rent const *FindRent ( int receiver, int slot, long when ) const;				// Also one that was only marked
	bool Rented ( int receiver, int slot ) const;									// It can be used now.  Always with the dish
	bool PassNow () const;															// Nothing should disturb the player
	long NextStop () const;															// The clock must not jump over it.  0 = nothing

	// The signal

	bool Lock ( int receiver, int slot, int version );								// By the tuner
	void Unlock ();
	int Locked () const { return lockslot; }										// -1 = nothing
	int LockedReceiver () const { return lockreceiver; }
	float Hold () const;															// Radius, of the tuner that runs
	float Speed () const;															// Mq a second that the line carries now
	bool InReach ( int slot, Orbits::Spot const &spot, float radius ) const;

	// The line of the player

	std::string Refuses ( Connection const *connection ) const;						// Empty = it can be opened
	std::string RefusesOnMap ( Connection const *connection, char const *ip ) const;	// To add this one
	int LineSlot () const;															// The satellite that it goes over, -1 = none
	int LinePlace () const;															// Where it ends, -1 = in the satellite
	bool Direct () const;															// From the dish
	int SecondsLeft () const;														// Until it is cut
	bool OpenLink ( char const *ip );												// From the satellite down to a place
	bool CanHopTo ( int slot ) const;
	bool HopTo ( int slot );

	void Ensure ();																	// Makes them, if this world has none
	void Update ();

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;											// Field "satellites"

};

// Pages of these computers, which are not saved

void GenerateSatelliteScreens ( Computer *comp );
void GenerateStationScreens ( Computer *comp );
void GeneratePlaceScreens ( Computer *comp );

Satellites &TheSatellites ();


#endif
