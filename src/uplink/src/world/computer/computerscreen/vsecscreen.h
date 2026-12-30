
#ifndef _included_vsecscreen_h
#define _included_vsecscreen_h

#include "world/computer/computerscreen/computerscreen.h"


class Computer;


class VsecScreen : public ComputerScreen			// Asks for the light puzzle to be solved
{

public:

	int difficulty;
	int type;

public:

	VsecScreen ();
	virtual ~VsecScreen ();

	void SetDifficulty ( int newdifficulty, int newtype );

	// Common functions

	int GetOBJECTID () const;

};


#endif

