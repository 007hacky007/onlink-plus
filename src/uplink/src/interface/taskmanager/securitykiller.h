
/*

	Switches all systems of one kind off, whatever their version is

	*/

#ifndef included_securitykiller_h
#define included_securitykiller_h

// ============================================================================

#include <time.h>

#include "interface/taskmanager/uplinktask.h"

#include "world/vlocation.h"

// ============================================================================


class SecurityKiller : public UplinkTask
{

protected:

	char ip [SIZE_VLOCATION_IP];				// The computer it was started on
	int timersync;							// The result stays until then
	int TYPE;									// Security system type

	static void GoClick ( EclButton *button );

public:

	SecurityKiller ( int newTYPE );
	~SecurityKiller ();

	void Tick ( int n );

	void CreateInterface ();
	void RemoveInterface ();
	void ShowInterface ();

	bool IsInterfaceVisible ();

};


#endif

