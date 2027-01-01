/*

  Bearing scrambler

	Whoever follows the signal of a dish needs longer, once for each
	connection.  Does nothing for a line through a station

  */

#ifndef _included_bearingscrambler_h
#define _included_bearingscrambler_h

#include "interface/taskmanager/windowtask.h"


class BearingScrambler : public WindowTask
{

protected:

	unsigned long helped;								// The last connection that got more time
	bool any;

protected:

	void CreateParts ();

public:

	BearingScrambler ();

	static int Seconds ( float version );

	void Tick ( int n );

};


#endif
