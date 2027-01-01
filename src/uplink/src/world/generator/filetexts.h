/*

  File texts

	What stands in the files that the player copies.  The first copy notes
	in the file whose it is and which text it has, so it always reads the
	same.  Now and then there is something useful in it

  */

#ifndef _included_filetexts_h
#define _included_filetexts_h

#include <string>

class Company;
class Computer;
class Data;
class DataFormat;


class FileTexts
{

public:

	enum { NOTHING, LOGIN, RIVAL, PROTOTYPE, NOTE, JOB, PROOF, PLANT, RECORD };		// Why a file is worth reading. JOB is no hint, only what the client wanted,
																				// PLANT what the client has written, and RECORD one of many of the same kind
	enum { FALSEDOCUMENT, FALSERESEARCH, DEADDROP, NUM_STORIES };				// What a file to plant is for

protected:

	struct Mark_
	{
		std::string company;						// Empty = of nobody
		int seed;
		int hint;
		std::string argument;						// Address,name,code of a login, or the name of a company
	};

	int counter;									// Texts come in turn, so that none is back soon
	int jobcounter;
	int kinds [4];									// How many texts of each kind have been used
	int stories [NUM_STORIES];						// The same for files to plant

protected:

	static bool Parse ( Data const *data, Mark_ &mark );
	static std::string Compose ( Mark_ const &mark );
	static std::string Noise ( std::string const &text, int seed );
	static bool DrawHint ( Company *company, Computer *source, Mark_ &mark );

public:

	FileTexts ();

	static int const LINES = 12;
	static int const COLUMNS = 52;

	static bool Ordinary ( Data const *data );					// Not of a story, a sniffer or the like
	static void Mark ( Data *file, Computer *source );			// Only where nothing is noted yet
	static void MarkNote ( Data *file, Computer *source, std::string const &handle );	// Of the rival agent
	static void MarkProof ( Data *file, std::string const &company, int id, std::string const &handle );	// The order for an attack on the player, see trail.h
	static void MarkPlant ( Data *file, int story, std::string const &target );	// Name of the company that it is for
	static char const *PlantMail ( int story );					// One sentence about such a file
	static std::string Owner ( Data const *data );		// Company that a data file belongs to, empty = none.  An order for an attack is nobody's
	static bool Readable ( Data const *data );					// Neither encrypted nor compressed nor damaged
	static std::string Read ( Data const *data );
	static void Opened ( Data const *data );					// The player has read it
	static int Hint ( Data const *data, std::string &note );	// What "Copy to notes" writes, NOTHING = there is no such button

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;

};


#endif
