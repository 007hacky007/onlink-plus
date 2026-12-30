
/*

  Lock of 25 lights. All of them have to be out before it opens.

  */

#ifndef _included_vdpinscreeninterface_h
#define _included_vdpinscreeninterface_h

#include "interface/remoteinterface/remoteinterfacescreen.h"

class VdpinScreen;


class VdpinScreenInterface : public RemoteInterfaceScreen
{

public:

	static unsigned char LightsStats [25];
	static int HackDiff;
	static bool Hacked;							// A program shows the state of the lights
	static bool Enabled;
	static bool GridLocked;

protected:

	static void LightClick ( EclButton *button );
	static void ProceedClick ( EclButton *button );

public:

	VdpinScreenInterface ();
	~VdpinScreenInterface ();

	static void StartForce ();
	static void Force ();
	static void UpdateGrid ();
	void Enable ();
	void Disable ();

	void Create ( ComputerScreen *newcs );
	void Remove ();
	void Update ();
	bool IsVisible ();							// Not const, so the game never asks it

	int ScreenID () const;

	VdpinScreen *GetComputerScreen ();

};


#endif
