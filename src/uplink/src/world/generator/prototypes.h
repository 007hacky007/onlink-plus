/*

  Prototypes

	Six programs that no shop sells.  One of them is on the computer of the
	rival, the others are with companies, at most two in the world at once.
	Each exists only once: what the player has is gone everywhere else

  */

#ifndef _included_prototypes_h
#define _included_prototypes_h

#include <map>
#include <string>

#include <crisscross/mutex.h>

#include "world/date.h"

class Company;
class Computer;
class DataFormat;

#define PROTOTYPES_AT_ONCE 2
#define SKELETONKEY_USES 3
#define PROTOTYPE_AGAIN_DAYS 60						// Until a lost one is somewhere again
#define PROTOTYPE_TELL_CHANCE 25						// Percent of the jobs for a company that trusts the player


struct Prototype
{
	char const *title;
	int size;
	int softwareTYPE;
	int minrating;
};


class Prototypes
{

protected:

	struct Place
	{
		std::string ip;									// Empty = nowhere
		bool owned;										// By the player
		Date again;										// Not before that
		Place () { owned = false; }
	};

	std::map <std::string, Place> places;				// By title
	std::string rivalhad;								// This one has had theirs
	int keyuses;										// Of the Skeleton_Key that there is now
	int keymade;										// So many there were.  It is the version of the newest, and only this one opens anything
	Date next;
	mutable CrissCross::System::Mutex m;				// All this is saved by another thread

protected:

	Computer *Home ( Prototype const &prototype ) const;	// A company that fits and has none yet, or NULL
	bool Put ( Prototype const &prototype, Computer *comp );

public:

	Prototypes ();

	static int Count ();
	static Prototype const &Get ( int index );
	static Prototype const *Get ( char const *title );	// NULL if it is none
	static int Encryption ( Prototype const &prototype );

	static bool Owned ( char const *title );			// It is in the memory of the player
	std::string Where ( char const *title ) const;		// Address, or empty
	bool Hint ( std::string &title, std::string &company, bool places = false ) const;	// Of one that lies with a company, or also in a known place without a cable, then its name
	void Tell ( Company const *company ) const;		// They trust the player, and write

	int KeyUsesLeft () const { return SKELETONKEY_USES - keyuses; }		// All copies share them
	bool KeyIsBroken ( float version ) const;			// Also when it is a copy of an older one
	void UseKey ();										// The last time breaks it

	void Look ();										// Where everything is, once a day
	void Update ();

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;

};


#endif
