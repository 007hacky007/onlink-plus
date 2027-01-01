/*

  Secrets

	What can be found in the sky, by whoever looks around: the code in the
	digits of the number station, the messages in LANTERN, and pictures of
	others that show too much.  No job needs any of it

  */

#ifndef _included_secrets_h
#define _included_secrets_h

#include <string>

#include <crisscross/mutex.h>

class Data;
class DataFormat;


class Secrets
{

protected:

	struct Tip											// A consignment that somebody wants.  One at a time
	{
		std::string number, receiver, city;				// Empty = there is none
		int sum;
		long picture;									// When the last one was taken that has told one
		Tip () : sum (0), picture (0) {}
	};

	Tip tip;
	bool filled;										// The memory of LANTERN
	std::string told;									// The prototype in its last entry, empty = none yet
	mutable CrissCross::System::Mutex m;				// All this is saved by another thread

protected:

	static void Dirty ();
	static std::string Contents ( int kind, std::string const &note, std::string const &text );
	void Fill ();
	void LastEntry ();
	void CheckTip ();

public:

	Secrets ();

	static std::string Digits ();						// What the number station reads
	static void NewPictures ( int slot );				// In the memory of a satellite, for the old ones

	static bool IsText ( Data const *file );
	static std::string TextOf ( Data const *file );
	int Hint ( Data const *file, std::string &note ) const;		// As in FileTexts
	void Opened ( Data const *file );					// The player has looked at it

	void Daily ();
	void Update ();										// Every second of the game

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;

};

Secrets &TheSecrets ();


#endif
