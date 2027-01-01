/*

  Station screen interface

	The timetable of a ground station: what passes there, and for how long.
	A pass can be rented here

  */

#ifndef _included_stationscreeninterface_h
#define _included_stationscreeninterface_h

#include <vector>

#include "world/computer/computerscreen/genericscreen.h"
#include "world/generator/orbits.h"

#include "interface/remoteinterface/remoteinterfacescreen.h"


class StationScreenInterface : public RemoteInterfaceScreen
{

protected:

	std::vector <Orbits::Pass> passes;					// Those that are shown
	long shown;											// Seconds, when they were looked up
	int lastupdate;

protected:

	static StationScreenInterface *Shown ();
	int Station () const;
	void ShowPasses ();

	static void RowDraw ( EclButton *button, bool highlighted, bool clicked );
	static void RentClick ( EclButton *button );
	static void CloseClick ( EclButton *button );

public:

	StationScreenInterface ();

	void Create ( ComputerScreen *newcs );
	void Remove ();
	void Update ();
	bool IsVisible () const;

	bool EscapeKeyPressed ();

	int ScreenID () const;
	GenericScreen *GetComputerScreen () const;

};


#endif
