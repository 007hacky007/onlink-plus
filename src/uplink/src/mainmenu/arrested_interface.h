/*

  Arrested Interface

	News report about the arrest of the player,
	after another hacker used the Global Criminal Database

  */


#ifndef _included_arrestedinterface_h
#define _included_arrestedinterface_h

#include "mainmenu/mainmenuscreen.h"


class ArrestedInterface : public MainMenuScreen
{

protected:

	int starttime;										// -1 once everything is shown

	static void DrawMainTitle ( EclButton *button, bool highlighted, bool clicked );
	static void ReturnToMainMenuClick ( EclButton *button );

public:

	ArrestedInterface ();
	~ArrestedInterface ();

	void Create ();
	void Remove ();
	void Update ();
	bool IsVisible () const;

	int ScreenID () const;

};


#endif
