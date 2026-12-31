/*

  Rival

	One agent of the world who knows the player.  They take jobs of the
	list, leave notes on servers, and are an enemy, a competitor or an ally.
	Nothing else in the game finds them: they are no target for others

  */

#ifndef _included_rival_h
#define _included_rival_h

#include <string>
#include <vector>

#include <crisscross/mutex.h>

#include "world/date.h"

class Agent;
class Computer;
class DataFormat;
class Message;
class Mission;

#define RIVAL_MINRATING 4								// Confident
#define RIVAL_JOB_DAYS 5								// One job in about so many days
#define RIVAL_JOB_AGE 7								// Days that a job has been in the list, as for the other agents
#define RIVAL_RATING_DAYS 5							// For one step towards the rating of the player
#define RIVAL_NOTE_CHANCE 10							// Percent of the servers that the player has to visit
#define RIVAL_NOTES 5									// So many lie around at once
#define RIVAL_JAIL_DAYS 30
#define RIVAL_NEW_DAYS 60								// Until there is somebody new
#define RIVAL_ASK_JAIL_DAYS 40						// After their first mail
#define RIVAL_ASK_LOG_DAYS 90
#define RIVAL_LOG_DAYS 10								// That they wait for the log to disappear
#define RIVAL_HELPED 40
#define RIVAL_HARMED -60
#define RIVAL_ENEMY -40								// From here on
#define RIVAL_ALLY 40


class Rival
{

public:

	enum { NONE, ACTIVE, INJAIL, GONE };
	enum { ENEMY, COMPETITOR, ALLY };

protected:

	std::string name;									// Empty = there is none
	int state;
	int attitude;										// -100 to 100
	int arrests;										// By the player
	Date since;											// First mail
	Date until;											// End of the jail, or somebody new appears
	Date nextjob, taken, nextrating;
	bool jobtaken;										// One waits in the list to be removed
	bool instead;										// The next other agent takes no job
	bool askedjail, askedlog;							// Each once
	std::string logip;									// Where the log lies that they want to be deleted
	Date loguntil;
	int replies;
	std::vector <std::string> notes;					// Computers, the oldest first
	mutable CrissCross::System::Mutex m;				// All this is saved by another thread

protected:

	void Dirty () const;
	void Appear ();
	void Write ( char const *subject, std::string const &body ) const;
	void CheckRating ();
	void CheckJobs ();
	void CheckJail ();
	void CheckRequests ();
	void CheckLog ();
	bool LogStands () const;

public:

	Rival ();

	Agent *Get () const;								// NULL when there is none
	int State () const { return state; }
	int Attitude () const;								// ENEMY, COMPETITOR or ALLY
	int Points () const { return attitude; }
	std::string Handle () const;
	std::string Address () const;						// For mail

	void Change ( int amount );
	void Arrested ( bool byplayer );					// From ArrestEvent

	Mission *TakeJob ();								// NULL when nothing suits them
	static std::string TakenBy ( Mission const *mission );	// What Uplink says about it, empty = still free
	bool Instead ();									// True once after each of their jobs
	void Accepted ( Mission const *mission );			// By the player: a note may lie there
	void PlaceNote ( Computer *comp );
	void AskForJail ();
	bool AskForLog ();
	bool PlayerWrites ( Message *message );				// True when it was for them

	void Update ();

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;

};


#endif
