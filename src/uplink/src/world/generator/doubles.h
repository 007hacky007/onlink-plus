/*

  Doubles

	Fake servers.  Their names are almost right, nobody knows them at
	InterNIC, and they trace whoever comes without a sound.  The address
	in a job can belong to one, and every trap has one.  They are gone as
	soon as nothing needs them any more

  */

#ifndef _included_doubles_h
#define _included_doubles_h

#include <string>
#include <vector>

#include <crisscross/mutex.h>

#include "world/date.h"

class Computer;
class Connection;
class DataFormat;
class Mission;


class Doubles
{

protected:

	struct Double
	{
		std::string ip, real;								// Real = the one it looks like, empty = none
		Date since;
		bool job;											// Belongs to a job of the player and goes with it
		bool gone;											// As soon as nobody is there
	};

	std::vector <Double> doubles;
	mutable CrissCross::System::Mutex m;					// All this is saved by another thread

protected:

	static void Dirty ();
	Double const *Find ( char const *ip ) const;
	static bool InUse ();									// The player is connected, or a map still shows all links
	static Mission *JobOf ( std::string const &real );
	static void Readdress ( Mission *mission, std::string const &from, std::string const &to );	// Its text and its links

public:

	Computer *Make ( Computer const *real, std::string const &name, std::string const &owner, std::string const &shown, bool withfiles, bool job );	// Shown = on its pages.  NULL = there is one with that name
	void Remove ( std::string const &ip );					// Waits while the player is connected there

	size_t Count () const { return doubles.size (); }
	bool Is ( char const *ip ) const;
	std::string RealOne ( char const *ip ) const;
	bool Since ( char const *ip, Date &since ) const;

	void Accepted ( Mission *mission );						// One in 24 gets a double
	static void MissionCompleted ( Mission *mission );
	void PlayerConnects ( char const *ip );
	static bool Silent ( Connection const *connection );	// First half of the trace of a double: nothing on Trace_Tracker and map
	bool Caught ( Computer *comp );							// True = everything is done, no police

	void Update ();

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;					// Field "doubles"

};


#endif
