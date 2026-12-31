/*

  Relations

	What companies think of the player, and of each other.  Each ordinary
	company has two partners and two rivals.  It learns of the player only
	by finished traces and by logs that still lead home

  */

#ifndef _included_relations_h
#define _included_relations_h

#include <map>
#include <set>
#include <string>
#include <vector>

#include <crisscross/mutex.h>

#include "world/date.h"

class Company;
class Computer;
class DataFormat;
class Mission;


#define FEUD_DAYS 60									// That a company believes the name in a log


class Relations
{

public:

	enum { HOSTILE, DISTRUSTS, NEUTRAL, FRIENDLY, TRUSTS };
	enum { STRIKE_BLACKLIST, STRIKE_BOUNTY };

	struct Blacklist {
		Date ends;
		std::vector <std::string> names;			// Who does not hire the player
	};

protected:

	Date nextdecay;
	std::map <std::string, Date> found;				// Companies that have found the player, and when
	std::set <std::string> known;					// "A;B": rivals that the player has heard of, both in the order of the alphabet
	std::map <std::string, std::string> reasons;	// Why a company is angry: "in", "failed", or "partner" and a name
	std::map <std::string, Date> struck;			// When a company did something last
	std::map <std::string, Blacklist> blacklists;	// By the company that made it
	std::map <std::string, Date> feuds;				// Pairs who are rivals only for a time, and until when
	mutable CrissCross::System::Mutex m;			// All this is saved by another thread

protected:

	static bool Counts ( Mission const *mission );	// Neither a fine nor part of a story
	static std::vector <std::string> Existing ( std::string const &names );
	void Remember ( Company const *company, std::string const &reason );
	std::vector <Company *> Angry ( Date const &when ) const;	// Who may do something on that day
	void CheckBlacklists ();
	static void ChangeAll ( std::vector <std::string> const &names, int amount );

public:

	Relations ();

	static bool Ordinary ( Company const *company );						// Can have partners and rivals
	static void Draw ();													// For every ordinary company without them

	static std::vector <std::string> Partners ( Company const *company );	// Only those that still exist
	static std::vector <std::string> Rivals ( Company const *company );

	static bool Knows ( std::string const &company, std::string const &rival );	// The player knows that they are rivals
	static void Learn ( std::string const &company, std::string const &rival );

	static void Feud ( std::string const &a, std::string const &b, int days );	// Rivals for so long, and no partners meanwhile
	static void Blame ( Computer *comp, std::string const &company );	// Somebody else was there, as they believe

	static int Level ( Company const *company );
	static int Character ( Company const *company );						// -1 ruthless, 1 honourable
	static char const *Word ( int level );
	static void Change ( Company *company, int amount );

	static void Done ( Mission const *mission );
	static void ContractDone ( Company *employer );
	static void Failed ( Mission const *mission );
	static void Discovered ( Computer const *comp );						// Once a day for each company

	// Striking back

	bool Blacklisted ( Company const *company ) const;
	static std::string ListName ();											// Of the file
	bool CanStrike ( Company const *company ) const;						// Tomorrow: hostile, and the last time is long enough ago
	void Warn ( Company *company, int kind ) const;						// The mail about tomorrow
	void Strike ( Company *company, int kind );
	void RemoveBlacklist ( std::string const &name );
	std::string Striker () const;											// Who is about to do something, empty = nobody
	std::map <std::string, Date> const &Strikes () const { return struck; }
	std::map <std::string, Blacklist> const &Blacklists () const { return blacklists; }

	// Jobs

	static Company *Client ();												// Who orders the next one
	static Computer *Target ( int TYPE, Company const *employer, int maxsize = -1, int minsize = -1 );	// Of a rival, or any other
	static int Bonus ( Company const *client );								// Percent
	static void Pay ( Mission *mission, int percent );						// So much more, also in its text. Never above BONUS_MAX in all
	static char const *Refuses ( Company const *client );					// What the client says, NULL when they take the player
	static char const *ClientLine ( Mission const *mission );				// How the client stands to the player, NULL for neutral
	static void Accepted ( Mission const *mission );

	void Update ();

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;

};


#endif
