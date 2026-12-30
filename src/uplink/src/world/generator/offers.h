/*

  Private offers

	Somebody with a reputation gets mail: a job that suits it, for 25% more.
	The job is only made when the player answers, so that its target exists.
	One offer at a time

  */

#ifndef _included_offers_h
#define _included_offers_h

#include <string>

#include <crisscross/mutex.h>

#include "world/date.h"

class Company;
class DataFormat;
class Message;
class Mission;

#define OFFER_MINRATING 4								// Confident
#define OFFER_DAYS 10									// About so many between two of them
#define OFFER_ANSWER_DAYS 5
#define OFFER_DUE_DAYS 14								// For the job itself


class Offers
{

protected:

	Date next;											// When somebody writes again
	std::string company;								// Who waits for an answer, empty = nobody
	int kind;											// MISSION_...
	Date until;
	mutable CrissCross::System::Mutex m;				// All this is saved by another thread

protected:

	static Mission *Make ( Company *employer, int kind );
	void Forget ();

public:

	Offers ();

	static int Side ();									// Of the player: -1 for ruthless companies, 1 for honourable ones, 0 for nobody

	bool Send ();										// False when nobody has anything to offer
	bool PlayerWrites ( Message *message );				// True when it was an answer to an offer
	std::string const &Waiting () const { return company; }
	int Kind () const { return kind; }

	void Update ();

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;

};


#endif
