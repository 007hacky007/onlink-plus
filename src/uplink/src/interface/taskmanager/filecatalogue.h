/*

  File catalogue

	Keeps a list of file names.  It can be stored in a memory bank as
	a file of its own, loaded again, and used to copy all of the files
	from one computer to another.

  */


#ifndef _included_filecatalogue_h
#define _included_filecatalogue_h

// ============================================================================

#include "eclipse.h"
#include "tosser.h"

#include "interface/taskmanager/uplinktask.h"

class Data;
class DataBank;

#define FILECATALOGUE_NONE			0
#define FILECATALOGUE_STORING		1				// Adding a file to the list
#define FILECATALOGUE_LOADING		2				// Reading a list
#define FILECATALOGUE_CREATING		3				// Writing the list
#define FILECATALOGUE_COPYING		4				// Copying the files on the list
#define FILECATALOGUE_FINISHED		5				// Shows a message for a while

// ============================================================================


class FileCatalogue : public UplinkTask
{

protected:

	DataBank *source;
	int sourceindex;
	int copiermemory;								// Used while copying
	int ticksdone;									// For the current file
	int finishtime;

	LList <char *> files;
	size_t currentfile;
	size_t scrollposition;

	Data *catalogue;								// The one being created
	bool remote;									// Source is not the player's own computer
	bool listselected;								// The list follows the mouse, not the title

protected:

	void Reset ();
	void SetFinish ( char const *text );

	void AddItem ( char const *name );
	void RemoveItem ( size_t index );

	static void DrawItem ( EclButton *button, bool highlighted, bool clicked );
	static void RemoveClick ( EclButton *button );
	static void BaseBorderClick ( EclButton *button );
	static void ListBorderClick ( EclButton *button );
	static void ScrollChange ( char const *name, int newposition );

public:

	FileCatalogue ();
	~FileCatalogue ();

	static char const *GetName ();
	static size_t NumItems ();						// Lines of the list on screen

	void SetTarget ( UplinkObject *uo, char const *uos, int uoi );
	void MoveTo ( int x, int y, int time_ms );

	void Tick ( int n );

	void CreateInterface ();
	void RemoveInterface ();
	void ShowInterface ();
	bool IsInterfaceVisible ();

};


#endif
