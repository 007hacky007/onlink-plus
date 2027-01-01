/*

  Pictures

	What a satellite sees: a piece of the world map from above, with grain
	and lines.  A file only holds where it was taken, the picture itself is
	drawn from that, so it is always the same one

  */

#ifndef _included_pictures_h
#define _included_pictures_h

#include <string>

class Data;


class Pictures
{

public:

	static int const LINES = 60;							// Of an ordinary picture
	static int const COLUMNS = 128;
	enum { NOTHING, PLATFORM, POLAR, SHIP, BUNKER };		// What there is to see.  One more than in Satellites

	static std::string Contents ( float x, float y, int detail, int subject, float subjectx = 0, float subjecty = 0 );		// Detail 2 has twice as many lines and columns
	static bool IsPicture ( Data const *file );				// That can be looked at
	static bool Shows ( Data const *file, float x, float y );
	static int Subject ( Data const *file );
	static bool ShowsSubject ( Data const *file, int subject, float x, float y, float within );		// It was there, or so near
	static std::string MarkOf ( Data const *file );			// What else there is to see, see secrets.h
	static long TakenAt ( Data const *file );				// Second of the game, 0 = unknown

	// Only so many of the LINES, the others are black.  Or a strip of it, from "first" on, into the whole rectangle

	static void Draw ( char const *contents, int x, int y, int w, int h, int lines );
	static void DrawStrip ( char const *contents, int x, int y, int w, int h, int first, int count );
	static unsigned char const *Pixels ( char const *contents, int &columns, int &rows );		// Light from 0 to 255, until the next call

};


#endif
