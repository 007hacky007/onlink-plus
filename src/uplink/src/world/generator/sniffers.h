
/*

  Sniffers

	The Packet Sniffers that the player has left on other computers.  Each
	captures one GB every day, and every day the Intrusion Detector of
	that computer gets more suspicious

  */

#ifndef _included_sniffers_h
#define _included_sniffers_h

#include <string>
#include <vector>

#include <crisscross/mutex.h>

#include "world/date.h"

class Computer;
class DataFormat;


class Sniffers
{

public:

	struct Post
	{
		std::string ip;
		int system;								// Index in a local network, otherwise -1
		float version;
		int days;								// GB that wait there
		float suspicion;						// Found at 100
		Date nextday;
		Date since;
		unsigned long visit;					// Number of the connection that has installed it
	};

protected:

	std::vector <Post> posts;
	mutable CrissCross::System::Mutex m;			// The list is saved by another thread

protected:

	int Index ( char const *ip, int system ) const;		// -1 = none
	void Erase ( int index );

	static void MarkLog ( char const *ip );
	static std::string GiveLogin ( Computer *comp );		// Of another computer of that company, empty = none is left

public:

	static int Detector ( Computer const *comp );			// 1 to 3, 0 = no place for a sniffer
	static bool Possible ( Computer *comp, int system );

	// Of somebody who works on another computer of that company, never an administrator or a customer
	static bool FindLogin ( Computer *comp, std::string &ip, std::string &name, std::string &code );

	// Parts of the text inside a captured file

	static std::string Source ( char const *contents );		// Address;system
	static std::string Captured ( char const *contents );	// Like Stamp
	static std::string Stamp ( Date const *date );			// Later dates are greater
	static std::string Describe ( Data const *data );		// What the File Viewer shows, empty = no captured file

	Post const *Find ( char const *ip, int system ) const;
	Post const *Get ( size_t index ) const;
	size_t Count () const;

	// NULL when it worked, otherwise the text for the player

	char const *Install ( Computer *comp, int system, float version );
	// Into the memory of the gateway, the sniffer stays.  Joined with earlier captures of the same traffic there if total is greater than what was waiting
	char const *Collect ( char const *ip, int system, std::string &login, int *total = NULL );

	void Remove ( char const *ip, int system );
	void Forget ( char const *ip );							// The computer does not exist any more
	void Noticed ( char const *ip, unsigned long visit = (unsigned long) -1 );	// Somebody has seen a hack there and looks closer.  Only later ones than that count

	void Update ();											// One step for every day that has passed

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;

};


#endif
