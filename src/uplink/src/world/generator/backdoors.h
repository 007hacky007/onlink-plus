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
	};

	std::vector <Entry> entries;
	mutable CrissCross::System::Mutex m;			// The list is saved by another thread

protected:

	void Find ( Entry const &entry );

public:

	static bool Possible ( Computer *comp );				// Has user accounts and is not the player's
	bool Has ( char const *ip ) const;

	void Install ( Computer *comp, float version );
	void Noticed ( char const *ip );						// Somebody has seen a hack there and looks closer
	void Update ();

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;

	// For the checks of the test build
	void Hurry ();

};


#endif
