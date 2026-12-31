/*

  Surprises

	One mission in six does not go as the employer said: the administrator logs
	in, the file has moved, or the client lied about the security.  Decided when
	the player first connects to the target

  */

#ifndef _included_surprises_h
#define _included_surprises_h

#include "world/date.h"

class Mission;


// Saved with the mission.  Those of old saved games are undecided

#define SURPRISE_UNDECIDED		0
#define SURPRISE_NONE			1							// Or over
#define SURPRISE_ADMIN			2							// Will log in some time after a connection
#define SURPRISE_MOVED			3
#define SURPRISE_LIED			4							// Uplink still has to pay for it
#define SURPRISE_DOUBLE			5							// The address belongs to a fake server, see doubles.h


class Surprises
{

	friend class Doubles;									// Draws its own before the first connection

protected:

	bool watching;
	unsigned long bounceid;									// The connection that is watched
	Date next;												// The administrator does something
	bool loggedin;

	static int forced;

protected:

	static bool Possible ( Mission const *mission );
	static bool CanMove ( Mission const *mission );
	static void Move ( Mission *mission );
	static bool Strengthen ( Mission const *mission );
	static void Decide ( Mission *mission );

	void Watch ();

public:

	Surprises ();

	void PlayerConnects ();
	void Update ();
	static void MissionCompleted ( Mission *mission );

	// For the checks of the test build: the next one that is decided
	static void Force ( int surprise ) { forced = surprise; }
	void Hurry ();

};


#endif
