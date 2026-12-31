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
#define RIVAL_ENEMY_DAYS 20							// Between two things that an enemy does
#define RIVAL_TIP_DAYS 10								// Between two tips of an ally
#define RIVAL_TALK 10									// So much less a company thinks of the player
#define RIVAL_RACE_WON 5
#define RACE_CHANCE 10									// Percent of the jobs that allow it
#define RACE_HOURS_LEAST 48
#define RACE_HOURS_MOST 72
#define RACE_FORCED_DAYS 14							// Between two that the player cannot refuse
#define BONUS_RACE 20									// Percent of the payment
#define BONUS_TIP 15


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
	std::string forcedby;								// Who has ordered a race that cannot be refused: a company, or they themselves. Empty = nobody
	Date lastforced;
	Date olddue;										// Of the job that is a race now
	int mood;											// The attitude that nextdeed belongs to
	Date nextdeed;										// Of an enemy or an ally
	int tips;
	std::vector <std::string> notes;					// Computers, the oldest first
	mutable CrissCross::System::Mutex m;				// All this is saved by another thread

protected:

	void Dirty () const;
	void Appear ();
	void Write ( char const *subject, std::string const &body ) const;
	void LeaveHome () const;
	void CheckRating ();
	void CheckJobs ();
	void CheckJail ();
	void RemoveFreeJobs () const;						// To let them out of jail
	void CheckRequests ();
	void CheckLog ();
	bool LogStands () const;
	void MaybeNote ( Mission const *mission );
	void MaybeRace ( Mission *mission );
	Mission *Race ( int race ) const;					// Of the player, or NULL
	bool CanForce () const;							// The last one was long enough ago
	void Deed ();										// What an ally does now and then
	void Talk ();
	bool Tip ();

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
	void Accepted ( Mission *mission );				// By the player: a note may lie there, and it may become a race
	static bool CanRace ( Mission const *mission );
	static int Extra ( Mission const *mission );		// Credits for the winner
	void Offer ( Mission *mission );					// Can be ignored
	void Start ( Mission *mission );
	void Visited ( std::string const &ip );			// By the player: nobody bets on work that is done
	void Lost ( Mission *mission );
	void Completed ( Mission const *mission );		// By the player
	bool Racing () const;
	void EndBet ();										// An offer that nobody has answered yet
	bool TakesBounty () const;
	bool Forcing () const { return !forcedby.empty (); }
	void StopRace ();									// Of somebody who pays, or their own: as if nobody had asked for it
	bool CanAct ( int kind ) const;					// Affairs::RACE or TALK, as an enemy
	void Act ( int kind );
	void Bounty ( Company const *company );			// The next possible job is a race
	void PlaceNote ( Computer *comp );
	void AskForJail ();
	bool AskForLog ();
	bool PlayerWrites ( Message *message );				// True when it was for them

	void Update ();

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;

};


#endif
