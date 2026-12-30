/*

  Note viewer

	Shows one note of the player in a window of its own.
	The text can be changed. It is stored when the window closes.

  */


#ifndef _included_noteviewer_h
#define _included_noteviewer_h

// ============================================================================

#include "eclipse.h"
#include "tosser.h"

#include "interface/taskmanager/uplinktask.h"

class Note;

// ============================================================================


class NoteViewer : public UplinkTask
{

protected:

	DArray <char *> unused1;						// Nothing uses these two
	DArray <char *> unused2;

	Note *note;

protected:

	static void DrawDetails ( EclButton *button, bool highlighted, bool clicked );

public:

	NoteViewer ();
	~NoteViewer ();

	void SetTarget ( UplinkObject *uo, char const *uos, int uoi );
	void MoveTo ( int x, int y, int time_ms );

	void CreateInterface ();						// The version is the number of the note
	void RemoveInterface ();
	void ShowInterface ();
	bool IsInterfaceVisible () const;

};


#endif
