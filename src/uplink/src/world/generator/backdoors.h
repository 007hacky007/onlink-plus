/*

  Backdoors

	The accounts that the player has left on other computers.  An administrator
	finds each of them after some days, and reads the logs

  */

#ifndef _included_backdoors_h
#define _included_backdoors_h

#include <string>
#include <vector>

#include <crisscross/mutex.h>

#include "world/date.h"

class Computer;
class DataFormat;


class Backdoors
{

protected:

	struct Entry
	{
		std::string ip;
		std::string name;						// Of the account
		Date found;								// When the administrator sees it
		Date since;
		unsigned long visit;					// Number of the connection that has made it
	};

	std::vector <Entry> entries;
	mutable CrissCross::System::Mutex m;			// The list is saved by another thread

protected:

	void Find ( Entry const &entry );

public:

	static bool Possible ( Computer *comp );				// Has user accounts and is not the player's
	bool Has ( char const *ip ) const;
	size_t Count () const;
	bool Get ( size_t index, std::string &ip, Date &since ) const;

	void Install ( Computer *comp, float version );
	void Forget ( char const *ip );							// The computer does not exist any more
	void Noticed ( char const *ip, unsigned long visit = (unsigned long) -1 );	// Somebody has seen a hack there and looks closer.  Only later ones than that count
	void Update ();

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;

	// For the checks of the test build
	void Hurry ();

};


#endif
