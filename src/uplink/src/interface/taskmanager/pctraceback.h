/*

  PC TraceBack

	Follows whoever is connected to the player's gateway back to their own
	computer.  Comes by itself.  See world/generator/breakin.h

  */

#ifndef _included_pctraceback_h
#define _included_pctraceback_h

#include "interface/taskmanager/windowtask.h"


class PcTraceBack : public WindowTask
{

protected:

	void CreateParts ();

public:

	PcTraceBack ();

	void Tick ( int n );

};


#endif
