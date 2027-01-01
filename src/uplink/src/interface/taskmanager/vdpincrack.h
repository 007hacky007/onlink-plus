
/*

  VDPIN Crack

	Tries lights of a VDPIN lock until all of them are out

  */

#ifndef _included_vdpincrack_h
#define _included_vdpincrack_h

#include "world/vlocation.h"

#include "interface/taskmanager/uplinktask.h"

class VdpinScreenInterface;


class VdpinCrack : public UplinkTask
{

protected:

	char *target;								// Neither of these two is used
	int targetlevel;

	int finishtime;								// Only written
	char ip [SIZE_VLOCATION_IP];				// Of the computer that it works on
	time_t removetime;							// When to close after the work

protected:

	static void GoClick ( EclButton *button );

	static VdpinScreenInterface *GetLock ();	// NULL when no VDPIN is on the screen

	void Stop ( char const *text );				// Ready for another try

public:

	VdpinCrack ();
	~VdpinCrack ();

	void Tick ( int n );

	void CreateInterface ();
	void RemoveInterface ();
	void ShowInterface ();
	bool IsInterfaceVisible ();

};


#endif
