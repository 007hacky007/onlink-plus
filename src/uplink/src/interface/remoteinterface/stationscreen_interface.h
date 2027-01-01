/*

  Station screen interface

	The timetable of a ground station: what passes there, and for how long.
	A pass can be rented here

  */

#ifndef _included_stationscreeninterface_h
#define _included_stationscreeninterface_h

#include "world/computer/computerscreen/genericscreen.h"

#include "interface/remoteinterface/remoteinterfacescreen.h"


class StationScreenInterface : public RemoteInterfaceScreen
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
