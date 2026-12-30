
/*

	Class TokenScreen

	A computer screen which wants the next code of a token.
	The codes are those of world/generator/tokens.h

	*/

#ifndef _included_tokenscreen_h
#define _included_tokenscreen_h

#include "world/computer/computerscreen/computerscreen.h"


class TokenScreen : public ComputerScreen
{

public:

	// Common functions

	int  GetOBJECTID () const;

};


#endif
