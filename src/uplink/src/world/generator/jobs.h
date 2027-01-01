
/*

  Jobs

	Missions that take their time: consignments that must be changed before
	they depart, traffic that has to be collected, and news.
	What the papers write about them comes some days later

  */

#ifndef _included_jobs_h
#define _included_jobs_h

#include <string>
#include <vector>

#include <crisscross/mutex.h>

#include "world/date.h"

class Company;
class Computer;
class Data;
class DataFormat;
class LanComputer;
class Message;
class Mission;
class News;
class Person;
class Sale;


class Jobs
{

protected:

	struct Story									// Not in the news yet
	{
		Date date;
		std::string headline;
		std::string details;
	};

	std::vector <Story> stories;
	mutable CrissCross::System::Mutex m;				// The list is saved by another thread

	static int forcedkind;							// For the checks of the test build, -1 = random
	static int forcedoffer;

protected:

	void Later ( int days, std::string const &headline, std::string const &details );

	static Sale *FindHardware ( int payment );		// A better piece that fits the gateway, or NULL
	static void SendHardware ( Sale *sale );

	bool IsComplete_Shipping ( Mission *mission, Person *person, Message *message );
	bool IsComplete_Harvest ( Mission *mission, Person *person, Message *message );
	bool IsComplete_News ( Mission *mission, Person *person, Message *message );

	static std::string OtherName ( ::News const *story, std::string const &name );	// Who could stand there instead, or empty
	static void SendStory ( Mission const *mission );								// The file for the player

	static bool HasEnough ( Mission const *mission );					// In the memory of the gateway

	bool IsComplete_Phishing ( Mission *mission, Person *person, Message *message );
	static bool IsList ( Mission const *mission, Data const *file );	// Logins that this client has ordered
	static bool HasList ( Mission const *mission );						// In the memory of the gateway

public:

	static bool Fits ( Mission const *mission, Data const *file );		// Traffic that this client has ordered

	static Mission *Shipping ( Company *employer, int mindifficulty );
	static Computer *HarvestTarget ( Company *employer );				// For tier 4, or NULL
	static Computer *HarvestNetwork ( Company *employer, int level, int &system );	// Level 2 for tier 6, 3 for tier 8
	static int HarvestSystem ( LanComputer *comp, int level );			// That tools of this version can get to, or -1
	static Mission *Harvest ( Company *employer, Computer *target, int system, int mindifficulty );
	static Mission *News ( Company *employer, int mindifficulty );

	static void Accepted ( Mission *mission );		// By the player.  Sets the due date and what belongs to it
	bool IsComplete ( Mission *mission, Person *person, Message *message );

	static bool InUse ( int TYPE, char const *completionA, char const *completionB );	// By any mission, NULL = does not matter

	static bool IsOffered ( int TYPE, char const *completionB );		// On the list, and not accepted yet

	static void SnifferFound ( std::string const &ip, int system );

	static Computer *PhishingTarget ( Company *employer, bool big );	// A name server.  For tier 4, or a big company for tier 6
	static Mission *Phishing ( Company *employer, Computer *nameserver, int mindifficulty );
	static int LoginsOrdered ( std::string const &server );				// By a job of the player, 0 = none
	static void PageFound ( std::string const &server );

	void Update ();

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;

	// For the checks of the test build

	static void Force ( int kind, int offer ) { forcedkind = kind; forcedoffer = offer; }

};


#endif
