/*

  Latency Masker

	Hides a part of the time that a route takes, as long as it runs.
	The class Routes looks for it

  */

#ifndef _included_latencymasker_h
#define _included_latencymasker_h

#include "interface/taskmanager/windowtask.h"


class LatencyMasker : public WindowTask
{

protected:

	void CreateParts ();

public:

	LatencyMasker ();

	void Tick ( int n );

};


#endif
