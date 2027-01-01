#include "stdafx.h"

#include <math.h>

#include <algorithm>

#include "app/app.h"
#include "app/globals.h"

#include "game/data/satellitedata.h"

#include "world/date.h"
#include "world/vlocation.h"
#include "world/generator/orbits.h"

#include "mmgr.h"

static double const GOLDEN = 0.618034;					// Waves in one round.  So the rounds lie evenly beside each other, however many there are
static double const TURN = 6.283185307179586;
static long const DAY = 24 * 60 * 60;
static int const STEP = 10;


// Days since 2000-01-01.  The year begins in March, so that the 29th of February is its last day

static long Days ( int year, int month, int day )
{

	if ( month <= 2 ) --year;
	long const era = year / 400, yearofera = year - era * 400;
	long const dayofyear = ( 153 * ( month + ( month > 2 ? -3 : 9 ) ) + 2 ) / 5 + day - 1;
	return era * 146097 + yearofera * 365 + yearofera / 4 - yearofera / 100 + dayofyear - 730425;

}

long Orbits::Seconds ( Date const *date )
{

	return Days ( date->GetYear (), date->GetMonth (), date->GetDay () ) * DAY + date->GetHour () * 3600L + date->GetMinute () * 60L + date->GetSecond ();

}

void Orbits::SetDate ( Date &date, long seconds )
{

	long const days = seconds / DAY + 730425, rest = seconds % DAY;
	long const era = days / 146097, dayofera = days - era * 146097;
	long const yearofera = ( dayofera - dayofera / 1460 + dayofera / 36524 - dayofera / 146096 ) / 365;
	long const dayofyear = dayofera - ( 365 * yearofera + yearofera / 4 - yearofera / 100 );
	int const month = (int) ( ( 5 * dayofyear + 2 ) / 153 );
	date.SetDate ( (int) ( rest % 60 ), (int) ( rest / 60 % 60 ), (int) ( rest / 3600 ), (int) ( dayofyear - ( 153 * month + 2 ) / 5 + 1 ),
				   month < 10 ? month + 3 : month - 9, (int) ( yearofera + era * 400 + ( month >= 10 ? 1 : 0 ) ) );

}

double Orbits::Delay ( Orbit const &orbit, long seconds )
{

	long const since = seconds - orbit.changed, back = ORBIT_DAYS * DAY;
	double const all = orbit.minutes * 60.0;
	if ( orbit.minutes == 0 || since <= 0 || since >= back + ORBIT_MOVE_SECONDS ) return 0;
	if ( since < ORBIT_MOVE_SECONDS ) return all * since / ORBIT_MOVE_SECONDS;
	return since <= back ? all : all * ( back + ORBIT_MOVE_SECONDS - since ) / ORBIT_MOVE_SECONDS;

}

Orbits::Spot Orbits::Position ( Orbit const &orbit, long seconds )
{

	OrbitDef const &def = SATELLITE_ORBITS [orbit.slot];
	double const rounds = ( seconds - Delay ( orbit, seconds ) ) / def.period + def.offset;
	double const across = ( rounds - floor ( rounds ) ) * VIRTUAL_WIDTH;
	Spot spot;
	spot.x = (float) ( def.direction > 0 || across == 0 ? across : VIRTUAL_WIDTH - across );
	spot.y = (float) ( def.middle + def.height * sin ( TURN * ( GOLDEN * rounds + 3 * def.offset ) ) );
	return spot;

}

static float Across ( float a, float b )
{

	float const way = fabsf ( a - b );
	return std::min ( way, VIRTUAL_WIDTH - way );

}

float Orbits::Distance ( Spot const &a, Spot const &b )
{

	float const x = Across ( a.x, b.x ), y = a.y - b.y;
	return sqrtf ( x * x + y * y );

}

// How far it is from being in reach of both places, or if negative, how deep inside

static float Outside ( Orbits::Orbit const &orbit, Orbits::Spot const &a, Orbits::Spot const &b, float radius, long seconds )
{

	Orbits::Spot const spot = Orbits::Position ( orbit, seconds );
	return std::max ( Orbits::Distance ( spot, a ), Orbits::Distance ( spot, b ) ) - radius;

}

static bool Inside ( Orbits::Orbit const &orbit, Orbits::Spot const &a, Orbits::Spot const &b, float radius, long seconds )
{

	return Outside ( orbit, a, b, radius, seconds ) <= 0;

}

// The second at which it comes in or goes out, between two that differ.  The later side of both

static long Border ( Orbits::Orbit const &orbit, Orbits::Spot const &a, Orbits::Spot const &b, float radius, long before, long after )
{

	bool const was = Inside ( orbit, a, b, radius, before );
	while ( after - before > 1 ) {
		long const middle = ( before + after ) / 2;
		if ( Inside ( orbit, a, b, radius, middle ) == was )	before = middle;
		else													after = middle;
	}
	return after;

}

bool Orbits::NextPass ( Orbit const &orbit, Spot const &a, Spot const &b, float radius, int least, long from, long until, Pass &pass )
{

	// Nothing can happen before it has come as far as it is away from the border, so most seconds need no look

	OrbitDef const &def = SATELLITE_ORBITS [orbit.slot];
	double const across = (double) VIRTUAL_WIDTH / def.period, down = TURN * GOLDEN * def.height / def.period;
	double const fastest = 1.5 * sqrt ( across * across + down * down );				// More while its orbit is being changed
	long now = from;
	while ( now > from - 3600 && Inside ( orbit, a, b, radius, now ) ) now -= STEP;		// It may have begun already

	while ( now < until ) {

		long const next = now + std::max ( STEP, (int) ( Outside ( orbit, a, b, radius, now ) / fastest ) );
		if ( !Inside ( orbit, a, b, radius, next ) ) { now = next; continue; }

		pass.slot = orbit.slot;
		pass.start = Border ( orbit, a, b, radius, now, next );
		long last = next, end = next + STEP;
		while ( Inside ( orbit, a, b, radius, end ) ) {
			last = end;
			end += std::max ( STEP, (int) ( -Outside ( orbit, a, b, radius, end ) / fastest ) );
		}
		pass.end = Border ( orbit, a, b, radius, last, end );
		if ( pass.end > from && pass.start < until && pass.Length () >= least ) return true;
		now = pass.end;

	}
	return false;

}
