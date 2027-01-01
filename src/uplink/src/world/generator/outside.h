/*

  Outside

	What the world sees of the player.  For the game itself their gateway is
	always IP_LOCALHOST, that is the key for links, routes and saved games.
	Logs, traces and the screen use the address that it has in the world.

	The addresses are kept by the gateways, nothing is stored here.

  */

#ifndef _included_outside_h
#define _included_outside_h

#include <string>
#include <vector>

class Gateway;
class VLocation;

// ============================================================================


class Outside
{

public:

	static char const *Address ();							// Of the last thing of the player's on the way out
	static std::string ServerSees ();						// What the target writes into its log
	static std::vector <std::string> Hops ();				// The fixed ones, from the home gateway outwards

	static bool Mine ( char const *ip );					// Of a gateway or router that the player has, in use or not
	static Gateway *Owner ( char const *ip );				// The gateway that it belongs to, or NULL
	static VLocation *Place ( char const *ip );				// Where that one stands, or NULL
	static std::string Shown ( char const *ip );			// What a screen calls it: a gateway by its own address
	static std::string Seen ( char const *ip );				// What the logs of others call it: a gateway by its router, if it has one

	static void Ensure ();									// After loading.  Older games have no addresses, and links may lead nowhere
	static void Changes ();									// Before the way out changes: cuts an open line

};


#endif
