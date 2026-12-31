/*

  Small tools

	Prototypes that only have to run: Night_Shift keeps the administrator
	away, Long_Ear knows more about the jobs in the list

  */

#ifndef _included_smalltools_h
#define _included_smalltools_h

#include <string>

#include "interface/taskmanager/windowtask.h"

class Mission;


class NightShift : public WindowTask
{

protected:

	void CreateParts ();

public:

	NightShift ();

	static bool Runs ();

	void Tick ( int n );

};


class LongEar : public WindowTask
{

protected:

	void CreateParts ();

public:

	LongEar ();

	static bool Runs ();
	static std::string Report ( Mission const *mission );		// Client and target, and what both think of the player

};


#endif
