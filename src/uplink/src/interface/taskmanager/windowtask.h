
/*

  Window task

	A tool with a small window of its own that can be moved, such as the
	Token Cloner.  Its parts are named PANEL_PART PID NUMBER

  */

#ifndef _included_windowtask_h
#define _included_windowtask_h

#include <string>
#include <vector>

#include "interface/taskmanager/uplinktask.h"


class WindowTask : public UplinkTask
{

protected:

	struct Part
	{
		std::string name;
		int x, y;									// From the corner of the window
	};

	char const *panelname;
	char const *title;
	int width;
	int left, top;
	std::vector <Part> parts;

protected:

	std::string PartName ( char const *part, int number = 0 );
	void AddPart ( char const *part, int number, int x, int y, int w, int h, char const *caption, char const *tooltip );
	void SetText ( char const *part, int number, char const *text );		// At once
	void SetWidth ( char const *part, int number, int newwidth );

	virtual void CreateParts () = 0;				// Everything below the title

	static WindowTask *FromButton ( EclButton *button, int *number = 0 );
	static void PanelBackground ( EclButton *button );
	static void PanelDraw ( EclButton *button, bool highlighted, bool clicked );	// Text on the blue of the Voice Analyser

public:

	WindowTask ( char const *newpanelname, char const *newtitle, int newwidth );

	void MoveTo ( int x, int y, int time_ms );

	void CreateInterface ();
	void RemoveInterface ();
	void ShowInterface ();
	bool IsInterfaceVisible ();

};


#endif
