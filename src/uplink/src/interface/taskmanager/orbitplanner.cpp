
#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>

#include <stdio.h>

#include <algorithm>

#include "vanbakel.h"
#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"
#include "game/data/data.h"
#include "game/data/satellitedata.h"

#include "world/world.h"
#include "world/date.h"
#include "world/generator/satellites.h"

#include "interface/taskmanager/orbitplanner.h"

#include "mmgr.h"

static int const WIDTH = 420;
static int const ROW = 15;
static int const NUM_ROWS = NUM_PHYSICALGATEWAYLOCATIONS_DEFCON;		// The longer one of both lists
static size_t const NUM_PASSES = 10;
static long const DAY = 86400;


static long Now ()
{

	return Orbits::Seconds ( &(game->GetWorld ()->date) );

}

static std::string Clock ( long seconds )
{

	Date date;
	Orbits::SetDate ( date, seconds );
	char text [32];
	bool const today = seconds / DAY == Now () / DAY;
	if ( today )	UplinkSnprintf ( text, sizeof ( text ), "%02d:%02d:%02d", date.GetHour (), date.GetMinute (), date.GetSecond () );
	else			UplinkSnprintf ( text, sizeof ( text ), "%d.%d. %02d:%02d", date.GetDay (), date.GetMonth (), date.GetHour (), date.GetMinute () );
	return text;

}

static std::string Length ( long seconds )
{

	char text [32];
	UplinkSnprintf ( text, sizeof ( text ), "%ld:%02ld", seconds / 60, seconds % 60 );
	return text;

}


OrbitPlanner::OrbitPlanner () : WindowTask ( "orbitplanner", "Orbit Planner", WIDTH )
{

	std::vector <int> const all = Targets ();
	target = all.empty () ? 0 : all [0];
	cities = false;
	planned = 0;

}

// ============================================================================
// What can be reached


std::vector <int> OrbitPlanner::Targets ()
{

	Satellites const &satellites = TheSatellites ();
	std::vector <int> all;
	for ( int i = 0; i < (int) satellites.NumPlaces (); ++i ) if ( satellites.GetPlace ( i ).known ) all.push_back ( i );
	for ( int i = 0; i < NUM_SATELLITES; ++i ) if ( satellites.Comp ( i ) && ( Satellites::Listed ( i ) || satellites.Get ( i ).found ) ) all.push_back ( NUM_PLACES + i );
	return all;

}

std::string OrbitPlanner::TargetName () const
{

	return target < NUM_PLACES ? TheSatellites ().PlaceName ( target ) : TheSatellites ().Name ( target - NUM_PLACES );

}

static bool Sooner ( OrbitPlanner::Row const &a, OrbitPlanner::Row const &b )
{

	return a.pass.start < b.pass.start;

}

// Passes from one spot that are long enough for something

static std::vector <Orbits::Pass> From ( Orbits::Spot const &spot, int target, bool faint, bool camera, long until )
{

	Satellites const &satellites = TheSatellites ();
	float const hold = Satellites::BestHold ();
	std::vector <Orbits::Pass> passes;
	Orbits::Spot const other = target < NUM_PLACES ? satellites.PlaceSpot ( target, Now () ) : spot;
	if ( Orbits::Distance ( spot, other ) >= 2 * hold ) return passes;
	for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) {
		if ( target >= NUM_PLACES ? slot != target - NUM_PLACES : !satellites.Comp ( slot ) || !( Satellites::Controls ( slot ) & ( Satellites::TRANSPONDER | ( camera ? Satellites::CAMERA : 0 ) ) ) ) continue;
		if ( !Satellites::Listed ( slot ) && !( faint && satellites.Get ( slot ).found ) ) continue;
		std::vector <Orbits::Pass> const some = satellites.Passes ( slot, spot, other, hold, SATELLITE_LEAST_PASS, Now (), until );
		passes.insert ( passes.end (), some.begin (), some.end () );
	}
	return passes;

}

std::vector <OrbitPlanner::Row> OrbitPlanner::Passes ( int target, size_t most )
{

	Satellites const &satellites = TheSatellites ();
	std::vector <Row> rows;
	for ( long until = Now () + DAY / 2; rows.size () < most && until <= Now () + 5 * DAY; until += DAY / 2 ) {
		rows.clear ();
		for ( int receiver = 0; receiver < NUM_STATIONS + ( satellites.DishLevel () ? 1 : 0 ); ++receiver ) {
			std::vector <Orbits::Pass> const passes = From ( satellites.ReceiverSpot ( receiver ), target, receiver == NUM_STATIONS, true, until );
			for ( size_t i = 0; i < passes.size (); ++i ) {
				size_t same = 0;
				while ( same < rows.size () && !( rows [same].pass.slot == passes [i].slot && rows [same].pass.start < passes [i].end && rows [same].pass.end > passes [i].start ) ) ++same;
				Row row;
				row.receiver = receiver;
				row.count = 0;
				row.pass = passes [i];
				if ( same == rows.size () )									rows.push_back ( row );
				else if ( row.pass.Length () > rows [same].pass.Length () )	rows [same] = row;
			}
		}
	}
	std::sort ( rows.begin (), rows.end (), Sooner );
	if ( rows.size () > most ) rows.resize ( most );
	return rows;

}

std::vector <OrbitPlanner::Row> OrbitPlanner::Cities ( int target )
{

	std::vector <Row> rows;
	for ( int i = 0; i < Satellites::NumCities (); ++i ) {
		std::vector <Orbits::Pass> const passes = From ( Satellites::CitySpot ( i ), target, true, false, Now () + DAY );
		Row row;
		row.receiver = i;
		row.count = (int) passes.size ();
		row.pass.slot = -1;
		row.pass.start = row.pass.end = 0;
		for ( size_t j = 0; j < passes.size (); ++j ) if ( !j || passes [j].start < row.pass.start ) row.pass = passes [j];
		rows.push_back ( row );
	}
	return rows;

}

// ============================================================================
// The window


void OrbitPlanner::CreateParts ()
{

	int y = 13;
	AddPart ( "previous", -1, 0, y, 15, ROW, "<", "Another target" );
	EclRegisterButtonCallback ( PartName ( "previous", -1 ).c_str (), StepClick );
	AddPart ( "target", 0, 15, y, WIDTH - 110, ROW, "", "Where you want to go" );
	EclRegisterButtonCallbacks ( PartName ( "target" ).c_str (), PanelDraw, NULL, NULL, NULL );
	AddPart ( "next", 1, WIDTH - 95, y, 15, ROW, ">", "Another target" );
	EclRegisterButtonCallback ( PartName ( "next", 1 ).c_str (), StepClick );
	AddPart ( "mode", 0, WIDTH - 80, y, 80, ROW, "", "The next passes, or the cities where a dish can stand" );
	EclRegisterButtonCallback ( PartName ( "mode" ).c_str (), ModeClick );
	y += ROW;
	AddPart ( "columns", 0, 0, y, WIDTH, ROW, "", "" );
	EclRegisterButtonCallbacks ( PartName ( "columns" ).c_str (), RowDraw, NULL, NULL, NULL );
	y += ROW;
	for ( int i = 0; i < NUM_ROWS; ++i ) {
		AddPart ( "row", i + 1, 0, y + i * ROW, WIDTH, ROW, "", "Mark this pass: the clock goes back to normal one minute before" );
		EclRegisterButtonCallbacks ( PartName ( "row", i + 1 ).c_str (), RowDraw, RowClick, button_click, button_highlight );
	}
	planned = 0;

}

void OrbitPlanner::RowDraw ( EclButton *button, bool highlighted, bool clicked )
{

	static int const PASSCOLUMNS [] = { 5, 90, 175, 265, 320 }, CITYCOLUMNS [] = { 5, 120, 200, 285, 350 };
	int row;
	OrbitPlanner const *task = (OrbitPlanner *) FromButton ( button, &row );
	int const *const columns = task->cities ? CITYCOLUMNS : PASSCOLUMNS;
	std::string texts [5];
	Satellites const &satellites = TheSatellites ();

	PanelBackground ( button );
	if ( row == 0 ) {
		static char const *const PASSTITLES [] = { "Satellite", "From", "Rises", "Lasts", "Good for" }, *const CITYTITLES [] = { "City", "In a day", "Next one", "Lasts", "" };
		for ( int i = 0; i < 5; ++i ) texts [i] = task->cities ? CITYTITLES [i] : PASSTITLES [i];
	}
	else {
		if ( row > (int) task->rows.size () ) return;
		Row const &one = task->rows [row - 1];
		bool const any = one.pass.slot != -1;
		if ( task->cities ) {
			char count [32];
			UplinkSnprintf ( count, sizeof ( count ), one.count == 1 ? "%d pass" : "%d passes", one.count );
			texts [0] = Satellites::CityName ( one.receiver );
			texts [1] = any ? count : "never";
		}
		else {
			int const controls = Satellites::Controls ( one.pass.slot );
			texts [0] = satellites.Name ( one.pass.slot );
			texts [1] = one.receiver == NUM_STATIONS ? "your dish" : satellites.ReceiverName ( one.receiver );
			texts [4] = ( controls & Satellites::TRANSPONDER ? controls & Satellites::CAMERA ? "link and camera" : "link" : "camera" );
			if ( satellites.FindRent ( one.receiver, one.pass.slot, ( one.pass.start + one.pass.end ) / 2 ) ) texts [4] += " *";
			if ( highlighted ) glColor4f ( 1.0f, 1.0f, 0.6f, 1.0f );
		}
		if ( any ) {
			texts [2] = one.pass.start <= Now () ? "now" : Clock ( one.pass.start );
			texts [3] = Length ( one.pass.Length () );
		}
	}
	for ( int i = 0; i < 5; ++i ) GciDrawText ( button->x + columns [i], button->y + button->height / 2 + 3, texts [i].c_str (), HELVETICA_10 );
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );

}

void OrbitPlanner::StepClick ( EclButton *button )
{

	int step;
	OrbitPlanner *task = (OrbitPlanner *) FromButton ( button, &step );
	task->Choose ( step );

}

void OrbitPlanner::ModeClick ( EclButton *button )
{

	OrbitPlanner *task = (OrbitPlanner *) FromButton ( button );
	task->cities = !task->cities;
	task->Plan ();

}

void OrbitPlanner::RowClick ( EclButton *button )
{

	int row;
	OrbitPlanner *task = (OrbitPlanner *) FromButton ( button, &row );
	if ( task->cities || row > (int) task->rows.size () ) return;
	Row const &one = task->rows [row - 1];
	if ( TheSatellites ().FindRent ( one.receiver, one.pass.slot, ( one.pass.start + one.pass.end ) / 2 ) ) return;
	if ( !TheSatellites ().Mark ( one.receiver, one.pass.slot, std::max ( one.pass.start, Now () ) ) ) create_msgbox ( "Orbit Planner", "You have marked enough passes." );
	EclDirtyButton ( button->name );

}

void OrbitPlanner::Choose ( int step )
{

	std::vector <int> const all = Targets ();
	if ( all.empty () ) return;
	int const at = (int) ( std::find ( all.begin (), all.end (), target ) - all.begin ()), count = (int) all.size ();
	target = at == count ? all [0] : all [( at + step + count ) % count];
	Plan ();

}

void OrbitPlanner::Plan ()
{

	planned = Now ();
	rows = cities ? Cities ( target ) : Passes ( target, NUM_PASSES );
	SetText ( "target", 0, TargetName ().c_str () );
	SetText ( "mode", 0, cities ? "Passes" : "Cities" );
	for ( int i = 0; i <= NUM_ROWS; ++i ) EclDirtyButton ( PartName ( i ? "row" : "columns", i ).c_str () );

}

void OrbitPlanner::Tick ( int n )
{

	if ( !IsInterfaceVisible () ) return;

	// When a pass is over, when the clock has jumped, and now and then, because orbits change

	long const now = Now ();
	std::vector <int> const all = Targets ();
	if ( std::find ( all.begin (), all.end (), target ) == all.end () ) Choose ( 0 );
	else if ( !planned || now >= planned + 300 || now < planned || ( !cities && !rows.empty () && now >= rows [0].pass.end ) ) Plan ();

}
