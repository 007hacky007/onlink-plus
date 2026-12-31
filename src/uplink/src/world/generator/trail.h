/*

  Trail

	Whoever did something to the player has left a way that leads to their
	own computer, and there lies the order with the name of the company.
	What the player does with it is up to them

  */

#ifndef _included_trail_h
#define _included_trail_h

#include <string>
#include <vector>

#include <crisscross/mutex.h>

#include "world/date.h"

class Agent;
class Company;
class Computer;
class Data;
class DataFormat;
class Message;


class Trail
{

public:

	enum { FOUND, TOLD, USED };								// What has become of a proof

protected:

	struct Proof
	{
		int id;
		std::string company, agent;							// Agent = handle, empty = nobody
		Date since;
		int state;
		int price;											// That was offered for it
	};

	std::string place, first, home;							// Addresses.  First = where they came from, seen from the place
	std::string agent, company;
	std::string title;										// Of the file
	Date until;
	bool introduced;										// The player knows whose computer it is
	int number;												// Of the last proof
	std::vector <Proof> proofs;
	mutable CrissCross::System::Mutex m;					// All this is saved by another thread

protected:

	static void Dirty ();
	Data *MakeProof ( std::string const &company, std::string const &handle );
	void Forget ();											// The trail is cold
	void Introduce ();
	Proof *Find ( int id );
	void Publish ( Company *company );
	bool Sell ( Company *company, int price );				// False = nobody wants it
	void Peace ( Company *company );

public:

	Trail ();

	static ::Agent *DrawAgent ();							// Who does such a thing.  Never an ally, NULL = nobody is free

	void Lay ( ::Agent *who, Computer *where, std::string const &forwhom );	// Ends an older one
	void ProofOn ( Computer *comp, std::string const &forwhom );	// Without a way to anybody

	bool Open () const { return !home.empty (); }
	std::string const &First () const { return first; }
	std::string const &Home () const { return home; }
	std::string const &Title () const { return title; }
	void Reveal ();											// The player knows the end of it

	static int WorthOfAJob ();								// What the usual one in the list pays, for this rating

	void Read ( int id );									// The player has opened a proof
	void PlayerConnects ( std::string const &ip );
	bool PlayerWrites ( Message *message );

	void Update ();

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;					// Field "trail"

};


#endif
