/*

  SDR tuner

	Listens to the satellites over a ground station with a rented pass, or
	over the dish of the player.  The waterfall shows each one as a slanting
	line.  A click on it locks the signal, and as long as the program runs it
	holds it: without it there is no line to a satellite.
	The picture follows from the date, so it needs no memory

  */

#ifndef _included_sdrtuner_h
#define _included_sdrtuner_h

#include <string>
#include <vector>

#include "interface/taskmanager/windowtask.h"


class SdrTuner : public WindowTask
{

protected:

	int receiver;										// Number as in Satellites, -1 = none
	int wanted;											// It locks this one, -1 = none
	long since;											// Seconds, when that began
	bool weak;											// The last click was on a signal that is too weak
	int lastdraw;

protected:

	void CreateParts ();
	void ChooseReceiver ( int step );
	void Choose ( int slot );							// Begins to lock it
	std::string NameOf ( int slot ) const;				// Unlisted ones have none until they were locked
	int SignalAt ( float column ) const;				// The nearest line, -1 = none

	static float Strength ( int slot, int receiver, int version, long seconds );	// 0 to 1, 0 = cannot be seen
	static float Column ( int slot, int receiver, long seconds );					// Where its line is

	static void ReceiverClick  ( EclButton *button );
	static void WaterfallClick ( EclButton *button );
	static void WaterfallDraw  ( EclButton *button, bool highlighted, bool clicked );
	static void StatusDraw     ( EclButton *button, bool highlighted, bool clicked );
	static void HopClick       ( EclButton *button );
	static void HopDraw        ( EclButton *button, bool highlighted, bool clicked );
	static void ScaleDraw      ( EclButton *button, bool highlighted, bool clicked );

public:

	SdrTuner ();
	~SdrTuner ();

	static bool Replace ( float version, bool byitself );	// False = one that is as good runs already, or there is no room for this one
	static int Seconds ( float version );				// Until it has locked a signal

	void Tick ( int n );

};


#endif
