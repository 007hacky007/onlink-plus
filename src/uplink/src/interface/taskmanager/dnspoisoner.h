/*

  DNS Poisoner

	On the name server of a company it gives their public server a false
	address.  At home the window lists the pages of the player, and what
	their visitors have typed is fetched there

  */

#ifndef _included_dnspoisoner_h
#define _included_dnspoisoner_h

#include <string>

#include "interface/taskmanager/windowtask.h"

class Computer;


class DnsPoisoner : public WindowTask
{

protected:

	std::string view;								// What the window shows, it is built again when that changes
	std::string message;							// Shown for some seconds instead of the state
	int messageend;
	std::string place;								// Where it is at work, empty = nowhere
	float ticksdone;

protected:

	static Computer *Place ();						// The name server that the player is connected to, or NULL
	static std::string PlaceName ();				// Of this connection
	std::string View () const;
	void CreateParts ();
	void CreateList ();
	void Say ( char const *text );
	void ShowState ();
	void Finish ();

	static void StartClick ( EclButton *button );
	static void FetchClick ( EclButton *button );

public:

	DnsPoisoner ();
	void Tick ( int n );

};


#endif
