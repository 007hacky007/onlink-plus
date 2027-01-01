
#ifndef _included_fileviewer_h
#define _included_fileviewer_h

/*

  File Viewer task object

	Shows what stands in a file of the player's memory

  */

#include <string>

#include "interface/taskmanager/windowtask.h"

class DataBank;


class FileViewer : public WindowTask
{

protected:

	DataBank *source;								// Always one of the player's, NULL = nothing is open
	int sourceindex;
	std::string title;
	std::string shown;								// The text as it was when it was opened
	std::string picture;							// Or what it shows, see pictures.h.  Empty = a text

protected:

	void CreateParts ();
	void Say ( char const *text );
	void ShowText ();
	void Open ( Data const *data );
	bool NoteExists ( std::string const &body ) const;

	static void LineDraw ( EclButton *button, bool highlighted, bool clicked );
	static void CopyClick ( EclButton *button );

public:

	FileViewer ();

	void SetTarget ( UplinkObject *uo, char const *uos, int uoi );
	void Tick ( int n );

};


#endif
