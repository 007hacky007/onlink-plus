#ifndef _included_notepadinterface_h
#define _included_notepadinterface_h

/*

	Notepad: writes a new note for the HUD or changes an old one

  */

#include "interface/localinterface/localinterfacescreen.h"

class Note;

// ============================================================================


class NotepadInterface : public LocalInterfaceScreen
{

protected:

	static bool changed;
	static int  screenindex;					// Which note, -1 = a new one
	static Note *m;

protected:

	static void TitleClick  ( EclButton *button );
	static void ClearClick  ( EclButton *button );
	static void SendClick   ( EclButton *button );
	static void DetachClick ( EclButton *button );
	static void DeleteClick ( EclButton *button );

public:

	NotepadInterface ();
	~NotepadInterface ();

	void SetNote ( int newindex );

	void Create ();
	void Remove ();
	void Update ();
	bool IsVisible () const;

	int ScreenID () const;

};

#endif
