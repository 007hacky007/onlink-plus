
/*

  VSEC Crack

	Opens a VSEC lock of any version, as the VDPIN Crack does with a VDPIN

  */

#ifndef _included_vseccrack_h
#define _included_vseccrack_h

#include <time.h>

#include "world/vlocation.h"

#include "interface/taskmanager/paneltask.h"

class VsecScreenInterface;


class VsecCrack : public PanelTask
{

protected:

	enum { WAITING, ANALYSING, CRACKING, FINISHED };

	int stage;
	char ip [SIZE_VLOCATION_IP];				// Of the computer that it works on
	time_t removetime;							// When to close after the work

protected:

	static VsecScreenInterface *GetLock ();		// NULL when no VSEC is on the screen

	void Stop ( char const *text );				// Ready for another try

	void Start ();

public:

	VsecCrack ();
	~VsecCrack ();

	void Tick ( int n );

};


#endif
