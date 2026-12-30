/*

  Backdoor

	Adds an account to a computer where the player is logged in as administrator

  */

#ifndef _included_backdoor_h
#define _included_backdoor_h

#include "interface/taskmanager/paneltask.h"


class BackdoorTask : public PanelTask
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

	BackdoorTask ();

	void Tick ( int n );

};


#endif
