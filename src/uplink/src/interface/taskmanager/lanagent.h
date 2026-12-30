
/*

	Loads the session key of another agent from the memory of the gateway

	*/

#ifndef included_lanagent_h
#define included_lanagent_h

// ============================================================================

#include "interface/taskmanager/uplinktask.h"

#define LANAGENT_WAITING		0
#define LANAGENT_LOADING		1
#define LANAGENT_LOADED			2

class DataBank;

// ============================================================================


class LanAgent : public UplinkTask
{

protected:

	DataBank *source;							// Where the key was clicked
	int index;									// Its place there


public:

	LanAgent ();
	~LanAgent ();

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

