/*

  Satellite jobs

	Six kinds of missions that need one overhead.  They have no tier, so
	the other kinds keep their chances.  Nobody but the player takes them

  */

#ifndef _included_satellitejobs_h
#define _included_satellitejobs_h

#include <string>
#include <vector>

class Company;
class Message;
class Mission;
class Person;


// completionA: address of the satellite or the place, B: title of the file or address of the place, C: kind,
// D: when it was accepted, for a false file its size, for a pass "middle start end",
// E: for a pass its number, and a "b" behind it when it has seen nothing in the middle

class SatelliteJobs
{

public:

	enum { LISTEN, PICTURE, FETCH, FALSIFY, LOOKAWAY, BURN, NUM_KINDS };

protected:

	static int Kind ( Mission const *mission );								// -1 = another one
	static std::vector <int> Targets ( Company const *employer, int kind );	// Satellites or places where enough passes come
	static int MostPasses ( int kind, int slot, int place, int days );		// Good ones, from the best station
	static bool Open ( int kind, char const *ip );							// There is such a job, offered or accepted.  NULL = any
	static bool Spare ( int slot );											// Enough would be left without it
	static void Explain ( Mission const *mission );
	static void Offer ();													// One more in the list
	static void KeepOne ();
	static void NamePass ( Mission *mission, int hours, int latest );		// For looking away
	static std::string PassText ( Mission const *mission );
	static void SendFalseFile ( Mission const *mission );
	static void Mail ( Mission const *mission, char const *subject, std::string const &body );
	static void Pay ( Mission *mission );									// Without a report.  It is off the list then
	static void CheckPasses ();
	static void Tidy ();													// Files of old jobs do not stay forever

public:

	static int Draw ( int rating );											// A kind, -1 = none yet
	static Mission *Generate ( Company *employer, int kind );				// NULL = not possible
	static void MaybeGenerate ();											// With every other new mission
	static int Offered ();
	static int Accepted ();													// That the player still has to do

	static void Accepted ( Mission *mission );
	static bool IsComplete ( Mission *mission, Person *person, Message *message );

	static bool Needs ( Mission const *mission, int slot );					// It must not disappear
	static void Gone ( std::string const &ip );								// This satellite has burned up
	static void Noticed ( std::string const &ip );							// And its operator has turned everything back
	static long NextStop ();												// The clock must not jump over it, 0 = nothing
	static void Introduce ();												// The mail of Uplink, once
	static void Update ();
	static void Daily ();													// Some times a day

};


#endif
