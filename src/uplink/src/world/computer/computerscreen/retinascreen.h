
/*

	Class RetinaScreen

	A computer screen which wants to see an eye.
	Whose eye that is, world/generator/retina.h knows

	*/

#ifndef _included_retinascreen_h
#define _included_retinascreen_h

#include "world/computer/computerscreen/computerscreen.h"


class RetinaScreen : public ComputerScreen
{

public:

	// Common functions

	int  GetOBJECTID () const;

};


#endif
