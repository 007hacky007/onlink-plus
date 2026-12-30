/*

  Ping

	Shows the time of every link of the route, in its window and on the
	large world map

  */

#ifndef _included_ping_h
#define _included_ping_h

#include "interface/taskmanager/windowtask.h"


class Ping : public WindowTask
{

protected:

	void CreateParts ();
	static void LinksDraw ( EclButton *button, bool highlighted, bool clicked );

public:

	Ping ();

	void Tick ( int n );

};


#endif
