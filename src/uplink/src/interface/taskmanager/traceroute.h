/*

  Traceroute

	Follows the way to a server without connecting to it, and shows what
	does not fit.  See world/generator/doubles.h

  */

#ifndef _included_traceroute_h
#define _included_traceroute_h

#include <string>
#include <vector>

#include "interface/taskmanager/windowtask.h"


class Traceroute : public WindowTask
{

public:

	struct Line
	{
		std::string text;
		bool red;											// It does not fit
	};

protected:

	std::string target;
	std::vector <std::string> way;							// Addresses, from the gateway to the target
	int begun;												// Milliseconds, 0 = no way is shown

protected:

	void CreateParts ();
	int Hops () const;										// So many of the way are reached
	void Choose ( int step );
	void Start ();

	static std::vector <std::string> Addresses ();			// Of the open jobs, then the links
	static std::vector <std::string> WayTo ( std::string const &ip );

	static void NextClick     ( EclButton *button );
	static void PreviousClick ( EclButton *button );
	static void StartClick    ( EclButton *button );
	static void LineDraw ( EclButton *button, bool highlighted, bool clicked );

public:

	Traceroute ();

	static std::vector <Line> Lines ( std::string const &ip );	// What it says at the end
	static std::vector <std::string> Shown ();				// For the map, as far as it has come

	void Tick ( int n );

};


#endif
