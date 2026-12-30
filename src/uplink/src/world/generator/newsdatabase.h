/*

  News Database

	The International News Database.  Everybody can read the news there, and
	editors change them.  The stories are those of Uplink's news page, there
	is no second list

  */

#ifndef _included_newsdatabase_h
#define _included_newsdatabase_h

#include <string>

class Computer;
class Data;
class News;

#define COMPUTERNAME_NEWSDATABASE		"International News Database"


class NewsDatabase
{

public:

	static void Ensure ();										// Makes the database, if the world has none

	// Headlines can come twice, the time tells them apart

	static std::string Stamp ( News const *story );
	static News *Find ( char const *headline, char const *stamp );	// Only the first letters of the headline are needed

	static bool CanBeEdited ( News const *story );				// Not when a plot has written it
	static std::string NameIn ( News const *story );			// The person or company that it is about, or empty

	static bool Withdraw ( News *story );
	static bool ChangeName ( News *story, char const *newname );	// Only to somebody who exists
	static std::string Replaced ( std::string text, std::string const &from, std::string const &to );

	// A story in a file

	static Data *MakeFile ( char const *title, char const *headline, char const *text );
	static bool IsStory ( Data const *data );
	static std::string Headline ( Data const *data );
	static bool Submit ( Data const *story );					// Not a second time

};

void generateNewsDatabaseScreens ( Computer *comp );


#endif

