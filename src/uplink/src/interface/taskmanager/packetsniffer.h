
/*

  Packet Sniffer

	Stays behind on another computer and captures its traffic, one GigaQuad
	every day.  At home the window lists what the player has left where

  */

#ifndef _included_packetsniffer_h
#define _included_packetsniffer_h

#include <string>
#include <vector>

#include "interface/taskmanager/windowtask.h"

class Computer;


class PacketSniffer : public WindowTask
{

protected:

	struct Line
	{
		std::string text;
		int colour;									// 0 grey, 1 white, 2 yellow
	};

	std::string view;								// What the window shows, it is built again when that changes
	std::vector <Line> lines;						// The traffic
	std::string message;							// Shown for some seconds instead of the state
	int messageend;
	int nextline;									// When the traffic goes on

	bool installing;
	unsigned long bounceid;							// Connection of the installation
	float ticksdone;

protected:

	static Computer *Place ();						// Where the player is and a sniffer can stay, or NULL
	std::string View () const;

	void CreateParts ();
	void CreateList ();

	void Say ( char const *text );
	void ShowState ();
	void AddLine ( std::string const &text, int colour );
	void Traffic ();

	void Install ();
	void Collect ();
	void RemovePost ();

	static void LineDraw ( EclButton *button, bool highlighted, bool clicked );
	static void InstallClick ( EclButton *button );
	static void CollectClick ( EclButton *button );
	static void RemoveClick ( EclButton *button );

public:

	PacketSniffer ();

	void Tick ( int n );

};


#endif
