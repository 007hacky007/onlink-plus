#ifndef _included_inboxinterface_h
#define _included_inboxinterface_h

/*

	Mailbox: every message of the player, the newest at the top

  */

#include "interface/localinterface/localinterfacescreen.h"

// ============================================================================


class InboxInterface : public LocalInterfaceScreen
{

protected:

	static int previousupdate;
	static int baseoffset;						// First row that is visible
	static int oldsize;							// Messages at the last update

protected:

	static int NumRows ();						// That fit on the screen

	static void TitleClick   ( EclButton *button );
	static void ScrollChange ( char const *scrollname, int newindex );

	static void MailDraw  ( EclButton *button, bool highlighted, bool clicked );
	static void MailClick ( EclButton *button );
	static void DeleteMailDraw  ( EclButton *button, bool highlighted, bool clicked );
	static void DeleteMailClick ( EclButton *button );
	static void FullDetailsCloseClick ( EclButton *button );

public:

	InboxInterface ();
	~InboxInterface ();

	void Create ();
	void Remove ();
	void Update ();
	bool IsVisible () const;

	int ScreenID () const;

};

#endif
