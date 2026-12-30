
#ifndef _included_vdpinscreen_h
#define _included_vdpinscreen_h

#include "world/computer/computerscreen/computerscreen.h"


class Computer;


class VdpinScreen : public ComputerScreen			// Asks for the number puzzle to be solved
{

public:

	int difficulty;

public:

	VdpinScreen ();
	virtual ~VdpinScreen ();

	void SetDifficulty ( int newdifficulty );

	// Common functions

	int GetOBJECTID () const;

};


#endif

