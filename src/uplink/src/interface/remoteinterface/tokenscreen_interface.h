
/*

  Token Screen Interface

	Shows the code of the token, which changes every few seconds.
	Only the Token Cloner knows the one that comes next

  */

#ifndef _included_tokenscreeninterface_h
#define _included_tokenscreeninterface_h

#include "world/computer/computerscreen/tokenscreen.h"

#include "interface/remoteinterface/remoteinterfacescreen.h"


class TokenScreenInterface : public RemoteInterfaceScreen
{

protected:

	int lastupdate;

protected:

	static void DrawCode ( EclButton *button, bool highlighted, bool clicked );
	static void ClickCode ( EclButton *button );

public:

	TokenScreenInterface ();
	~TokenScreenInterface ();

	void Open ();									// The right code was given

	bool ReturnKeyPressed ();

	void Create ( ComputerScreen *newcs );
	void Remove ();
	bool IsVisible () const;
	void Update ();

	int  ScreenID () const;

	TokenScreen *GetComputerScreen () const;

};


#endif
