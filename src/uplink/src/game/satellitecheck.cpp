/*

  Satellite check

	What a test build tells about satellites.  Builds for players leave it
	out

  */

#ifndef MOD_PORT

#include "game/checktools.h"

#include "game/data/satellitedata.h"
#define protected public
#include "world/generator/satellites.h"
#include "interface/taskmanager/traceroute.h"
#undef protected
#include "world/generator/orbits.h"
#include "world/generator/satellitetexts.h"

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
// The world

static Computer *Of ( std::string const &ip )
{

	return At ( ip.c_str () );

}

static int SizeOf ( Computer const *comp )
{

	return game->GetWorld ()->GetCompany ( comp->companyname )->size;

}

static bool OnList ( std::string const &ip )
{

	return game->GetWorld ()->GetVLocation ( ip.c_str () )->listed;

}

static std::string Security ( Computer *comp )
{

	static int const TYPES [] = { SECURITY_TYPE_PROXY, SECURITY_TYPE_FIREWALL, SECURITY_TYPE_ENCRYPTION, SECURITY_TYPE_MONITOR, SECURITY_TYPE_SENTRY };
	static char const *const NAMES [] = { "proxy", "firewall", "encryption", "monitor", "sentry" };
	std::string text;
	for ( int i = 0; i < 5; ++i ) {
		SecuritySystem const *system = comp->security.GetSystemType ( TYPES [i] );
		char part [32];
		UplinkSnprintf ( part, sizeof ( part ), "%s%s %d", text.empty () ? "" : " ", NAMES [i], system ? (int) system->level : 0 );
		if ( system ) text += part;
	}
	return text;

}

static void WorldList ()
{

	static char const *const KINDS [] = { "relay", "weather", "communication", "spy", "lantern", "numbers" };
	static char const *const PLACES [] = { "platform", "polar", "ship", "bunker" };
	static char const *const CONTROLS [] = { "transponder", "camera", "orbit", "power", "memory", "log" };
	Satellites const &sats = TheSatellites ();

	for ( int slot = 0; slot < (int) sats.satellites.size (); ++slot ) {
		Computer const *comp = sats.Comp ( slot );
		std::string controls;
		for ( int i = 0; i < 6; ++i ) if ( Satellites::Controls ( slot ) & 1 << i ) controls += std::string ( controls.empty () ? "" : " " ) + CONTROLS [i];
		printf ( "Driver: check satellite satellite %d;%s;%d;%s;%s;%d;%s;%d\n", slot, KINDS [Satellites::Kind ( slot )], Satellites::Listed ( slot ), controls.c_str (),
				 comp->companyname, SizeOf ( comp ), comp->name, OnList ( comp->ip ) );
	}
	for ( size_t i = 0; i < sats.stations.size (); ++i )
		printf ( "Driver: check satellite ground %s;%s;%d\n", Of ( sats.stations [i] )->name + strlen ( "Ground station " ), Of ( sats.stations [i] )->companyname, OnList ( sats.stations [i] ) );

	for ( size_t i = 0; i < sats.places.size (); ++i ) {
		Satellites::Place const &place = sats.places [i];
		Orbits::Spot const spot ( place.x, place.y );
		float station = 1000, other = 1000;
		for ( size_t j = 0; j < sats.stations.size (); ++j ) station = std::min ( station, Orbits::Distance ( spot, Satellites::SpotOf ( sats.stations [j].c_str () ) ) );
		for ( size_t j = 0; j < sats.places.size (); ++j ) if ( j != i ) other = std::min ( other, Orbits::Distance ( sats.PlaceSpot ( (int) i, START ), sats.PlaceSpot ( (int) j, START ) ) );
		if ( OnList ( place.ip ) != place.known ) printf ( "Driver: check satellite place is on the wrong list\n" );
		printf ( "Driver: check satellite place %s;%d;%s;%s;%d;%.1f;%.1f\n", PLACES [place.kind], place.known, WorldGenerator::IsLand ( (int) spot.x, (int) spot.y ) ? "land" : "sea",
				 Security ( Of ( place.ip ) ).c_str (), SizeOf ( Of ( place.ip ) ), station, other );
	}

}

// From the best station, as somebody who has to go there would choose

static void WorldPasses ()
{

	Satellites const &sats = TheSatellites ();
	for ( int i = 0; i < (int) sats.places.size (); ++i ) {
		double best [3] = { 9999, 9999, 9999 };
		for ( size_t j = 0; j < sats.stations.size (); ++j ) {
			Orbits::Spot const station = Satellites::SpotOf ( sats.stations [j].c_str () ), place = sats.PlaceSpot ( i, START );
			std::vector <std::vector <Orbits::Pass> > all;
			std::vector <Orbits::Pass> together, camera;
			for ( int slot = 0; Satellites::Listed ( slot ); ++slot ) {
				all.push_back ( Passes ( slot, station, place, SATELLITE_LEAST_PASS ) );
				together.insert ( together.end (), all [slot].begin (), all [slot].end () );
				if ( Satellites::Controls ( slot ) & Satellites::CAMERA ) camera.insert ( camera.end (), all [slot].begin (), all [slot].end () );
			}
			double const now [3] = { Wait ( together ), WaitWithout ( all, 0, 6, 2 ), Wait ( camera ) };
			if ( now [0] + now [1] + now [2] < best [0] + best [1] + best [2] ) std::copy ( now, now + 3, best );
		}
		printf ( "Driver: check satellite passes %.1f %.1f %.1f\n", best [0], best [1], best [2] );
	}

}

static bool NoticedOne ( Computer *comp )
{

	std::string const before = ( (LogInRecord *) comp->recordbank.GetRecordFromName ( RECORDBANK_ADMIN ) )->getPassword ();
	AccessLog *log = new AccessLog ();
	log->SetProperties ( &(game->GetWorld ()->date), Me ()->localhost, "PLAYER", LOG_SUSPICIOUS, LOG_TYPE_CONNECTIONOPENED );
	comp->logbank.AddLog ( log );
	comp->CheckForSecurityBreaches ();
	return before != ( (LogInRecord *) comp->recordbank.GetRecordFromName ( RECORDBANK_ADMIN ) )->getPassword ();

}

static bool Names ( char const *text )
{

	Satellites const &sats = TheSatellites ();
	if ( !text ) return false;
	for ( size_t i = 0; i < sats.satellites.size (); ++i ) if ( strstr ( text, sats.satellites [i].ip.c_str () ) ) return true;
	for ( size_t i = 0; i < sats.stations.size (); ++i ) if ( strstr ( text, sats.stations [i].c_str () ) ) return true;
	for ( size_t i = 0; i < sats.places.size (); ++i ) if ( strstr ( text, sats.places [i].ip.c_str () ) ) return true;
	return strstr ( text, STATION_COMPANY ) != NULL;

}

static void Drawn ( char const *what, int count, int found )
{

	printf ( "Driver: check satellite draws %s %d %d\n", what, count, found );

}

static void WorldDraws ()
{

	int found = 0;
	for ( int i = 0; i < 3000; ++i ) {
		Me ()->rating.uplinkrating = 1 + i % 14;
		Mission *mission = MissionGenerator::GenerateMission ();
		if ( !mission ) { --i; continue; }
		if ( Names ( mission->completionA ) || Names ( mission->completionB ) || Names ( mission->completionC ) || Names ( mission->completionD ) || Names ( mission->completionE ) ||
			 Names ( mission->employer ) || Names ( mission->description ) || Names ( mission->GetFullDetails () ) ) ++found;
		int const index = Uplink ()->missions.find ( mission );
		if ( index != -1 ) Uplink ()->RemoveMission ( index )->Deleteme ( true );
	}
	Drawn ( "jobs", 3000, found );

	found = 0;
	for ( int i = 0; i < 300; ++i ) {
		Computer const *target = Relations::Target ( COMPUTER_TYPE_CENTRALMAINFRAME, WorldGenerator::GetRandomCompany (), 71 );
		if ( target && ( Names ( target->ip ) || Names ( target->companyname ) ) ) ++found;
	}
	Drawn ( "contracts", 300, found );

	found = 0;
	for ( int i = 0; i < 20000; ++i ) if ( Names ( WorldGenerator::GetRandomLocation ()->ip ) ) ++found;
	Drawn ( "senders", 20000, found );

	found = 0;
	for ( int i = 0; i < 3000; ++i ) if ( Names ( WorldGenerator::GetRandomComputer ( 0xFFFFF )->ip ) ) ++found;
	Drawn ( "computers", 3000, found );

	found = 0;
	for ( int i = 0; i < 100; ++i ) {
		std::vector <std::string> const way = Traceroute::WayTo ( WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE )->ip );
		for ( size_t j = 0; j < way.size (); ++j )
			if ( TheSatellites ().SlotOf ( way [j].c_str () ) != -1 || TheSatellites ().PlaceOf ( way [j].c_str () ) != -1 ) ++found;
	}
	Drawn ( "ways", 100, found );

	found = 0;
	Prototypes const &prototypes = game->GetWorld ()->plotgenerator.prototypes;
	Prototype const &prototype = Prototypes::Get ( 0 );
	for ( int i = 0; i < 300; ++i ) {
		Computer const *home = prototypes.Home ( prototype );
		if ( home && Names ( home->ip ) ) ++found;
	}
	Drawn ( "prototypes", 300, found );

}

static void Pages ( std::string const &ip )
{

	Computer *comp = Of ( ip );
	RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();
	Route ( comp, 1 );
	remote->SetSecurity ( "admin", 1 );
	int count = 0, opened = 0;
	for ( size_t i = 0; i < comp->screens.size (); ++i ) {
		if ( !comp->screens.valid (i) ) continue;
		++count;
		remote->RunScreen ( (int) i, comp );
		if ( remote->GetInterfaceScreen () && remote->GetInterfaceScreen ()->IsVisible () && remote->GetComputerScreen () == comp->screens.get (i) ) ++opened;
	}
	Leave ();
	printf ( "Driver: check satellite pages %s;%d;%d\n", comp->name, count, opened );

}

static void WorldSteps ( std::string const &step )
{

	Satellites const &sats = TheSatellites ();
	if ( step == "list" )			WorldList ();
	else if ( step == "passes" )	WorldPasses ();
	else if ( step == "draws" )		WorldDraws ();
	else if ( step == "noticed" )	printf ( "Driver: check satellite noticed satellite %d place %d\n", NoticedOne ( sats.Comp ( 1 ) ), NoticedOne ( Of ( sats.places [0].ip ) ) );
	else if ( step == "pages" ) {
		for ( size_t i = 0; i < sats.satellites.size (); ++i ) Pages ( sats.satellites [i].ip );
		for ( size_t i = 0; i < sats.stations.size (); ++i ) Pages ( sats.stations [i] );
		for ( size_t i = 0; i < sats.places.size (); ++i ) Pages ( sats.places [i].ip );
	}

}

// ============================================================================


void SatelliteCheck ( char const *what, char const *step )
{

	std::string const name = what;
	if ( name == "orbits" )			OrbitCheck ( step );
	else if ( name == "world" )		WorldSteps ( step );
	else							printf ( "Driver: check satellite %s is unknown\n", what );

}

#endif
