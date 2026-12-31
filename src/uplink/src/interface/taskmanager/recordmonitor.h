/*

  Record Monitor

	Leaves a watcher in the criminal database that tells the player
	when somebody changes their record.  See world/generator/framing.h

  */

#ifndef _included_recordmonitor_h
#define _included_recordmonitor_h

#include "interface/taskmanager/paneltask.h"


class RecordMonitor : public PanelTask
{

protected:

	bool installing;
	unsigned long bounceid;						// The connection it works on
	float ticksdone;

protected:

	void Start ();
	void Stop ( char const *text );
	char const *Problem ();						// NULL if it can go on

public:

	RecordMonitor ();

	void Tick ( int n );

};


#endif
