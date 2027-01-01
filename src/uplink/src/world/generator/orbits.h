/*

  Orbits

	Where a satellite is, and when it passes two places at once.  All of it
	follows from the date alone: nothing is counted, so a jump of the clock
	does no harm.  Knows nothing about the rest of the game

  */

#ifndef _included_orbits_h
#define _included_orbits_h

class Date;


class Orbits
{

public:

	struct Orbit										// Of one satellite, and how somebody has changed it
	{
		int slot;
		long changed;									// Seconds
		int minutes;									// That it passes later, 0 = as it should
		Orbit ( int newslot = 0 ) : slot (newslot), changed (0), minutes (0) {}
	};

	struct Pass
	{
		int slot;
		long start, end;
		long Length () const { return end - start; }
	};

	struct Spot
	{
		float x, y;
		Spot ( float newx = 0, float newy = 0 ) : x (newx), y (newy) {}
	};

public:

	static long Seconds ( Date const *date );			// Since 2000
	static void SetDate ( Date &date, long seconds );

	static double Delay ( Orbit const &orbit, long seconds );		// Seconds that it is late at that time
	static Spot Position ( Orbit const &orbit, long seconds );
	static float Distance ( Spot const &a, Spot const &b );			// The left edge of the map lies next to the right one

	// The first one that ends after "from" and begins before "until", with both places within the radius for at least so long

	static bool NextPass ( Orbit const &orbit, Spot const &a, Spot const &b, float radius, int least, long from, long until, Pass &pass );

};


#endif
