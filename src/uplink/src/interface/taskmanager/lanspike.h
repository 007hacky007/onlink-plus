
/*

	Puts a spike into the main server of a local network

	*/

#ifndef included_lanspike_h
#define included_lanspike_h

// ============================================================================

#include "interface/taskmanager/uplinktask.h"

#define LANSPIKE_WAITING		0
#define LANSPIKE_EMBEDDING		1
#define LANSPIKE_FAILED			2
#define LANSPIKE_LOADED			3

class LanComputer;

// ============================================================================


class LanSpike : public UplinkTask
{

protected:

	LanComputer *comp;							// The local network
	int systemIndex;							// Which of its systems


public:

	LanSpike ();
	~LanSpike ();

	void SetTarget ( UplinkObject *uo, char const *uos, int uoi );

	// Its window

	bool IsInterfaceVisible ();								// Looks for its border
	void CreateInterface ();								// Does nothing if it is there
	void ShowInterface ();									// In front of the others, made if needed
	void MoveTo ( int x, int y, int time_ms );				// Top left corner
	void RemoveInterface ();								// The task goes on without it

	// Its work

	void Tick ( int n );

};


#endif

