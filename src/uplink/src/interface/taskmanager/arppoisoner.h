
/*

  ARP Poisoner

	Leads the traffic of a system in a local network through the player for
	some time.  Its password comes along, and a Packet Sniffer can listen.
	When the time is over the administrator begins to look around

  */

#ifndef _included_arppoisoner_h
#define _included_arppoisoner_h

#include <string>

#include "interface/taskmanager/windowtask.h"

class LanComputer;


class ArpPoisoner : public WindowTask
{

protected:

	enum { IDLE, POISONING, OPEN };

	int state;
	std::string ip;									// The network
	int system;										// Index in that network
	float ticksdone;
	bool known;										// Has the password come over the link

protected:

	void CreateParts ();

	LanComputer *Network () const;					// NULL when the player is somewhere else
	void Stop ( char const *text );
	void FindPassword ( LanComputer *comp );

public:

	ArpPoisoner ();

	void SetTarget ( UplinkObject *uo, char const *uos, int uoi );
	void Tick ( int n );

	static char const *Password ( LanComputer *comp, int system );	// NULL when it has none

	static int Seconds ( float version, bool guard );	// That a link stays open

};


#endif
