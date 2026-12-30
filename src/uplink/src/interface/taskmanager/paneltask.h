
/*

  Panel task

	A tool that is no more than a button to start it and a bar with a text,
	such as the VSEC Crack and the Trace Jammer

  */

#ifndef _included_paneltask_h
#define _included_paneltask_h

#include "interface/taskmanager/uplinktask.h"


class PanelTask : public UplinkTask
{

protected:

	char const *panelname;						// Of its buttons
	char const *title;							// Written on it
	char const *help;							// Shown for the start button
	int row;									// Its place on the screen, 0 is the lowest

protected:

	static void GoClick ( EclButton *button );

	void ButtonName ( char *name, size_t size, char const *part );
	void SetText ( char const *text );
	void SetProgress ( float done );			// 0 to 1

	virtual void Start () = 0;					// The start button was clicked

public:

	PanelTask ( char const *newpanelname, char const *newtitle, char const *newhelp, int newrow );

	void CreateInterface ();
	void RemoveInterface ();
	void ShowInterface ();
	bool IsInterfaceVisible ();

};


#endif
