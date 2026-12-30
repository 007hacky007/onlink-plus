
#include "stdafx.h"

#include <iostream>

#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/serialise.h"

#include "world/computer/computer.h"
#include "world/computer/recordbank.h"
#include "world/computer/computerscreen/vdpinscreen.h"
#include "world/computer/computerscreen/vsecscreen.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/puzzle.h"

#include "mmgr.h"

#ifdef WIN32
#undef near  // macros of Windows
#undef far
#endif


int VSEC::VSEC1 [32] = {
	41120, 63903, 17442, 61166,
	56492, 63297, 63454, 63467,
	43758, 56525, 46509, 52462,
	9580, 25142, 3683, 37297,
	38505, 27030, 65280, 54326,
	32137, 32013, 41281, 19417,
	34891, 46116, 26758, 19026,
	18464, 42404, 32767, 18433
};

int VSEC::VSEC2 [32] = {
	41120, 63903, 26976, 61166,
	56492, 34602, 63454, 63467,
	21397, 11554, 46509, 2871,
	9580, 25142, 63297, 53768,
	38505, 27030, 45453, 17442,
	32137, 32013, 41281, 3683,
	34891, 46116, 622, 19026,
	2564, 19417, 32767, 18433
};

char VSEC::solution [13];
char VDPIN::generator [9];


int VSEC::getNumBase ( int difficulty )
{

	if ( difficulty < 25 ) return 0;
	if ( difficulty < 75 ) return 1;
	if ( difficulty < 125 ) return 2;
	if ( difficulty < 175 ) return 3;
	if ( difficulty < 250 ) return 4;
	if ( difficulty < 325 ) return 5;
	if ( difficulty < 450 ) return 6;
	return 7;

}

int VSEC::getNumClicks ( int difficulty, int type )
{

	int clicks = getNumBase ( difficulty ) + 3;
	if ( type < 3 ) ++clicks;
	return clicks;

}

int VSEC::gridToPuzzle ( unsigned char *grid )
{

	return ( grid [14] << 1 | grid [13] << 2 | grid [15] | grid [12] << 3 ) |
		   ( grid [10] << 1 | grid [9] << 2 | grid [11] | grid [8] << 3 ) << 4 |
		   ( grid [6] << 1 | grid [5] << 2 | grid [7] | grid [4] << 3 ) << 8 |
		   ( grid [2] << 1 | grid [1] << 2 | grid [3] | grid [0] << 3 ) << 12;

}

void VSEC::setGrid ( unsigned char *grid, int puzzle )
{

	unsigned short bits [16] = { 0x8000, 0x4000, 0x2000, 0x1000, 0x800, 0x400, 0x200, 0x100,
								 0x80, 0x40, 0x20, 0x10, 0x8, 0x4, 0x2, 0x1 };

	for ( int i = 0; i < 16; ++i )
		grid [i] = ( puzzle & bits [i] ) != 0;

}

VsecNeighbours VSEC::getNeighbours ( int tile )
{

	VsecNeighbours result;
	int column = tile % 4;

	result.above = tile < 4 ? tile + 12 : tile - 4;
	result.below = tile < 12 ? tile + 4 : tile - 12;
	result.left = column == 0 ? tile + 3 : tile - 1;
	result.right = column == 3 ? tile - 3 : tile + 1;

	return result;

}

void VSEC::clickTile ( unsigned char *grid, int tile )
{

	VsecNeighbours next = getNeighbours ( tile );

	grid [tile] = !grid [tile];
	grid [next.above] = !grid [next.above];
	grid [next.below] = !grid [next.below];
	grid [next.left] = !grid [next.left];
	grid [next.right] = !grid [next.right];

}

VsecState VSEC::refresh ( unsigned char *odd, unsigned char *grid )
{

	VsecState state;
	state.numodd = 0;
	state.centre = -1;

	int numlit = 0;

	for ( int i = 0; i < 16; ++i ) {

		VsecNeighbours next = getNeighbours ( i );

		odd [i] = 0;
		if ( grid [i] ) ++numlit;

		int sum = grid [i] + grid [next.left] + grid [next.right] + grid [next.above] + grid [next.below];

		if ( sum & 1 ) {
			odd [i] = 1;
			++state.numodd;
		}

		if ( sum == 5 ) state.centre = i;

	}

	if ( numlit != 5 ) state.centre = -1;

	return state;

}

char *VSEC::solvePattern ( int puzzle, int type, int difficulty )
{

	unsigned char odd [16] = { 0 };
	unsigned char grid [16] = { 0 };

	solution [0] = 0;

	if ( puzzle == 0 || puzzle == 0xffff ) return solution;

	int clicks = getNumClicks ( difficulty, type );
	char avoid = type - 2;							// Tiles in this state are not clicked, -1 for none

	setGrid ( grid, puzzle );

	int n = 0;

	do {

		VsecState state = refresh ( odd, grid );
		char tile = state.centre;

		if ( tile != -1 ) {
			solution [n] = tile + 1;
			solution [n + 1] = 0;
			return solution;
		}

		if ( avoid != -1 && state.numodd > 2 ) {

			// Two odd tiles side by side, and one tile next to them that can be clicked

			for ( int i = 0; i < 16; ++i ) {
				if ( odd [i] && avoid != grid [i] ) {

					VsecNeighbours next = getNeighbours ( i );
					int around [4] = { next.left, next.right, next.above, next.below };
					char candidate = -1;
					int other = -1, numother = -1;

					for ( int j = 0; j < 4; ++j ) {
						if ( odd [around [j]] == 1 ) {
							if ( numother != -1 ) goto nextpair;
							numother = around [j];
							if ( avoid != grid [around [j]] ) other = around [j];
						}
						else if ( grid [around [j]] != avoid && candidate == -1 )
							candidate = around [j];
					}

					if ( other != -1 ) {

						next = getNeighbours ( other );
						int beyond [4] = { next.left, next.right, next.above, next.below };

						for ( int j = 0; j < 4; ++j ) {
							if ( beyond [j] == i ) continue;
							if ( odd [beyond [j]] == 1 ) goto nextpair;
							if ( grid [beyond [j]] != avoid && candidate == -1 )
								candidate = beyond [j];
						}

						if ( candidate != -1 ) {
							tile = candidate;
							goto click;
						}

					}

				}
				nextpair:;
			}

		}

		if ( avoid != -1 && state.numodd > 2 ) {

			// A tile that does not spoil anything two steps away

			for ( int i = 0; i < 16; ++i ) {
				if ( odd [i] && avoid != grid [i] ) {

					VsecNeighbours next = getNeighbours ( i );

					char numodd = 0;
					if ( odd [next.left] == 1 ) ++numodd;
					if ( odd [next.right] == 1 ) ++numodd;
					if ( odd [next.above] == 1 ) ++numodd;
					if ( odd [next.below] == 1 ) ++numodd;

					if ( numodd != 4 || state.numodd != 5 ) {

						// Everything two steps away as well

						int column = i % 4;
						int left = column == 0 ? i + 3 : i - 1;
						int right = column == 3 ? i - 3 : i + 1;
						int above = i < 4 ? i + 12 : i - 4;
						int below = i < 12 ? i + 4 : i - 12;
						int leftbelow = left < 12 ? left + 4 : left - 12;
						int leftabove = left < 4 ? left + 12 : left - 4;
						int rightabove = right < 4 ? right + 12 : right - 4;
						int rightbelow = right < 12 ? right + 4 : right - 12;
						int across = column < 2 ? right + 1 : left - 1;
						int down = below < 12 ? below + 4 : below - 12;

						unsigned char list [11];
						int count = 0;

						if ( odd [left] == 1 ) list [count++] = left;
						if ( odd [right] == 1 ) list [count++] = right;
						if ( odd [above] == 1 ) list [count++] = above;
						if ( odd [below] == 1 ) list [count++] = below;
						if ( odd [leftbelow] == 1 ) list [count++] = leftbelow;
						if ( odd [leftabove] == 1 ) list [count++] = leftabove;
						if ( odd [rightabove] == 1 ) list [count++] = rightabove;
						if ( odd [rightbelow] == 1 ) list [count++] = rightbelow;
						if ( odd [across] == 1 ) list [count++] = across;
						if ( odd [down] == 1 ) list [count++] = down;
						list [count] = 0;

						for ( unsigned char *p = list; *p; ++p ) {

							VsecNeighbours far = getNeighbours ( *p );

							char numfree = ( grid [*p] != avoid ) + ( avoid != grid [far.left] ) + ( avoid != grid [far.right] ) +
										   ( avoid != grid [far.above] ) + ( avoid != grid [far.below] );

							int near = 0;
							if ( odd [far.left] == 1 && far.left != i ) ++near;
							if ( odd [far.right] == 1 && far.right != i ) ++near;
							if ( odd [far.above] == 1 && far.above != i ) ++near;
							if ( odd [far.below] == 1 && far.below != i ) ++near;

							if ( near == 0 && numfree == 2 ) goto nexttile;

						}

						tile = i;
						goto click;

					}

				}
				nexttile:;
			}

		}
		else {

			for ( int i = 0; i < 16; ++i ) {
				if ( odd [i] && avoid != grid [i] ) {
					VsecNeighbours next = getNeighbours ( i );
					tile = i;
					goto click;
				}
			}

		}

		{

			// Otherwise the one with the most odd tiles around it

			int bestodd = -1, bestavoid = -1;

			for ( int i = 0; i < 16; ++i ) {
				if ( avoid != grid [i] ) {

					VsecNeighbours next = getNeighbours ( i );

					int numavoid = ( grid [next.left] == avoid ) + ( avoid == grid [next.right] ) +
								   ( avoid == grid [next.below] ) + ( avoid == grid [next.above] );

					int numodd = 0;
					if ( odd [next.left] == 1 ) ++numodd;
					if ( odd [next.right] == 1 ) ++numodd;
					if ( odd [next.above] == 1 ) ++numodd;
					if ( odd [next.below] == 1 ) ++numodd;

					if ( numodd > bestodd || ( numodd == bestodd && numavoid > bestavoid ) ) {
						tile = i;
						bestodd = numodd;
						bestavoid = numavoid;
					}

				}
			}

		}

		if ( tile == -1 ) break;

		click:

		clickTile ( grid, tile );
		solution [n] = tile + 1;
		solution [n + 1] = 0;
		++n;

	} while ( n < clicks );

	solution [0] = 0;
	return NULL;

}

int VSEC::generate ( int difficulty, int type )
{

	int base = getNumBase ( difficulty );

	if ( type == 3 ) {

		int clicks = base + 3;
		if ( clicks > 4 ) clicks -= NumberGenerator::RandomNumber ( base / 2 );

		int puzzle;

		do {

			unsigned char grid [16] = { 0 };

			int tile = NumberGenerator::RandomNumber ( 16 );
			int clicked = 1 << tile;
			clickTile ( grid, tile );

			for ( int i = clicks - 1; i > 0; --i ) {

				int now;

				do {
					tile = NumberGenerator::RandomNumber ( 16 );
					now = clicked | 1 << tile;
				} while ( now == clicked && !grid [tile] );

				clicked = now;
				clickTile ( grid, tile );

			}

			puzzle = gridToPuzzle ( grid );

		} while ( !solvePattern ( puzzle, 3, difficulty ) );

		return puzzle;

	}

	base *= 4;
	base += NumberGenerator::RandomNumber ( 4 );

	if ( type == 2 ) return VSEC2 [base];
	return VSEC1 [base];

}

void VSEC::generateRecord ( Computer *computer )
{

	// The last screen of that kind counts

	VsecScreen *screen;
	bool found = false;

	for ( int i = computer->screens.size (); i > 0 && !found; ) {
		--i;
		if ( computer->screens.valid (i) ) {
			screen = (VsecScreen *) computer->screens.get (i);
			found = ( screen->GetOBJECTID () == OID_VSECSCREEN );
		}
	}

	if ( found ) {

		char code [12];
		UplinkSnprintf ( code, sizeof ( code ), "%d", generate ( screen->difficulty, screen->type ) );

		LogInRecord *record = (LogInRecord *) computer->recordbank.GetRecordFromName ( "vsec" );

		if ( !record ) {
			record = new LogInRecord ();
			record->setName ( "vsec" );
			computer->recordbank.AddRecord ( record );
		}

		record->setPassword ( code );
		record->setSecurity ( screen->type );

	}

}

bool VSEC::isPuzzle ( char const *text )
{

	int puzzle;
	char more;
	return sscanf ( text, "%d%c", &puzzle, &more ) == 1 && puzzle >= 0 && puzzle <= 0xffff;

}

LogInRecord *VSEC::getRecord ( Computer *computer )
{

	computer->Generate ();

	LogInRecord *record = (LogInRecord *) computer->recordbank.GetRecordFromName ( "vsec" );
	if ( !record || !isPuzzle ( record->getPassword () ) ) generateRecord ( computer );
	return (LogInRecord *) computer->recordbank.GetRecordFromName ( "vsec" );

}

char *VDPIN::generate ( int difficulty )
{

	for ( int i = 0; i < 8; ++i )
		generator [i] = NumberGenerator::RandomNumber ( 25 ) + 1;

	return generator;

}

void VDPIN::clickTile ( unsigned char *grid, int tile, int difficulty )
{

	int column = tile % 5;

	// What every number turns into

	unsigned char after [4] = { 1, 2, 3, 0 };

	if ( difficulty < 500 ) {
		if ( difficulty >= 250 ) after [2] = 0;
		else after [1] = 0;
	}

	grid [tile] = after [grid [tile]];
	if ( column > 0 ) grid [tile - 1] = after [grid [tile - 1]];
	if ( column < 4 ) grid [tile + 1] = after [grid [tile + 1]];
	if ( tile < 20 ) grid [tile + 5] = after [grid [tile + 5]];
	if ( tile > 4 ) grid [tile - 5] = after [grid [tile - 5]];

}

bool VDPIN::isCode ( char const *code )
{

	for ( int i = 0; i < 8; ++i )
		if ( code [i] < 1 || code [i] > 25 ) return false;

	return code [8] == 0;

}

void VDPIN::setGrid ( unsigned char *grid, char const *code, int difficulty )
{

	// The other way round

	unsigned char before [4] = { 0, 0, 1, 2 };

	if ( difficulty >= 500 ) before [0] = 3;
	else before [0] = difficulty < 250 ? 1 : 2;

	if ( !isCode ( code ) ) return;

	for ( int i = 0; i < 8; ++i ) {

		int tile = code [i] - 1;
		int column = tile % 5;

		grid [tile] = before [grid [tile]];
		if ( column < 4 ) grid [tile + 1] = before [grid [tile + 1]];
		if ( column > 0 ) grid [tile - 1] = before [grid [tile - 1]];
		if ( tile < 20 ) grid [tile + 5] = before [grid [tile + 5]];
		if ( tile > 4 ) grid [tile - 5] = before [grid [tile - 5]];

	}

}

void VDPIN::generateRecord ( Computer *computer )
{

	// The last screen of that kind counts

	VdpinScreen *screen;
	bool found = false;

	for ( int i = computer->screens.size (); i > 0 && !found; ) {
		--i;
		if ( computer->screens.valid (i) ) {
			screen = (VdpinScreen *) computer->screens.get (i);
			found = ( screen->GetOBJECTID () == OID_VDPINSCREEN );
		}
	}

	if ( found ) {

		char *code = generate ( screen->difficulty );
		LogInRecord *record = (LogInRecord *) computer->recordbank.GetRecordFromName ( "vdpin" );

		if ( !record ) {
			record = new LogInRecord ();
			record->setName ( "vdpin" );
			computer->recordbank.AddRecord ( record );
		}

		record->setPassword ( code );
		record->setSecurity ( screen->difficulty );

	}

}

LogInRecord *VDPIN::getRecord ( Computer *computer )
{

	computer->Generate ();

	LogInRecord *record = (LogInRecord *) computer->recordbank.GetRecordFromName ( "vdpin" );
	if ( !record || !isCode ( record->getPassword () ) ) generateRecord ( computer );
	return (LogInRecord *) computer->recordbank.GetRecordFromName ( "vdpin" );

}
