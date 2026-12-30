/*

  Key Mapper Interface

	Puts programs, buttons and connections on the function keys
	and on the letters with Ctrl, Alt or Shift

  */

#ifndef _included_keymapperinterface_h
#define _included_keymapperinterface_h


#include "interface/localinterface/localinterfacescreen.h"


class KeyMapperInterface : public LocalInterfaceScreen
{

protected:

	static int waiting_title;						// Row that waits for its new meaning
	static bool modifiers [3];						// Ctrl, Alt, Shift
	static int pageindex;							// 0 = F keys, 1 = A - M, 2 = N - Z
	static bool update;								// The buttons of the modifiers have to change
	static bool dontThaw;
	static char waiting_info [64];					// Button of that row

protected:

	static void TitleClick ( EclButton *button );
	static void SetModifier ( EclButton *button );
	static void SetRemap ( EclButton *button );
	static void SetMapping ( EclButton *button );

	static void Create_FunctionInterface ( EclButton *button );
	static void ShowPage ( EclButton *button );

public:

	~KeyMapperInterface ();

	static void SetMapping ( char const *action );			// Name of a HUD button, IP address or program

	void Create ();
	void Remove ();
	void Update ();
	bool IsVisible () const;

	int ScreenID () const;

};

#endif
