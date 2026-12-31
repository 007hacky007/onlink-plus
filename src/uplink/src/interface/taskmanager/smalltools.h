/*

  Small tools

	Prototypes that only have to run: Night_Shift keeps the administrator
	away, Long_Ear knows more about the jobs in the list, Deep_Freeze stops
	a trace for a while

  */

#ifndef _included_smalltools_h
#define _included_smalltools_h

#include <string>

#include "interface/taskmanager/paneltask.h"
#include "interface/taskmanager/windowtask.h"

#define DEEPFREEZE_SECONDS 20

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


class DeepFreeze : public PanelTask
{

protected:

	void Start ();

public:

	DeepFreeze ();

	static bool Active ();										// The trace stands still

	void Tick ( int n );

};


#endif
