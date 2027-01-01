/*

  Framing

	An agent is paid to make the player look guilty: a line in their
	criminal record, or a log with their address on the server of a
	company that likes them.  Whoever removes it in time loses nothing

  */

#ifndef _included_framing_h
#define _included_framing_h

#include <string>
#include <vector>

#include <crisscross/mutex.h>

#include "world/date.h"

class AccessLog;
class Agent;
class Company;
class Computer;
class DataFormat;


class Framing
{

public:

	enum { NONE, ENTRY, LOG };

protected:

	int form;
	std::string entry;										// The line in the record
	std::string victim, server;								// Who gets the log, and the address of the computer
	Date made;												// Of the log
	Date tell;												// An acquaintance notices the entry
	Date until;
	bool told;

	bool watching;											// A Record_Monitor runs in the criminal database
	unsigned long visit;									// Number of the connection that has started it
	Date since;
	mutable CrissCross::System::Mutex m;					// All this is saved by another thread

protected:

	static void Dirty ();
	static std::vector <Company *> Victims ( std::string const &by );
	static Computer *Server ( Company const *company );		// NULL = the player could not work there
	static Computer *Database ();
	AccessLog *TheLog ( size_t *index = NULL ) const;		// NULL = it is gone, changed, or blames somebody else
	bool MakeEntry ( std::string const &by, ::Agent *agent );
	bool MakeLog ( std::string const &by, ::Agent *agent );
	void Tell ();
	void Clear ();
	void Blind ( char const *why );							// The monitor stops answering

public:

	Framing ();

	static bool Possible ();								// The player has all that is needed to repair it
	bool Begin ( std::string const &by, ::Agent *agent );	// False = nothing has happened
	bool Active () const { return form != NONE; }
	int Form () const { return form; }
	Date const &Until () const { return until; }
	std::string const &Entry () const { return entry; }
	std::string const &Victim () const { return victim; }
	std::string const &ServerIP () const { return server; }
	bool Solved () const;
	void TooLate ();
	void TakeBack ();										// Without harm

	static int Penalty ( int balance );						// Never more than is there
	static std::vector <std::string> Lines ( char const *conviction );	// Of a criminal record, without "None"

	// Record_Monitor

	static bool IsDatabase ( Computer const *comp );
	bool Watching () const { return watching; }
	Date const &Since () const { return since; }
	void Watch ();
	void Noticed ( unsigned long visit = (unsigned long) -1 );	// A hack of the player on the database, later than the one that has started the monitor

	void Update ();

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;					// Field "framing"

};


#endif
