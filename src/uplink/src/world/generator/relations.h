/*

  Relations

	What companies think of the player, and of each other.  Each ordinary
	company has two partners and two rivals.  It learns of the player only
	by finished traces and by logs that still lead home

  */

#ifndef _included_relations_h
#define _included_relations_h

#include <map>
#include <string>
#include <vector>

#include <crisscross/mutex.h>

#include "world/date.h"

class Company;
class Computer;
class DataFormat;
class Mission;


class Relations
{

public:

	enum { HOSTILE, DISTRUSTS, NEUTRAL, FRIENDLY, TRUSTS };

protected:

	Date nextdecay;
	std::map <std::string, Date> found;				// Companies that have found the player, and when
	mutable CrissCross::System::Mutex m;			// All this is saved by another thread

protected:

	static bool Counts ( Mission const *mission );	// Neither a fine nor part of a story
	static std::vector <std::string> Existing ( std::string const &names );
	static void ChangeAll ( std::vector <std::string> const &names, int amount );

public:

	Relations ();

	static bool Ordinary ( Company const *company );						// Can have partners and rivals
	static void Draw ();													// For every ordinary company without them

	static std::vector <std::string> Partners ( Company const *company );	// Only those that still exist
	static std::vector <std::string> Rivals ( Company const *company );

	static int Level ( Company const *company );
	static void Change ( Company *company, int amount );

	static void Done ( Mission const *mission );
	static void ContractDone ( Company *employer );
	static void Failed ( Mission const *mission );
	static void Discovered ( Computer const *comp );						// Once a day for each company

	void Update ();

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;

};


#endif
