
/*

  Trace Jammer

	Holds up a trace for some seconds.  Works only once on every connection,
	because the tracing system learns to ignore it

  */

#ifndef _included_tracejammer_h
#define _included_tracejammer_h

#include "world/date.h"

#include "interface/taskmanager/paneltask.h"


class TraceJammer : public PanelTask
{

protected:

	bool jamming;
	unsigned long bounceid;						// The connection it works on
	int seconds;								// How long
	Date until;

protected:

	void Start ();

public:

	TraceJammer ();

	void Tick ( int n );

	static int Seconds ( float version );

};


#endif
