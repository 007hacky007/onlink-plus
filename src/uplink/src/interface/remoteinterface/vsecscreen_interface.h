
/*

  Lock of 16 lights that allows only a certain number of clicks
  and seals itself afterwards.

  */

#ifndef _included_vsecscreeninterface_h
#define _included_vsecscreeninterface_h

#include "interface/remoteinterface/remoteinterfacescreen.h"

class VsecScreen;


class VsecScreenInterface : public RemoteInterfaceScreen
{

public:

	static unsigned char LightsStats [16];
	static unsigned char LockLights [16];		// Shown when it is sealed
	static int HackDiff;
	static int type;
	static int puzzle;
	static int attempts;
	static int codeAttempt;
	static bool Hacked;							// A program shows the state of the lights
	static bool IsReverseLocked;
	static bool IsSemiLocked;
	static bool AllowedLock;
	static bool GridLocked;
	static bool Enabled;						// Not while the VSEC Crack works

protected:

	static void MiniTitleDraw ( EclButton *button, bool highlighted, bool clicked );

	static void LightClick ( EclButton *button );
	static void ProceedClick ( EclButton *button );

public:

	VsecScreenInterface ();
	~VsecScreenInterface ();

	static void LightClick ( int index );
	static void UpdateGrid ();
	static void Seal ();
	static void Reset ();

	void SetEnabled ( bool newenabled );
	void Flicker ();							// Shows some pattern
	void Open ();								// Puts all lights out, in any version

	void Create ( ComputerScreen *newcs );
	void Remove ();
	bool IsVisible ();							// Not const, so the game never asks it

	bool ReturnKeyPressed ();

	int ScreenID () const;

	VsecScreen *GetComputerScreen ();

};


#endif
