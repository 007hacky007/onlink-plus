/*

  Satellite check

	What a test build tells about satellites.  Builds for players leave it
	out

  */

#ifndef MOD_PORT

#include <math.h>

#include <GL/gl.h>

#include "stdafx.h"

#include "eclipse.h"
#include "interface/localinterface/localinterfacescreen.h"
#include "interface/localinterface/worldmap/rectangle.h"

#define protected public
#include "interface/localinterface/worldmap/worldmap_interface.h"
#undef protected

#include "game/checktools.h"

#include "interface/localinterface/hud_interface.h"
#include "interface/localinterface/localinterface.h"

#include "game/data/satellitedata.h"
#define protected public
#include "world/generator/satellites.h"
#include "interface/taskmanager/traceroute.h"
#include "interface/taskmanager/sdrtuner.h"
#include "interface/localinterface/worldmap/satellitemap.h"
#include "interface/localinterface/worldmap/worldmap_layout.h"
#undef protected
#include "world/generator/orbits.h"
#include "world/generator/satellitetexts.h"
#include "world/computer/computerscreen/messagescreen.h"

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

// Nobody fills them: no ordinary files and visitors, however long they wait

static void WorldQuiet ()
{

	Satellites const &sats = TheSatellites ();
	std::vector <std::string> all = sats.stations;
	for ( size_t i = 0; i < sats.satellites.size (); ++i ) all.push_back ( sats.satellites [i].ip );
	for ( size_t i = 0; i < sats.places.size (); ++i ) all.push_back ( sats.places [i].ip );
	int files = 0, logs = 0;
	for ( size_t i = 0; i < all.size (); ++i ) {
		Computer *comp = Of ( all [i] );
		int const before = comp->databank.NumDataFiles (), logsbefore = comp->logbank.logs.used ();
		for ( int j = 0; j < 5000; ++j ) comp->Update ();
		files += comp->databank.NumDataFiles () - before;
		logs += comp->logbank.logs.used () - logsbefore;
	}
	printf ( "Driver: check satellite quiet %d files, %d logs\n", files, logs );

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
	else if ( step == "quiet" )		WorldQuiet ();
	else if ( step == "noticed" )	printf ( "Driver: check satellite noticed satellite %d place %d\n", NoticedOne ( sats.Comp ( 1 ) ), NoticedOne ( Of ( sats.places [0].ip ) ) );
	else if ( step == "pages" ) {
		for ( size_t i = 0; i < sats.satellites.size (); ++i ) Pages ( sats.satellites [i].ip );
		for ( size_t i = 0; i < sats.stations.size (); ++i ) Pages ( sats.stations [i] );
		for ( size_t i = 0; i < sats.places.size (); ++i ) Pages ( sats.places [i].ip );
	}

}

// ============================================================================
// The line

static long Now ()
{

	return Orbits::Seconds ( &(game->GetWorld ()->date) );

}

static void SetClock ( long seconds )
{

	Orbits::SetDate ( game->GetWorld ()->date, seconds );

}

static void GiveLogin ( Computer *comp )
{

	Me ()->GiveOrRemoveCode ( comp->ip, RECORDBANK_ADMIN, ( (LogInRecord *) comp->recordbank.GetRecordFromName ( RECORDBANK_ADMIN ) )->getPassword () );

}

static Connection *Line ()
{

	return Me ()->GetConnection ();

}

struct Chosen
{
	int station, slot, place;
	Orbits::Pass pass;
};

// The next pass that fits, station alone or with a place

static Chosen Choose ( bool withplace, int version )
{

	Satellites const &sats = TheSatellites ();
	Chosen best;
	best.station = -1;
	long const from = Now () + 1000;
	for ( int station = 0; station < NUM_STATIONS; ++station )
		for ( int slot = 0; Satellites::Listed ( slot ); ++slot )
			for ( int place = 0; place < ( withplace ? (int) sats.places.size () : 1 ); ++place ) {
				if ( withplace && ( !( Satellites::Controls ( slot ) & Satellites::TRANSPONDER ) || !sats.places [place].known ) ) continue;
				Orbits::Spot const here = sats.ReceiverSpot ( station ), there = withplace ? sats.PlaceSpot ( place, from ) : here;
				Orbits::Pass pass;
				if ( !Orbits::NextPass ( sats.satellites [slot].orbit, here, there, Satellites::HoldOf ( version ), SATELLITE_LEAST_PASS, from, from + 86400, pass ) ) continue;
				if ( pass.start < from || ( best.station != -1 && pass.start >= best.pass.start ) ) continue;
				best.station = station;
				best.slot = slot;
				best.place = withplace ? place : -1;
				best.pass = pass;
			}
	return best;

}

static void GiveMoney ()
{

	if ( Me ()->GetBalance () < 20000 ) Me ()->ChangeBalance ( 20000, "Test" );

}

static bool OpenTo ( Chosen const &chosen, bool hop = true )
{

	Satellites const &sats = TheSatellites ();
	if ( Line ()->Connected () ) Line ()->Disconnect ();
	Line ()->Reset ();
	if ( hop ) Line ()->AddVLocation ( IP_INTERNIC );
	Line ()->AddVLocation ( sats.stations [chosen.station].c_str () );
	Line ()->AddVLocation ( sats.satellites [chosen.slot].ip.c_str () );
	Me ()->SaveConnection ();
	return Routes::Open ();

}

// Rented, locked and connected, twenty seconds after the rise

static Chosen Visit ( bool withplace, int version, bool open = true )
{

	GiveMoney ();
	Chosen const chosen = Choose ( withplace, version );
	SetClock ( chosen.pass.start + 20 );
	TheSatellites ().RentPass ( chosen.station, chosen.slot, Now () );
	TheSatellites ().Lock ( chosen.station, chosen.slot, version );
	if ( open ) OpenTo ( chosen );
	return chosen;

}

static std::string Page ( bool title )
{

	MessageScreen const *page = (MessageScreen *) At ( IP_LOCALHOST )->GetComputerScreen ( 23 );
	return !page ? "" : title ? page->maintitle : page->textmessage;

}

static int LogsIn ( std::string const &ip )
{

	return Of ( ip )->logbank.logs.used ();

}

static void LinkRefuse ( std::string const &what )
{

	Satellites &sats = TheSatellites ();
	GiveMoney ();
	Chosen const chosen = Choose ( false, 1 );
	SetClock ( chosen.pass.start + 20 );
	sats.Unlock ();
	if ( what == "nolock" ) sats.RentPass ( chosen.station, chosen.slot, Now () );
	if ( what != "nolock" ) sats.Lock ( chosen.station, chosen.slot, 1 );

	std::string const station = sats.stations [chosen.station], satellite = sats.satellites [chosen.slot].ip, place = sats.places [0].ip;
	std::vector <std::string> way ( 1, IP_INTERNIC );
	if ( what == "place" || what == "saved" ) way.push_back ( place );
	else if ( what == "between" ) way.push_back ( satellite );
	else { way.push_back ( station ); way.push_back ( satellite ); }
	if ( what == "hop" ) way.push_back ( IP_ACADEMICDATABASE );

	int const before = LogsIn ( IP_INTERNIC ) + LogsIn ( station ) + LogsIn ( satellite ) + LogsIn ( place );
	Line ()->Reset ();
	for ( size_t i = 0; i < way.size (); ++i ) Line ()->AddVLocation ( way [i].c_str () );
	if ( what == "saved" ) {
		Me ()->SaveConnection ();
		Line ()->Reset ();
		Me ()->LoadConnection ();
	}
	Routes::Open ();
	int const after = LogsIn ( IP_INTERNIC ) + LogsIn ( station ) + LogsIn ( satellite ) + LogsIn ( place );
	printf ( "Driver: check satellite refused %s: %s;%s;%d new logs;%s\n", what.c_str (), Page ( false ).c_str (), Me ()->IsConnected () ? "open" : "closed", after - before,
			 Line ()->GetSize () == (int) way.size () + 1 ? "route stays" : "route is gone" );
	Line ()->Reset ();

}

static void LinkMap ()
{

	Satellites const &sats = TheSatellites ();
	Line ()->Reset ();
	Line ()->AddOrRemoveVLocation ( sats.places [0].ip.c_str () );
	printf ( "Driver: check satellite map place: %s\n", Line ()->GetSize () == 1 ? sats.RefusesOnMap ( Line (), sats.places [0].ip.c_str () ).c_str () : "added" );
	Line ()->AddOrRemoveVLocation ( sats.satellites [0].ip.c_str () );
	Line ()->AddOrRemoveVLocation ( IP_INTERNIC );
	printf ( "Driver: check satellite map behind: %s\n", Line ()->GetSize () == 2 ? sats.RefusesOnMap ( Line (), IP_INTERNIC ).c_str () : "added" );
	Line ()->Reset ();

}

static void LinkRent ()
{

	Satellites &sats = TheSatellites ();
	GiveMoney ();
	Chosen const chosen = Choose ( false, 1 );
	int const before = Me ()->GetBalance ();
	bool const rented = sats.RentPass ( chosen.station, chosen.slot, chosen.pass.start + 20 ), again = sats.RentPass ( chosen.station, chosen.slot, chosen.pass.start + 20 );
	int const paid = before - Me ()->GetBalance ();
	SetClock ( chosen.pass.start + 20 );
	sats.Lock ( chosen.station, chosen.slot, 1 );
	std::string const station = sats.stations [chosen.station], satellite = sats.satellites [chosen.slot].ip;
	int const logs [3] = { LogsIn ( IP_INTERNIC ), LogsIn ( station ), LogsIn ( satellite ) };
	bool const open = OpenTo ( chosen );
	printf ( "Driver: check satellite rent %d credits;%s;%s;%s;logs: hop %d station %d satellite %d\n", rented ? paid : -1, again ? "twice" : "twice is not possible", open && Me ()->IsConnected () ? "open" : "closed",
			 game->GetInterface ()->GetRemoteInterface ()->GetComputerScreen ()->GetOBJECTID () == OID_USERIDSCREEN ? "login page" : "other page",
			 LogsIn ( IP_INTERNIC ) - logs [0], LogsIn ( station ) - logs [1], LogsIn ( satellite ) - logs [2] );
	Leave ();

}

static void LinkCut ( int version )
{

	Satellites &sats = TheSatellites ();
	Chosen const chosen = Visit ( false, version );
	Line ()->traceinprogress = true;
	int warned = -1;
	while ( Me ()->IsConnected () && Now () < chosen.pass.end + 600 ) {
		SetClock ( Now () + 1 );
		int const left = sats.SecondsLeft ();
		sats.Update ();
		if ( sats.warned && warned == -1 ) warned = left;
	}
	printf ( "Driver: check satellite cut %d: warned at %d s;%.2f;%s;%s\n", version, warned, Orbits::Distance ( sats.Position ( chosen.slot, Now () ), sats.ReceiverSpot ( chosen.station ) ),
			 Page ( true ).c_str (), Line ()->TraceInProgress () ? "trace" : "no trace" );

}

static void LinkPlace ()
{

	Satellites &sats = TheSatellites ();
	Chosen const chosen = Visit ( true, 1 );
	std::string const satellite = sats.satellites [chosen.slot].ip, place = sats.places [chosen.place].ip;
	bool const open = sats.OpenLink ( place.c_str () ) && sats.LinePlace () == chosen.place;
	bool const login = game->GetInterface ()->GetRemoteInterface ()->GetComputerScreen ()->GetOBJECTID () == OID_USERIDSCREEN;
	bool bounced = false, from = false;
	LogBank const &up = Of ( satellite )->logbank, &down = Of ( place )->logbank;
	for ( size_t i = 0; i < up.logs.size (); ++i ) if ( up.logs.valid (i) && up.logs.get (i)->TYPE == LOG_TYPE_BOUNCE && place == up.logs.get (i)->data1 ) bounced = true;
	for ( size_t i = 0; i < down.logs.size (); ++i ) if ( down.logs.valid (i) && down.logs.get (i)->TYPE == LOG_TYPE_CONNECTIONOPENED && satellite == down.logs.get (i)->fromip ) from = true;
	Leave ();
	Me ()->LoadConnection ();
	printf ( "Driver: check satellite place %s;%s;%s;%s;%s\n", open ? "open" : "closed", login ? "login page" : "other page", from ? "from the satellite" : "from elsewhere", bounced ? "bounce logged" : "no bounce",
			 satellite == Line ()->GetTarget () ? "route ends with the satellite" : "other route" );
	Line ()->Reset ();

}

static void LinkHop ()
{

	// Two with a transponder over the same two places, for a minute at least

	Satellites &sats = TheSatellites ();
	GiveMoney ();
	float const radius = Satellites::HoldOf ( 3 );
	for ( int station = 0; station < NUM_STATIONS; ++station )
		for ( int place = 0; place < (int) sats.places.size (); ++place )
			for ( int one = 0; one < 7; ++one )
				for ( int two = 0; two < 7; ++two ) {
					if ( one == two || one == 4 || one == 5 || two == 4 || two == 5 ) continue;
					Orbits::Spot const here = sats.ReceiverSpot ( station ), there = sats.PlaceSpot ( place, Now () );
					if ( Orbits::Distance ( here, there ) > 50 ) continue;
					Orbits::Pass first, second;
					if ( !Orbits::NextPass ( sats.satellites [one].orbit, here, there, radius, SATELLITE_LEAST_PASS, Now () + 1000, Now () + 86400, first ) ||
						 !Orbits::NextPass ( sats.satellites [two].orbit, here, there, radius, SATELLITE_LEAST_PASS, first.start, first.end, second ) ) continue;
					long const both = std::max ( first.start, second.start );
					if ( std::min ( first.end, second.end ) - both < 60 ) continue;

					SetClock ( both + 10 );
					Chosen chosen;
					chosen.station = station;
					chosen.slot = one;
					chosen.place = place;
					sats.RentPass ( station, one, Now () );
					sats.Lock ( station, one, 3 );
					OpenTo ( chosen );
					sats.OpenLink ( sats.places [place].ip.c_str () );
					Line ()->traceinprogress = true;
					Line ()->traceprogress = 1;

					sats.RentPass ( station, two, Now () );
					printf ( "Driver: check satellite hop without login: %s\n", sats.CanHopTo ( two ) ? "yes" : "no" );
					sats.rents.pop_back ();
					GiveLogin ( sats.Comp ( two ) );
					printf ( "Driver: check satellite hop without rent: %s\n", sats.CanHopTo ( two ) ? "yes" : "no" );
					sats.RentPass ( station, two, Now () );
					int const logs = LogsIn ( sats.satellites [two].ip ), size = Line ()->GetSize ();
					bool const hopped = sats.HopTo ( two );
					sats.Update ();
					printf ( "Driver: check satellite hop with both: %s;%s;%s;%d log up there;%s\n", hopped ? "yes" : "no", sats.LinePlace () == place ? "same place" : "other place",
							 Line ()->TraceInProgress () && Line ()->traceprogress == 1 ? "trace goes on" : "trace is gone", LogsIn ( sats.satellites [two].ip ) - logs,
							 sats.LineSlot () == two && Line ()->GetSize () == size ? "route says the new one" : "route is wrong" );
					Line ()->traceinprogress = false;
					Leave ();
					return;
				}
	printf ( "Driver: check satellite hop nowhere\n" );

}

static void LinkSteps ( std::string const &step )
{

	Satellites &sats = TheSatellites ();
	std::string const name = step.substr ( 0, step.find ( ':' ) ), value = step.find ( ':' ) == std::string::npos ? "" : step.substr ( step.find ( ':' ) + 1 );

	if ( name == "refuse" )			LinkRefuse ( value );
	else if ( name == "map" )		LinkMap ();
	else if ( name == "rent" )		LinkRent ();
	else if ( name == "cut" )		LinkCut ( atoi ( value.c_str () ) );
	else if ( name == "place" )		LinkPlace ();
	else if ( name == "hop" )		LinkHop ();
	else if ( name == "chaos" ) {
		int can = 0;
		for ( size_t i = 0; i < sats.satellites.size (); ++i ) can += game->GetWorld ()->GetVLocation ( sats.satellites [i].ip.c_str () )->canBounceThrough ();
		for ( size_t i = 0; i < sats.places.size (); ++i ) can += game->GetWorld ()->GetVLocation ( sats.places [i].ip.c_str () )->canBounceThrough ();
		printf ( "Driver: check satellite chaos %d of %d can be a hop\n", can, (int) ( sats.satellites.size () + sats.places.size () ) );
	}
	else if ( name == "unlisted" ) {
		GiveMoney ();
		int const before = Me ()->GetBalance ();
		int rented = 0, tried = 0;
		for ( int station = 0; station < NUM_STATIONS; ++station )
			for ( int slot = 7; slot < NUM_SATELLITES; ++slot ) {
				Orbits::Spot const here = sats.ReceiverSpot ( station );
				Orbits::Pass pass;
				if ( !Orbits::NextPass ( sats.satellites [slot].orbit, here, here, 60, 60, Now (), Now () + 3 * 86400, pass ) ) continue;
				++tried;
				if ( sats.RentPass ( station, slot, pass.start + 5 ) ) ++rented;
			}
		printf ( "Driver: check satellite unlisted %d of %d rented, %d credits\n", rented, tried, before - Me ()->GetBalance () );
	}
	else if ( name == "poor" ) {
		Me ()->ChangeBalance ( 499 - Me ()->GetBalance (), "Test" );
		Chosen const chosen = Choose ( false, 1 );
		bool const rented = sats.RentPass ( chosen.station, chosen.slot, chosen.pass.start + 5 );
		printf ( "Driver: check satellite poor %s, %d credits left\n", rented ? "rented" : "not rented", Me ()->GetBalance () );
	}
	else if ( name == "close" ) {
		Visit ( false, 1 );
		sats.Unlock ();
		sats.Update ();
		printf ( "Driver: check satellite close %s\n", Me ()->IsConnected () ? "still open" : Page ( true ).c_str () );
	}
	else if ( name == "affair" ) {
		sats.rents.clear ();
		bool const before = Affairs::MustWait ( 0 );
		Chosen const chosen = Visit ( false, 1, false );
		bool const during = Affairs::MustWait ( 0 );
		SetClock ( chosen.pass.end + 300 );
		sats.Update ();
		printf ( "Driver: check satellite affair without %d, during the pass %d, after it %d\n", before, during, Affairs::MustWait ( 0 ) );
	}
	else if ( name == "without" ) {
		sats.rents.clear ();
		bool const before = sats.NextStop () != 0;
		Chosen const chosen = Choose ( false, 1 );
		sats.RentPass ( chosen.station, chosen.slot, chosen.pass.start + 5 );
		bool const rented = sats.NextStop () != 0;
		SetClock ( chosen.pass.end + 300 );
		sats.Update ();
		printf ( "Driver: check satellite without before %d, rented %d, over %d\n", before, rented, sats.NextStop () != 0 );
	}
	else if ( name == "timetable" ) {
		std::vector <Orbits::Pass> const passes = sats.Timetable ( 0, 10 );
		for ( size_t i = 0; i < passes.size (); ++i ) {
			std::vector <int> const reached = sats.Reaches ( 0, passes [i] );
			std::string places;
			for ( size_t j = 0; j < reached.size (); ++j ) places += Of ( sats.places [reached [j]].ip )->name;
			printf ( "Driver: check satellite timetable %d;%ld;%ld;%s\n", passes [i].slot, passes [i].start, passes [i].end, places.c_str () );
		}
		sats.RentPass ( 0, passes [2].slot, passes [2].start + 5 );
		Route ( Of ( sats.stations [0] ), 2 );
		game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 2 );
	}
	else if ( name == "clock" ) {
		if ( Me ()->IsConnected () ) Leave ();
		sats.rents.clear ();
		GiveMoney ();
		SetClock ( Now () + 3600 );
		Chosen chosen;
		chosen.station = chosen.slot = 0;
		Orbits::Spot const here = sats.ReceiverSpot ( 0 );
		Orbits::NextPass ( sats.satellites [0].orbit, here, here, Satellites::HoldOf ( 1 ), SATELLITE_LEAST_PASS, Now () + 5 * 3600, Now () + 2 * 86400, chosen.pass );
		SetClock ( chosen.pass.start - 3 * 3600 );
		for ( int i = 0; i < 50; ++i ) game->GetWorld ()->Update ();
		sats.RentPass ( chosen.station, chosen.slot, chosen.pass.start + 5 );
		game->SetGameSpeed ( atoi ( value.c_str () ) );
	}
	else if ( name == "time" ) {
		long const left = sats.rents.empty () ? -1 : sats.rents [0].alarm + PASS_WARNING - Now ();
		printf ( "Driver: check satellite time %s: %ld %d\n", value.c_str (), left, game->GameSpeed () );
		game->SetGameSpeed ( 1 );
	}

}

// ============================================================================
// Tuner and map

static void Take ( char const *title, int version )
{

	DataBank &memory = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;
	for ( int i = 0; i < NUM_STARTINGSOFTWAREUPGRADES; ++i ) {
		ComputerUpgrade const *upgrade = &SOFTWARE_UPGRADES [i];
		if ( strcmp ( upgrade->name, title ) != 0 || upgrade->data != version ) continue;
		Data *data = new Data ();
		data->SetTitle ( title );
		data->SetDetails ( DATATYPE_PROGRAM, upgrade->size, 0, 0, 0, (float) version, upgrade->TYPE );
		if ( !memory.insert ( data ) ) { memory.setSize ( memory.GetSize () + upgrade->size + 2 ); memory.insert ( data ); }
	}

}

static SdrTuner *Tuner ()
{

	return (SdrTuner *) SvbGetTask ( "SDR_Tuner" );

}

static SdrTuner *NewTuner ( int version )
{

	if ( Tuner () ) SvbRemoveTask ( Tuner () );
	game->GetInterface ()->GetTaskManager ()->RunSoftware ( "SDR_Tuner", (float) version );
	Tuner ()->lastdraw = 0;
	Tuner ()->Tick ( 1 );
	return Tuner ();

}

static std::string Says ( char const *part )
{

	EclButton const *button = EclGetButton ( Tuner ()->PartName ( part ).c_str () );
	return button ? button->caption : "";

}

static void Seconds ( int count )
{

	for ( int i = 0; i < count; ++i ) {
		SetClock ( Now () + 1 );
		Tuner ()->lastdraw = 0;
		Tuner ()->Tick ( 1 );
		TheSatellites ().Update ();
	}

}

// A station that is rented now, whatever passes there

static void RentNow ( int receiver, int slot, long seconds )
{

	Satellites::Rent rent;
	rent.slot = slot;
	rent.receiver = receiver;
	rent.start = Now () - 10;
	rent.end = Now () + seconds;
	rent.alarm = rent.start;
	rent.paid = rent.rung = true;
	TheSatellites ().rents.clear ();
	TheSatellites ().rents.push_back ( rent );

}

static void PassOf ( int slot, int receiver, float radius, Orbits::Pass &pass )
{

	Satellites const &sats = TheSatellites ();
	Orbits::Spot const here = sats.ReceiverSpot ( receiver );
	Orbits::NextPass ( sats.satellites [slot].orbit, here, here, radius, SATELLITE_LEAST_PASS, Now () + 1000, Now () + 10 * 86400, pass );

}

static WorldMapInterface &Map ()
{

	return game->GetInterface ()->GetLocalInterface ()->GetHUD ()->wmi;

}

static EclButton *Dot ( int slot )
{

	char name [32];
	UplinkSnprintf ( name, sizeof ( name ), "satellitemap %d", slot );
	return EclGetButton ( name );

}

static int Dots ()
{

	int count = 0;
	for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) if ( Dot ( slot ) ) ++count;
	return count;

}

static int MapTime ()
{

	double const begin = EclGetAccurateTime ();
	for ( int i = 0; i < 200; ++i ) {
		Map ().Update ();
		WorldMapInterface::DrawWorldMapLarge ( EclGetButton ( "worldmap_largemap" ), false, false );
		glFinish ();
	}
	return (int) ( EclGetAccurateTime () - begin );

}

static int dotx [NUM_SATELLITES], doty [NUM_SATELLITES], timebefore = 0;

static void ScreenSteps ( std::string const &step )
{

	Satellites &sats = TheSatellites ();
	std::string const name = step.substr ( 0, step.find ( ':' ) );
	int const value = step.find ( ':' ) == std::string::npos ? 0 : atoi ( step.substr ( step.find ( ':' ) + 1 ).c_str () );

	if ( name == "none" ) {
		sats.rents.clear ();
		NewTuner ( 1 );
		printf ( "Driver: check satellite none %s\n", Says ( "receiver" ).c_str () );
	}
	else if ( name == "tuner" ) {
		Chosen const chosen = Visit ( false, value, false );
		sats.Unlock ();
		SdrTuner *tuner = NewTuner ( value );
		int const slot = tuner->SignalAt ( SdrTuner::Column ( chosen.slot, tuner->receiver, Now () ) );
		tuner->Choose ( slot );
		int seconds = 0;
		for ( ; seconds < 60 && sats.Locked () == -1; ++seconds ) Seconds ( 1 );
		printf ( "Driver: check satellite tuner %d: %d s, %s\n", value, seconds, sats.Locked () == chosen.slot && Says ( "signal" ).find ( sats.Name ( chosen.slot ) + "   locked" ) != std::string::npos ? "right one" : "another one" );
	}
	else if ( name == "faint" ) {
		Orbits::Pass pass;
		PassOf ( 7, 0, 50, pass );
		SetClock ( ( pass.start + pass.end ) / 2 - 30 );
		RentNow ( 0, 0, 600 );
		std::string text;
		for ( int version = 1; version <= 3; ++version ) {
			SdrTuner *tuner = NewTuner ( version );
			bool const seen = tuner->SignalAt ( SdrTuner::Column ( 7, 0, Now () ) ) == 7;
			text += std::string ( version == 1 ? "v1 " : version == 2 ? ", v2 " : ", v3 " ) + ( seen ? tuner->NameOf ( 7 ) : "no" );
		}
		Tuner ()->Choose ( 7 );
		Seconds ( 8 );
		printf ( "Driver: check satellite faint %s, then %s\n", text.c_str (), Tuner ()->NameOf ( 7 ).substr ( 0, 5 ).c_str () );
	}
	else if ( name == "weak" ) {
		Orbits::Pass pass;
		PassOf ( 0, 0, 60, pass );
		SetClock ( pass.end + 20 );
		RentNow ( 0, 0, 600 );
		SdrTuner *tuner = NewTuner ( 1 );
		bool const seen = SdrTuner::Strength ( 0, 0, 1, Now () ) > 0;
		tuner->Choose ( 0 );
		Seconds ( 15 );
		printf ( "Driver: check satellite weak %s, %s\n", seen ? "seen" : "not seen", sats.Locked () != -1 ? "locked" : Says ( "signal" ) == "> The signal is too weak" ? "too weak" : Says ( "signal" ).c_str () );
	}
	else if ( name == "closed" ) {
		Chosen const chosen = Visit ( false, 1, false );
		sats.Unlock ();
		NewTuner ( 1 )->Choose ( chosen.slot );
		Seconds ( 14 );
		bool const locked = sats.Locked () != -1;
		SvbRemoveTask ( Tuner () );
		printf ( "Driver: check satellite closed %s, then %s\n", locked ? "locked" : "nothing", sats.Locked () != -1 ? "locked" : "nothing" );
	}
	else if ( name == "two" ) {
		TaskManager *tasks = game->GetInterface ()->GetTaskManager ();
		int versions [3];
		NewTuner ( 1 );
		versions [0] = (int) Tuner ()->version;
		for ( int i = 1; i < 3; ++i ) {
			tasks->RunSoftware ( "SDR_Tuner", i == 1 ? 3.0f : 1.0f );
			versions [i] = (int) Tuner ()->version;
		}
		int count = 0;
		LList <TaskWrapper *> *all = SvbGetTaskList ();
		for ( size_t i = 0; i < all->size (); ++i ) if ( all->valid (i) && strcmp ( all->get (i)->name, "SDR_Tuner" ) == 0 ) ++count;
		printf ( "Driver: check satellite two v%d, then v%d, then v%d, %d window\n", versions [0], versions [1], versions [2], count );
	}
	else if ( name == "show" ) {
		Chosen const chosen = Visit ( false, 2, false );
		sats.Unlock ();
		SetClock ( ( chosen.pass.start + chosen.pass.end ) / 2 - 60 );
		for ( int i = 0; i < 50; ++i ) game->GetWorld ()->scheduler.Update ();
		Take ( "SDR_Tuner", 2 );
		NewTuner ( 2 )->MoveTo ( 500, 250, 0 );
		Tuner ()->Choose ( chosen.slot );
	}
	else if ( name == "open" ) WorldMapInterface::CreateWorldMapInterface ( WORLDMAP_LARGE );
	else if ( name == "plain" ) {
		WorldMapInterface::CreateWorldMapInterface ( WORLDMAP_LARGE );
		for ( int i = 0; i < 3; ++i ) Map ().Update ();
		timebefore = MapTime ();
		int shown = 1;
		for ( size_t i = 0; i < Me ()->links.size (); ++i ) if ( game->GetWorld ()->GetVLocation ( Me ()->links.get (i) )->displayed ) ++shown;
		printf ( "Driver: check satellite plain %d satellites, %s\n", Dots (), Map ().layout->GetLocations ().used () == (size_t) shown ? "same labels" : "other labels" );
		WorldMapInterface::CreateWorldMapInterface ( WORLDMAP_SMALL );
	}
	else if ( name == "dots" ) {
		int fixed = 0;
		for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) {
			dotx [slot] = Dot ( slot ) ? Dot ( slot )->x : -1;
			doty [slot] = Dot ( slot ) ? Dot ( slot )->y : -1;
			if ( EclGetButton ( ( "worldmap " + sats.satellites [slot].ip ).c_str () ) ) ++fixed;
		}
		printf ( "Driver: check satellite dots %d satellites, %d of them with a fixed label\n", Dots (), fixed );
	}
	else if ( name == "moved" ) {
		int moved = 0, wrong = 0;
		Map ().Update ();
		for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) {
			if ( !Dot ( slot ) ) continue;
			if ( Dot ( slot )->x != dotx [slot] || Dot ( slot )->y != doty [slot] ) ++moved;
			float x, y;
			Orbits::Spot const spot = sats.Position ( slot, Now () );
			WorldMapInterface::ToLargeMap ( spot.x, spot.y, x, y );
			if ( fabsf ( Dot ( slot )->x + 4 - x ) > 1.5f || fabsf ( Dot ( slot )->y + 4 - y ) > 1.5f ) ++wrong;
		}
		printf ( "Driver: check satellite moved %d %d\n", moved, wrong );
	}
	else if ( name == "click" ) {
		Line ()->Reset ();
		Line ()->AddVLocation ( IP_INTERNIC );
		Dot ( 0 )->MouseUp ();
		bool const added = Line ()->GetSize () == 3 && sats.satellites [0].ip == Line ()->GetTarget ();
		Dot ( 1 )->MouseUp ();
		bool const replaced = Line ()->GetSize () == 3 && sats.satellites [1].ip == Line ()->GetTarget ();
		Dot ( 1 )->MouseUp ();
		bool const taken = Line ()->GetSize () == 2;
		Dot ( 2 )->MouseUp ();
		Map ().Update ();
		WorldMapInterfaceLocation *first = Map ().layout->GetLocations ().get ( 0 );
		Map ().Update ();
		printf ( "Driver: check satellite click %s, %s, %s, %d labels laid out again\n", added ? "added at the end" : "not added", replaced ? "another one takes its place" : "another one does not", taken ? "again takes it out" : "stays",
				 first == Map ().layout->GetLocations ().get ( 0 ) ? 0 : 1 );
	}
	else if ( name == "zoom" ) {
		Map ().SetZoom ( 2.5f );
		Map ().Update ();
		int outside = 0;
		EclButton const *map = EclGetButton ( "worldmap_largemap" );
		for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) {
			EclButton const *dot = Dot ( slot );
			if ( dot && ( dot->x < map->x || dot->y < map->y || dot->x + dot->width > map->x + map->width || dot->y + dot->height > map->y + map->height ) ) ++outside;
		}
		printf ( "Driver: check satellite zoom %d %d\n", Dots (), outside );
	}
	else if ( name == "speed" ) {
		Map ().SetZoom ( 1.0f );
		Map ().Update ();
		printf ( "Driver: check satellite speed %d %d\n", timebefore, MapTime () );
	}
	else if ( name == "small" ) {
		Line ()->Reset ();
		WorldMapInterface::CreateWorldMapInterface ( WORLDMAP_SMALL );
	}

}

// ============================================================================


void SatelliteCheck ( char const *what, char const *step )
{

	std::string const name = what;
	if ( name == "orbits" )			OrbitCheck ( step );
	else if ( name == "world" )		WorldSteps ( step );
	else if ( name == "link" )		LinkSteps ( step );
	else if ( name == "screen" )	ScreenSteps ( step );
	else							printf ( "Driver: check satellite %s is unknown\n", what );

}

#endif
