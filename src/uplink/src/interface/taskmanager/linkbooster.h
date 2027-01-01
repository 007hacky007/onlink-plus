/*

  Link booster

	The line over a satellite is faster while this runs

  */

#ifndef _included_linkbooster_h
#define _included_linkbooster_h

#include "interface/taskmanager/windowtask.h"


class LinkBooster : public WindowTask
{

protected:

	void CreateParts ();

public:

	LinkBooster ();

	static float Factor ();								// Of the best one that runs, 1 = none

	void Tick ( int n );

};


#endif
