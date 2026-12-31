/*

  Affairs

	The guard over everything hostile that begins by itself.  One affair at
	a time: a warning, the attack, then quiet weeks.  Whoever wants to do
	something to the player asks here first

  */

#ifndef _included_affairs_h
#define _included_affairs_h

#include <map>
#include <string>
#include <vector>

#include <crisscross/mutex.h>

#include "world/date.h"

class DataFormat;
class Mission;


class Affairs
{

public:

	enum { NOTHING, WARNED, RUNNING, QUIET };
	enum { BLACKLIST, BOUNTY, RACE, TALK, FRAMING, BREAKIN, TRAP, NUM_KINDS };

protected:

	int phase, kind;
	int last;											// The kind before, never twice in a row.  -1 = none yet
	std::string by, agent;
	Date due;											// Of the attack, and while it runs the end at the latest
	Date quiet;											// Until then
	Date nextlook;
	bool explained, warned;								// Uplink has written what can happen from Skilled on, and from Experienced on
	Date opens, opensbreakin;							// None of that before
	std::map <std::string, Date> alone;					// Companies that do nothing until then
	mutable CrissCross::System::Mutex m;				// All this is saved by another thread

protected:

	static void Dirty ();
	static bool DueSoon ();								// A job of the player
	bool Gone () const;									// Nobody is behind it any more
	bool Over () const;									// The attack has nothing left to do
	void Attack ();
	void Withdraw ();									// Whatever the attack has done so far
	void Rest ();										// Quiet time starts
	void Choose ();
	std::vector <std::string> Candidates ( int tier ) const;	// Empty name = the rival
	void WriteWarning () const;
	bool Frame ();										// False = nobody could do it
	bool Visit ();

public:

	Affairs ();
	void Clear ();

	bool rehearsal;										// For tests, always false in the game: everything is possible, nothing is done, and it takes as long as usual

	int Phase () const { return phase; }
	int Kind () const { return kind; }
	bool Active () const { return phase == WARNED || phase == RUNNING; }
	std::string const &By () const { return by; }		// Company, empty = the rival
	std::string const &Agent () const { return agent; }	// Who does it, empty = nobody
	Date const &Due () const { return due; }
	int Chance () const;								// Percent on this day

	static int Switch ();								// Of the options: 0 normal, 1 rare, 2 off
	static bool Unlocked ( int kind );
	static bool Possible ( int kind, std::string const &by );
	void Explain ();									// Each once, as soon as the rating is reached
	bool Announce ( int rating, bool &told, Date &from );	// True = now is the time to write about it
	static int Price ( char const *title );				// In the shop, of the first version
	static bool StoryRuns ();							// A mission of a story is open, or act 4 or 5
	static bool MustWait ( int kind );

	bool Begin ( int kind, std::string const &by );		// False = refused.  Writes the warning
	void End ( char const *result );
	void CallOff ();									// Without harm
	void LeaveAlone ( std::string const &company, int days );
	bool IsLeftAlone ( std::string const &company ) const;
	void Accepted ( Mission *mission ) const;			// By the player: no surprises meanwhile

	// Mail

	static void Write ( std::string const &from, char const *subject, std::string const &body );
	static std::string Friend ( std::string &signature );	// Address of an ally, else of a company that likes the player, else of Uplink

	void Update ();

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;				// Field "affairs"

};


#endif
