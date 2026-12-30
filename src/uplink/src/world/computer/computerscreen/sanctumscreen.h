/*

  Sanctum screen object

	Data source for the login to a sanctum

  */


#ifndef _included_sanctumscreen_h
#define _included_sanctumscreen_h

#include "world/computer/computerscreen/computerscreen.h"


class SanctumScreen : public ComputerScreen
{

public:

	int difficulty;

public:

	SanctumScreen ();
	~SanctumScreen ();

	void SetDifficulty ( int newdifficulty );

	int GetOBJECTID () const;

};


#endif
