/*

  Satellite screen interface

	What somebody can do in a satellite after the login.  Its controls are on
	the left, and the time until it sets is always in sight

  */

#ifndef _included_satellitescreeninterface_h
#define _included_satellitescreeninterface_h

#include "world/computer/computerscreen/genericscreen.h"

#include "interface/remoteinterface/remoteinterfacescreen.h"


class SatelliteScreenInterface : public RemoteInterfaceScreen
{

protected:

	static void CloseClick ( EclButton *button );

public:

	void Create ( ComputerScreen *newcs );
	void Remove ();
	void Update ();
	bool IsVisible () const;

	bool EscapeKeyPressed ();

	int ScreenID () const;
	GenericScreen *GetComputerScreen () const;

};


#endif
