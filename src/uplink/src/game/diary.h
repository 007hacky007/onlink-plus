
/*

  Diary

	Writes down what happens in a game, so that somebody can see later how it
	was to play: jobs, money, visits, mails, opinions.  It is written only
	when the folder "diary" is beside the folder with the saved agents, and
	it stays on this computer.  A copy of the saved agent joins it each week

  */

#ifndef _included_diary_h
#define _included_diary_h

#include <string>

class Company;
class Connection;
class Mission;


class Diary
{

protected:

	static std::string folder;								// Empty = nothing is written
	static std::string agent;

	static void Day ();
	static void Copy ();									// Of the saved agent

public:

	static bool On () { return !folder.empty (); }

	static void Start ( bool newagent );					// When the player is known
	static void Stop ();

	static void Write ( char const *kind, std::string const &text );

	static void Taken ( Mission const *mission );
	static void Money ( int amount, char const *reason );
	static void Opinion ( Company const *company, int amount );
	static void VisitBegins ();
	static void VisitEnds ( Connection const *connection );

	static void Update ();

};


#endif
