/*

  BreakIn

	Another agent is in the gateway of the player.  They get in, look
	around and take something, always something that nobody needs to go on.
	Cutting the line ends it at any time

  */

#ifndef _included_breakin_h
#define _included_breakin_h

#include <string>
#include <vector>

#include <crisscross/mutex.h>

#include "world/date.h"

class Agent;
class Data;
class DataBank;
class DataFormat;
class Gateway;


class BreakIn
{

public:

	enum { NOBODY, GETSIN, LOOKS, TAKES };

	struct Visit
	{
		Date date;
		std::string gateway, result;
	};

protected:

	int step;
	std::string agent, company;
	Date begun;
	int seconds [3];										// Until the end of each step, from the beginning
	std::string taken;										// As Takes says it, once they have done it
	bool unfinished;										// The player has quit in the middle of it
	bool cut;
	Date blocked;											// Until then there is no line, if it was cut
	std::vector <Visit> visits;
	mutable CrissCross::System::Mutex m;					// All this is saved by another thread

protected:

	static void Dirty ();
	static DataBank &Memory ();								// Where the files are
	static bool OfOpenJob ( Data const *file );
	static bool Spare ( Data const *file );					// A program that they may delete
	void SetStep ( int newstep );
	void Take ();
	void Finish ();
	void Remember ( std::string const &result );

public:

	BreakIn ();

	void Begin ( ::Agent *who, std::string const &forwhom );
	int Step () const { return step; }
	bool Running () const { return step != NOBODY; }
	int SecondsLeft () const;								// Of this step
	float Done () const;									// Of this step, 0 to 1

	bool CutLine ();										// False = nobody is there
	bool Blocked ( Date &until ) const;
	void Leave ();											// Without harm, and the line stays
	void Lost ( Gateway const *gateway );					// It is destroyed or taken away

	static bool IsDecoy ( Data const *file );
	static std::string Takes ();							// decoy;title  files;title;title  program;title  or nothing

	std::vector <Visit> const &Visits () const { return visits; }	// Of the last 30 days

	void Update ();

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;					// Field "breakin"

};


#endif
