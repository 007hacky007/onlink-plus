/*

  Retina Screen Interface

	Names the editor on duty and shows a strip where the scan of an eye is
	to appear.  Only the Retina Printer can draw one

  */

#ifndef _included_retinascreeninterface_h
#define _included_retinascreeninterface_h

#include <string>

#include "world/computer/computerscreen/retinascreen.h"

#include "interface/remoteinterface/remoteinterfacescreen.h"


class RetinaScreenInterface : public RemoteInterfaceScreen
{

public:

	static int const STRIP_WIDTH = 207;				// Of the pictures
	static int const STRIP_HEIGHT = 75;
	static int const NUM_SLICES = 10;

protected:

	int slices;										// Of the scan that is printed at the moment
	std::string wanted;								// Whose eye it is
	int lastupdate;

protected:

	static void StripDraw ( EclButton *button, bool highlighted, bool clicked );
	static void StripClick ( EclButton *button );

	void ShowWanted ();

public:

	RetinaScreenInterface ();
	~RetinaScreenInterface ();

	static void DrawScan ( EclButton *button, int slices );	// The picture of the button, from the left

	void ShowPrint ( int eyeindex, int newslices );	// 0 slices = grey again
	void Open ();									// It was the right eye

	bool ReturnKeyPressed ();

	void Create ( ComputerScreen *newcs );
	void Remove ();
	bool IsVisible () const;
	void Update ();

	int  ScreenID () const;

	RetinaScreen *GetComputerScreen () const;

};


#endif

