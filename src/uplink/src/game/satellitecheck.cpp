/*

  Satellite check

	What a test build tells about satellites.  Builds for players leave it
	out

  */

#ifndef MOD_PORT

#include "game/checktools.h"

#include "game/data/satellitedata.h"
#include "world/generator/orbits.h"

static long const DAYS60 = 60 * 86400L;
static long const START = 638323200L;					// 2020-03-24, when a game begins


// ============================================================================
// Orbits

static float Nearest ()
{

	return SATELLITE_RADIUS * SATELLITE_HOLD [0] / 100.0f;

}

// All passes of one satellite in 60 days

static std::vector <Orbits::Pass> Passes ( int slot, Orbits::Spot const &a, Orbits::Spot const &b, int least )
{

	std::vector <Orbits::Pass> passes;
	Orbits::Orbit const orbit ( slot );
	Orbits::Pass pass;
	for ( long from = START; Orbits::NextPass ( orbit, a, b, Nearest (), least, from, START + DAYS60, pass ); from = pass.end ) passes.push_back ( pass );
	return passes;

}

// Longest time without one, in hours

static double Wait ( std::vector <Orbits::Pass> const &passes )
{

	std::vector <long> starts;
	for ( size_t i = 0; i < passes.size (); ++i ) starts.push_back ( passes [i].start );
	starts.push_back ( START + DAYS60 );
	std::sort ( starts.begin (), starts.end () );
	long longest = 0, last = START;
	for ( size_t i = 0; i < starts.size (); ++i ) {
		longest = std::max ( longest, starts [i] - last );
		last = std::max ( last, starts [i] );
	}
	return longest / 3600.0;

}

// The same when any one or two of these satellites are gone

static double WaitWithout ( std::vector <std::vector <Orbits::Pass> > const &all, int first, int last, int lost )
{

	double longest = 0;
	for ( int i = first; i <= last; ++i )
		for ( int j = lost == 2 ? i + 1 : i; j <= ( lost == 2 ? last : i ); ++j ) {
			std::vector <Orbits::Pass> left;
			for ( int slot = first; slot <= last; ++slot )
				if ( slot != i && slot != j ) left.insert ( left.end (), all [slot].begin (), all [slot].end () );
			longest = std::max ( longest, Wait ( left ) );
		}
	return longest;

}

static double Mean ( std::vector <Orbits::Pass> const &passes )
{

	double all = 0;
	for ( size_t i = 0; i < passes.size (); ++i ) all += passes [i].Length ();
	return passes.empty () ? 0 : all / passes.size () / 60;

}

static StationDef const *Stations ( int map )
{

	return map ? SATELLITE_STATIONS_DEFCON : SATELLITE_STATIONS;

}

static void CheckStations ( int map )
{

	for ( int i = 0; i < NUM_STATIONS; ++i )
		for ( int slot = 0; slot < 7; ++slot ) {
			Orbits::Spot const spot ( (float) Stations ( map ) [i].x, (float) Stations ( map ) [i].y );
			std::vector <Orbits::Pass> const passes = Passes ( slot, spot, spot, 0 );
			long longest = 0;
			for ( size_t j = 0; j < passes.size (); ++j ) longest = std::max ( longest, passes [j].Length () );
			printf ( "Driver: check satellite station %d %d %d %.1f %.1f %.1f\n", map, i, slot,
					 Wait ( Passes ( slot, spot, spot, SATELLITE_LEAST_PASS ) ), longest / 60.0, Mean ( passes ) );
		}

}

static void CheckPlaces ( int map )
{

	int const POINTS = 300;
	double any = 0, without = 0, cameras = 0, fewcameras = 0;
	std::vector <Orbits::Pass> far;

	srand ( 14 );
	for ( int i = 0; i < POINTS; ++i ) {

		StationDef const &station = Stations ( map ) [i % NUM_STATIONS];
		Orbits::Spot const from ( (float) station.x, (float) station.y );
		Orbits::Spot place;
		do {
			place.x = from.x + rand () % 91 - 45;
			place.y = from.y + rand () % 91 - 45;
		} while ( Orbits::Distance ( from, place ) > 45 || place.y < 5 || place.y > 310 );

		std::vector <std::vector <Orbits::Pass> > all;
		std::vector <Orbits::Pass> together, camera;
		for ( int slot = 0; slot < 7; ++slot ) {
			all.push_back ( Passes ( slot, from, place, SATELLITE_LEAST_PASS ) );
			together.insert ( together.end (), all [slot].begin (), all [slot].end () );
			if ( slot >= 4 ) camera.insert ( camera.end (), all [slot].begin (), all [slot].end () );
		}
		if ( Orbits::Distance ( from, place ) >= 30 ) far.insert ( far.end (), together.begin (), together.end () );
		any = std::max ( any, Wait ( together ) );
		without = std::max ( without, WaitWithout ( all, 0, 6, 2 ) );
		cameras = std::max ( cameras, Wait ( camera ) );
		fewcameras = std::max ( fewcameras, WaitWithout ( all, 4, 6, 1 ) );

	}
	printf ( "Driver: check satellite places %d %d %.1f %.1f %.1f %.1f %.1f\n", map, POINTS, any, without, cameras, fewcameras, Mean ( far ) );

}

static void CheckDates ()
{

	int wrong = 0, count = 0;
	Date date;
	date.SetDate ( 0, 0, 0, 1, 3, 2000 );
	long expected = 60 * 86400L;								// January and February of a leap year
	for ( ; expected < 30 * 365 * 86400L; expected += 12345 * 60L, ++count ) {
		Date back;
		Orbits::SetDate ( back, expected );
		if ( Orbits::Seconds ( &back ) != expected || ( date.GetYear () == back.GetYear () && !date.Equal ( &back ) ) ) ++wrong;
		date.AdvanceMinute ( 12345 );
	}
	printf ( "Driver: check satellite dates %d wrong of %d\n", wrong, count );

}

static void CheckShift ()
{

	float most = 0;
	for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) {
		Orbits::Orbit orbit ( slot );
		orbit.changed = START + 100;
		orbit.minutes = slot % 2 ? 20 : -20;
		for ( long i = START; i < START + 4 * 86400L; ++i )
			most = std::max ( most, Orbits::Distance ( Orbits::Position ( orbit, i ), Orbits::Position ( orbit, i + 1 ) ) );
	}

	// A pass two days later comes so much later, one after five days at its old time

	StationDef const &station = SATELLITE_STATIONS [0];
	Orbits::Spot const spot ( (float) station.x, (float) station.y );
	Orbits::Orbit const before ( 0 );
	Orbits::Orbit orbit ( 0 );
	orbit.changed = START;
	orbit.minutes = 20;
	Orbits::Pass first, second;
	long moved [2];
	for ( int i = 0; i < 2; ++i ) {
		long const from = START + ( i ? 5 : 2 ) * 86400L;
		Orbits::NextPass ( before, spot, spot, Nearest (), SATELLITE_LEAST_PASS, from, from + 86400L, first );
		Orbits::NextPass ( orbit, spot, spot, Nearest (), SATELLITE_LEAST_PASS, first.start + 1, from + 86400L, second );
		moved [i] = second.start - first.start;
	}
	printf ( "Driver: check satellite shift %.2f %ld %ld\n", most, moved [0], moved [1] );

}

static void OrbitCheck ( std::string const &step )
{

	std::string const name = step.substr ( 0, step.find ( ':' ) );
	long const value = step.find ( ':' ) == std::string::npos ? 0 : atol ( step.substr ( step.find ( ':' ) + 1 ).c_str () );

	if ( name == "position" )
		for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) {
			Orbits::Spot const spot = Orbits::Position ( Orbits::Orbit ( slot ), value );
			printf ( "Driver: check satellite position %ld %d: %.2f %.2f\n", value, slot, spot.x, spot.y );
		}
	else if ( name == "dates" )		CheckDates ();
	else if ( name == "shift" )		CheckShift ();
	else if ( name == "stations" )	CheckStations ( (int) value );
	else if ( name == "places" )	CheckPlaces ( (int) value );

}

// ============================================================================


void SatelliteCheck ( char const *what, char const *step )
{

	std::string const name = what;
	if ( name == "orbits" )			OrbitCheck ( step );
	else							printf ( "Driver: check satellite %s is unknown\n", what );

}

#endif
