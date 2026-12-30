/*

  Retina

	The editors whose eyes open the news database, the samples of eyes in
	the records of people, and the prints that the player still has

  */

#ifndef _included_retina_h
#define _included_retina_h

#include <map>
#include <string>
#include <vector>

#include <crisscross/mutex.h>

#include "world/date.h"

class Computer;
class Data;
class DataFormat;
class Person;


class Retina
{

protected:

	std::vector <std::string> editors;
	std::string editor;								// On duty
	Date nextduty;
	std::map <std::string, Date> prints;			// Until when they are good
	mutable CrissCross::System::Mutex m;			// All this is saved by another thread

protected:

	static bool CanWork ( char const *name );		// Alive, free, and in the archive
	void Fill ();									// Up to the full number of editors
	void Change ();									// Somebody else

public:

	static void Lock ( Computer *comp );				// Whoever comes back needs the eye again
	static Computer *Archive ();					// Whose records come with a sample, can be NULL

	Person *OnDuty ();								// NULL only in a world without people
	void Noticed ();								// Somebody has seen a hack

	static std::string SampleName ( Person const *person );
	static Data *MakeSample ( Person const *person );
	static bool IsSample ( Data const *data );
	static void DownloadSample ( Person const *person );	// Into the memory of the gateway, and tells the player

	static float Speed ( float version );
	void KeepPrint ( Person const *person );
	bool HasPrint ( Person const *person ) const;
	std::vector <std::string> Printed () const;		// Everybody with a print that is still good
	int PrintDays ( Person const *person ) const;	// That are left of it, the last one counts as a whole

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;

};


#endif

