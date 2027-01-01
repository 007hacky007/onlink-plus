/*

  False pages

	With the DNS Poisoner the public server of a company gets a false address.
	Its customers land on a page of the player then, and type their names and
	codes.  Each of them makes the administrator more suspicious.

	The page lies on a rented server, so it has nothing to do with the gateway

  */

#ifndef _included_falsepages_h
#define _included_falsepages_h

#include <string>
#include <vector>

#include <crisscross/mutex.h>

#include "world/date.h"

class Computer;
class Data;
class DataFormat;


class FalsePages
{

public:

	struct Page
	{
		std::string company;
		std::string server;						// Address of the name server
		std::string address;					// That stands there instead of the real one
		int version;
		int logins;
		float suspicion;						// Found at 100
		Date next;								// The next visitor comes
		Date since;
		unsigned long visit;					// Number of the connection that has made it
	};

protected:

	std::vector <Page> pages;
	mutable CrissCross::System::Mutex m;		// The list is saved by another thread

protected:

	int Index ( std::string const &company ) const;		// -1 = none
	void Erase ( int index );
	static void NextVisitor ( Date &date );
	static void Gone ( std::string const &company );	// Tells the player why the page is closed
	static void Blame ( Computer *nameserver );			// Who was it?

public:

	static int Level ( Computer const *nameserver );	// Of its administrator, 1 to 3.  0 = no place for a false page

	// The text inside a list of logins
	static std::string Source ( Data const *data );		// Address of the name server, empty = no such list
	static std::string Collected ( Data const *data );	// Later dates are greater
	static int NumLogins ( Data const *data );
	static std::string Describe ( Data const *data );	// What the File Viewer shows

	Page const *Find ( std::string const &company ) const;
	Page const *Get ( size_t index ) const;
	size_t Count () const;

	// NULL when it worked, otherwise the text for the player
	char const *Plant ( Computer *nameserver, int version );
	char const *Fetch ( std::string const &company, std::string &login );	// Into the memory of the gateway, and the page is closed

	void Noticed ( char const *ip, unsigned long visit = (unsigned long) -1 );	// Somebody has seen a hack there and looks closer.  Only later ones than that count
	void Forget ( char const *ip );						// The computer does not exist any more
	void Update ();

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;

};


#endif
