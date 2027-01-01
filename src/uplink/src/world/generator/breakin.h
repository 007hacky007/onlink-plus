/*

  BreakIn

	Another agent is in the gateway of the player.  They get in, look
	around and take something, always something that nobody needs to go on.
	Cutting the line ends it at any time

  */

#ifndef _included_breakin_h
#define _included_breakin_h

#include <map>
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
	bool tracing, traced;									// PC_TraceBack follows the line, and has reached the end
	Date tracestart;
	bool firewall, traceback;								// Switched on in the panel
	std::map <std::string, Date> fooled;					// Agents who have taken a decoy, and when
	Date report;											// Of the last one
	std::string reports;									// The agent it is about, empty = none
	std::string moving;										// A file on its way to another gateway, empty = none
	int movingindex, from, to;								// Its place in the memory, and the numbers of the gateways
	Date arrives;
	std::string note;										// What has become of the last one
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
	bool CanTrace () const;
	void Follow ();											// One look at PC_TraceBack
	void Report ();
	void Arrive ();
	void Stop ( std::string const &newnote );				// Nothing is on its way any more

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
	void Lost ( Gateway const *gateway, bool removed = false );	// It is destroyed or taken away.  Removed = the numbers of the others change

	static bool IsDecoy ( Data const *file );
	static int NumDecoys ();								// In the memory
	static std::string Takes ();							// decoy;title  files;title;title  program;title  or nothing

	std::vector <Visit> const &Visits () const { return visits; }	// Of the last 30 days

	// PC Secure

	static bool HasPanel ();
	static char const *Refused ( char const *title );		// Why the shop does not sell it, NULL = it does
	static int Lock ();										// Seconds
	int Firewall () const;
	static int Version ( char const *title );				// The best in the memory, 0 = none
	static int VaultSize ();
	static int Vaulted ();									// Places in use
	static bool InVault ( Data const *file );
	static bool Protect ( Data *file );						// Or not any more.  False = the vault is full
	int TraceSeconds () const;								// That PC_TraceBack needs for this agent
	bool Traced () const { return Running () && traced; }
	float TraceDone () const;								// 0 to 1, below 0 = it does not run
	std::string Name () const;								// Of whoever is there, once it is known
	bool IsOn ( bool wall ) const { return wall ? firewall : traceback; }
	void Switch ( bool wall );
	static char const *MakeDecoy ();						// NULL = it is made, else why not
	int Fooled () const { return (int) fooled.size (); }

	// Terminal Server

	static bool HasTerminal ();
	static bool CutIsFree ();								// The next gateway takes over the line
	bool Visited ( Gateway const *gateway ) const;			// Somebody is connected to it
	int VisitsOf ( Gateway const *gateway ) const;			// Of the last 30 days
	std::string Move ( Gateway *source, int index, Gateway *target );	// The file with this place in the memory.  Why not, or nothing
	std::string State () const;								// One line about it

	void Update ();

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;					// Field "breakin"

};


#endif
