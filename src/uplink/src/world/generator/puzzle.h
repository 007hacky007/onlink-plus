
/*

  Puzzle

	The two puzzles that protect some computers.  Both have a grid of tiles,
	and a click on a tile changes its neighbours as well

  */

#ifndef _included_puzzle_h
#define _included_puzzle_h


class Computer;
class LogInRecord;


// Lights on a grid of 4 x 4 that has no border.  All have to be on, or all off


struct VsecNeighbours
{
	int above;
	int below;
	int left;
	int right;
};

struct VsecState
{
	int numodd;										// Tiles that are lit an odd number of times
	int centre;										// The click that solves it, or -1
};


class VSEC
{

public:

	static int VSEC1 [32];							// Four grids for every step of difficulty
	static int VSEC2 [32];
	static char solution [13];						// Tiles to click, counted from 1

public:

	static int getNumBase   ( int difficulty );
	static int getNumClicks ( int difficulty, int type );

	static int  gridToPuzzle ( unsigned char *grid );
	static void setGrid      ( unsigned char *grid, int puzzle );

	static VsecNeighbours getNeighbours ( int tile );
	static void clickTile ( unsigned char *grid, int tile );
	static VsecState refresh ( unsigned char *odd, unsigned char *grid );

	static char *solvePattern ( int puzzle, int type, int difficulty );		// NULL if it did not find a way
	static int   generate     ( int difficulty, int type );

	static bool isPuzzle      ( char const *text );				// One from a saved game can be anything
	static void generateRecord ( Computer *computer );			// Does nothing without such a screen
	static LogInRecord *getRecord ( Computer *computer );		// Made again when it is lost or broken. NULL without such a screen

};


// Numbers on a grid of 5 x 5


class VDPIN
{

public:

	static char generator [9];						// Tiles to click, counted from 1

public:

	static char *generate ( int difficulty );

	static void clickTile ( unsigned char *grid, int tile, int difficulty );
	static void setGrid   ( unsigned char *grid, char const *code, int difficulty );
	static bool isCode    ( char const *code );					// One from a saved game can be anything

	static void generateRecord ( Computer *computer );			// Does nothing without such a screen
	static LogInRecord *getRecord ( Computer *computer );		// Made again when it is lost or broken. NULL without such a screen

};


#endif
