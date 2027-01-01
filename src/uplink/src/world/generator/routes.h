/*

  Routes

	How long the way over all places of a connection takes, and the
	servers that do not accept a slow one (Route Limiter)

  */

#ifndef _included_routes_h
#define _included_routes_h

class Computer;
class Connection;
class Mission;


class Routes
{

public:

	static int LinkDelay ( char const *from, char const *to );				// Milliseconds
	static int Delay ( Connection const *connection );						// All links, without the masker
	static int Masked ();													// What a running Latency Masker hides
	static int Shown ( Connection const *connection );						// What the target sees

	static int Limit ( Computer const *comp );								// 0 = none
	static Computer *Limited ( Mission const *mission );					// Its target, if that has a limit
	static bool Accepts ( Connection const *connection, int &delay, int &limit );

	static bool Open ();													// The line of the player.  False when the target refuses it
	static void ShowOwn ();									// After the player has dialled their own address
	static void ShowLost ( std::string const &reason );						// After a satellite has set
	static bool OpenTo ( char const *ip );									// Through the connection that the player has saved
	static void Update ();													// Cuts it when the masker was closed for too long

	static void PlaceLimits ();												// In a new world
	static Computer *GetRandomComputer ( int TYPE, char const *notcompany = 0, int maxsize = -1, int minsize = -1 );	// For stories, without a limit

};


#endif
