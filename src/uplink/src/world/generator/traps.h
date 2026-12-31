/*

  Traps

	A job that nobody has ordered.  An enemy has made up the client, and the
	target is one of their fake servers.  It never pays, giving it back costs
	nothing, and whoever gets in and out unseen has the order for the trap

  */

#ifndef _included_traps_h
#define _included_traps_h

#include <string>

#include <crisscross/mutex.h>

#include "world/date.h"

class Computer;
class DataFormat;
class Mission;


class Traps
{

protected:

	enum { NOTHING, OFFERED, TAKEN, LEFT };					// Left = the job is gone, the server is still there

	int state;
	std::string ip, enemy;									// Of the server
	Date until;												// In the list, then on the server
	bool caught;											// It happens once
	bool harmless;											// They have given up
	mutable CrissCross::System::Mutex m;					// All this is saved by another thread

protected:

	static void Dirty ();
	static int Offered ();									// Index in the list, -1 = none
	static int Taken ();									// Index in the jobs of the player, -1 = none
	void Close ();											// The server goes as well

public:

	Traps ();

	static bool Is ( Mission const *mission );
	bool Possible () const { return state == NOTHING; }
	static bool Open ();									// Somebody could still walk into it

	Mission *Make ( std::string const &enemy );				// Puts it into the list.  NULL = not possible now
	void Caught ( Computer const *comp );
	void Withdraw ();										// Without harm

	void Update ();

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;					// Field "traps"

};


#endif
