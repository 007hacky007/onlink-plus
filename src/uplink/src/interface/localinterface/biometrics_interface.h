#ifndef _included_biometricsinterface_h
#define _included_biometricsinterface_h

/*

	Biometrics: what the player has collected of people.  Retina samples,
	eyes that are printed already, and recorded voices

  */

#include "interface/localinterface/rows_interface.h"

class Data;
class Person;

// ============================================================================


class BiometricsInterface : public RowsInterface
{

protected:

	enum { SAMPLE, PRINT, VOICE };

	struct Item
	{
		int kind;
		std::string person;
	};

	std::vector <Item> items;						// One for each row

protected:

	void Add ( int kind, Person const *person, std::string const &details );
	void Read ();
	bool HasPictures () const { return true; }
	void Click ( int index, char const *buttonname );

	static int File ( Item const &item );			// Where it begins in the memory of the gateway, -1 = it is not there
	static Person *Speaker ( Data const *data );	// Whose voice it is, NULL = no recording

public:

	BiometricsInterface ();

	int ScreenID () const;

};

#endif
