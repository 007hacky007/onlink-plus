
/*

	Denial

	Lets all the player's bots call one computer until it breaks down.
	A bot is a computer with the program of the first bit of iTSR.

	*/

#ifndef included_denial_h
#define included_denial_h

// ============================================================================

#include <time.h>

#include "interface/taskmanager/uplinktask.h"

#define DENIAL_STATUS_WAITING		0
#define DENIAL_STATUS_STARTED		1
#define DENIAL_STATUS_SHOWING		2			// The result, for five seconds

// ============================================================================


class Denial : public UplinkTask
{

protected:

	time_t shown;								// When the result appeared
	char clients [64];							// The text about the bots, as it is on the screen

	static void MainBoxDraw ( EclButton *button, bool highlighted, bool clicked );
	static void GoClick ( EclButton *button );

public:

	Denial ();
	~Denial ();

	// Its window

	bool IsInterfaceVisible ();								// Looks for one of its buttons
	void CreateInterface ();								// Does nothing if it is there
	void ShowInterface ();									// In front of the others, made if needed
	void MoveTo ( int x, int y, int time_ms );				// Top left corner
	void RemoveInterface ();								// The task goes on without it

	// Its work

	void Tick ( int n );

};


#endif

