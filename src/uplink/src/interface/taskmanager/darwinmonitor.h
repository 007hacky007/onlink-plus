
/*

	Darwin Monitor

	Shows what happens on the islands of Darwinia, the world inside the
	computer of the Darwin Research Associates. From version 2 on it can
	also send help to them.

	*/

#ifndef included_darwinmonitor_h
#define included_darwinmonitor_h

// ============================================================================

#include "interface/taskmanager/uplinktask.h"

// ============================================================================


class DarwinMonitor : public UplinkTask
{

protected:

	static int selectedIndex;					// The island that gets the help

	static void DarwinMonitorDraw ( EclButton *button, bool highlighted, bool clicked );

	static void LeftClick ( EclButton *button );
	static void RightClick ( EclButton *button );
	static void SquadClick ( EclButton *button );
	static void EngineerClick ( EclButton *button );

public:

	DarwinMonitor ();
	~DarwinMonitor ();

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

