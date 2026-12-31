/*

  Alerts

	A company that has noticed three hacks of the player within a month is on
	alert for three weeks: its systems are one level higher, an administrator
	looks in more often, and jobs against it pay more.  Afterwards all of that
	is taken back

  */

#ifndef _included_alerts_h
#define _included_alerts_h

#include <map>
#include <string>
#include <vector>

#include <crisscross/mutex.h>

#include "world/date.h"

class AccessLog;
class Computer;
class DataFormat;
class Mission;


class Alerts
{

protected:

	struct Hack
	{
		std::string company;
		Date when;											// Of the visit, not when they have found it
	};

	std::vector <Hack> hacks;
	std::map <std::string, Date> until;						// Those on alert
	mutable CrissCross::System::Mutex m;					// All this is saved by another thread

protected:

	static void Dirty ();
	static bool Busy ( std::string const &company );		// The player has a job there or is inside
	static std::vector <Computer *> ComputersOf ( std::string const &company );
	int Count ( std::string const &company ) const;
	void Forget ( std::string const &company );				// Its hacks
	void Begin ( std::string const &company );
	void End ( std::string const &company );

public:

	size_t Count () const { return until.size (); }
	bool On ( std::string const &company ) const;
	bool Target ( Mission const *mission ) const;			// Of this job
	bool Visit ( char const *ip ) const;					// True = an administrator will look in

	void Noticed ( Computer *comp, AccessLog const *log );	// A suspicious log of the player

	void Update ();

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;					// Field "alerts"

};


#endif
