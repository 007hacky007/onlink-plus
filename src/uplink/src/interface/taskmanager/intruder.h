/*

  Intruder

	Comes by itself while somebody is connected to the player's gateway,
	and goes with them.  See world/generator/breakin.h

  */

#ifndef _included_intruder_h
#define _included_intruder_h

#include "interface/taskmanager/windowtask.h"


class Intruder : public WindowTask
{

protected:

	void CreateParts ();

	static void CutClick ( EclButton *button );

public:

	Intruder ();

	void Tick ( int n );

};


#endif
