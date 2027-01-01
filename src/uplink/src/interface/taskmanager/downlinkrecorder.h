/*

  Downlink recorder

	Writes down what the satellite sends that the SDR_Tuner holds.  It only
	listens: no login, no log and no trace.  The File Viewer reads it

  */

#ifndef _included_downlinkrecorder_h
#define _included_downlinkrecorder_h

#include <string>

#include "interface/taskmanager/windowtask.h"


class DownlinkRecorder : public WindowTask
{

protected:

	int slot;											// Of the satellite, -1 = not recording
	long last;											// Second of the game
	int done;											// Seconds
	std::string says;

protected:

	void CreateParts ();
	void Start ();
	bool Store ();

	static void RecordClick ( EclButton *button );
	static void BarDraw     ( EclButton *button, bool highlighted, bool clicked );

public:

	DownlinkRecorder ();

	static int Seconds ( float version );				// For one recording

	void Tick ( int n );

};


#endif
