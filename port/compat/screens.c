/*	The list of screens that the game gets from X11 and frees again without a look at it.
	There is no X11 here, so the list is empty.	*/

#include "hardware/thardware.h"

TScreens *TScreensGetInf ( void )
{
	return 0;
}

void TScreensFree ( TScreens *context )
{
	(void) context;
}
