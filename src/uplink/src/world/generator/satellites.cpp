#include "stdafx.h"

#include <math.h>
#include <string.h>

#include <algorithm>
#include <sstream>

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "options/options.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/recordbank.h"
#include "world/computer/securitysystem.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/computer/computerscreen/logscreen.h"
#include "world/computer/computerscreen/menuscreen.h"
#include "world/computer/computerscreen/messagescreen.h"
#include "world/computer/computerscreen/useridscreen.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/recordgenerator.h"
#include "world/generator/relations.h"
#include "world/generator/satellites.h"
#include "world/generator/satellitetexts.h"
#include "world/generator/worldgenerator.h"

#include "interface/remoteinterface/remoteinterface.h"

#include "mmgr.h"

static long const TWOMONTHS = 60 * 86400L;


Satellites &TheSatellites ()
{

	return game->GetWorld ()->plotgenerator.satellites;

}

static long Now ()
{

	return Orbits::Seconds ( &(game->GetWorld ()->date) );

}

static Computer *At ( std::string const &ip )
{

	VLocation *vl = ip.empty () ? NULL : game->GetWorld ()->GetVLocation ( ip.c_str () );
	return vl ? vl->GetComputer () : NULL;

}

template <class T> static void Shuffle ( std::vector <T> &list )
{

	for ( size_t i = list.size (); i > 1; --i ) std::swap ( list [i - 1], list [NumberGenerator::RandomNumber ( (int) i )] );

}

// ============================================================================
// What is what


void Satellites::Dirty ()
{

	game->GetWorld ()->plotgenerator.Dirty ();

}

int Satellites::Kind ( int slot )
{

	return slot < 4 ? RELAY : slot < 6 ? WEATHER : slot - 4;

}

bool Satellites::Listed ( int slot )
{

	return Kind ( slot ) <= COMMUNICATION;

}

int Satellites::Controls ( int slot )
{

	static int const CONTROLS [] = {
		TRANSPONDER | ORBIT | POWER | MEMORY | LOG,
		CAMERA | ORBIT | POWER | MEMORY | LOG,
		TRANSPONDER | CAMERA | ORBIT | POWER | MEMORY | LOG,
		CAMERA | ORBIT | MEMORY | LOG,
		MEMORY | LOG,
		0
	};
	return CONTROLS [Kind ( slot )];

}

int Satellites::SlotOf ( char const *ip ) const
{

	for ( size_t i = 0; ip && i < satellites.size (); ++i ) if ( satellites [i].ip == ip ) return (int) i;
	return -1;

}

int Satellites::StationOf ( char const *ip ) const
{

	for ( size_t i = 0; ip && i < stations.size (); ++i ) if ( stations [i] == ip ) return (int) i;
	return -1;

}

int Satellites::PlaceOf ( char const *ip ) const
{

	for ( size_t i = 0; ip && i < places.size (); ++i ) if ( places [i].ip == ip ) return (int) i;
	return -1;

}

bool Satellites::Any ( char const *ip ) const
{

	return SlotOf ( ip ) != -1 || StationOf ( ip ) != -1 || PlaceOf ( ip ) != -1;

}

bool Satellites::Secret ( char const *ip ) const
{

	int const slot = SlotOf ( ip ), place = PlaceOf ( ip );
	return ( slot != -1 && !Listed ( slot ) ) || ( place != -1 && !places [place].known );

}

Computer *Satellites::Comp ( int slot ) const
{

	return slot >= 0 && slot < (int) satellites.size () ? At ( satellites [slot].ip ) : NULL;

}

std::string Satellites::Name ( int slot ) const
{

	Computer const *comp = Comp ( slot );
	return comp ? comp->name : "";

}

// ============================================================================
// Where and when


Orbits::Spot Satellites::SpotOf ( char const *ip )
{

	VLocation const *vl = game->GetWorld ()->GetVLocation ( ip );
	return vl ? Orbits::Spot ( (float) vl->x, (float) vl->y ) : Orbits::Spot ();

}

Orbits::Spot Satellites::Position ( int slot, long seconds ) const
{

	return Orbits::Position ( satellites [slot].orbit, seconds );

}

Orbits::Spot Satellites::PlaceSpot ( int place, long seconds ) const
{

	Place const &where = places [place];
	Orbits::Spot spot ( where.x, where.y );
	if ( where.kind != SHIP ) return spot;

	// A ship goes around its home in nine days or so, a little each day

	double const angle = seconds / 86400 * 0.7 + place;
	spot.x += (float) ( SHIP_WAY * cos ( angle ) );
	spot.y += (float) ( SHIP_WAY * sin ( angle ) );
	return spot;

}

std::vector <Orbits::Pass> Satellites::Passes ( int slot, Orbits::Spot const &a, Orbits::Spot const &b, float radius, int least, long from, long until ) const
{

	std::vector <Orbits::Pass> passes;
	Orbits::Pass pass;
	for ( long start = from; Orbits::NextPass ( satellites [slot].orbit, a, b, radius, least, start, until, pass ); start = pass.end ) passes.push_back ( pass );
	return passes;

}

float Satellites::HoldOf ( int version )
{

	return SATELLITE_RADIUS * SATELLITE_HOLD [std::max ( 1, std::min ( 3, version ) ) - 1] / 100.0f;

}

double Satellites::LongestWait ( std::vector <Orbits::Pass> const &passes, long from, long until )
{

	std::vector <long> starts;
	for ( size_t i = 0; i < passes.size (); ++i ) starts.push_back ( passes [i].start );
	starts.push_back ( until );
	std::sort ( starts.begin (), starts.end () );
	long longest = 0, last = from;
	for ( size_t i = 0; i < starts.size (); ++i ) {
		longest = std::max ( longest, starts [i] - last );
		last = std::max ( last, starts [i] );
	}
	return longest / 3600.0;

}

// ============================================================================
// Making them


static Computer *MakeComputer ( std::string const &name, char const *company, int TYPE, Orbits::Spot const &spot, int tracespeed )
{

	World *world = game->GetWorld ();
	VLocation *vl = WorldGenerator::GenerateLocation ();
	vl->SetPLocation ( (int) ( spot.x + 0.5f ), (int) ( spot.y + 0.5f ) );

	Company const *owner = world->GetCompany ( company );
	Computer *comp = new Computer ();
	comp->SetTYPE ( TYPE );
	comp->SetName ( name.c_str () );
	comp->SetCompanyName ( company );
	comp->SetIP ( vl->ip );
	comp->SetMAC ( NameGenerator::GenerateMACAddress () );
	comp->SetTraceSpeed ( tracespeed );
	comp->SetTraceAction ( COMPUTER_TRACEACTION_DISCONNECT | ( owner->size < MAXCOMPANYSIZE_WARNINGMAIL ? COMPUTER_TRACEACTION_WARNINGMAIL :
															   owner->size < MAXCOMPANYSIZE_FINE ? COMPUTER_TRACEACTION_FINE : COMPUTER_TRACEACTION_LEGAL ) );
	comp->SetIsTargetable ( false );
	world->CreateComputer ( comp );

	LogInRecord *admin = new LogInRecord ();
	admin->setName ( RECORDBANK_ADMIN );
	admin->setPassword ( NameGenerator::GeneratePassword () );
	admin->setSecurity ( 1 );
	comp->recordbank.AddRecord ( admin );

	// They have no ordinary files and no ordinary visitors

	comp->databank.setGenerate ( false );
	comp->logbank.setGenerate ( false );
	return comp;

}

// Ordinary companies of a size, in any order

static std::vector <std::string> Owners ( int smallest, int largest, std::vector <std::string> const &taken )
{

	std::vector <std::string> owners;
	DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
	for ( int wider = 0; owners.empty () && wider < 50; wider += 5 ) {							// In a strange world there is none of that size
		for ( size_t i = 0; i < all->size (); ++i ) {
			Company const *company = all->valid (i) ? all->get (i) : NULL;
			if ( company && company->size >= smallest - wider && company->size <= largest + wider && Relations::Ordinary ( company ) &&
				 std::find ( taken.begin (), taken.end (), company->name ) == taken.end () ) owners.push_back ( company->name );
		}
	}
	delete all;
	Shuffle ( owners );
	return owners;

}

void Satellites::MakeStations ()
{

	World *world = game->GetWorld ();
	if ( !world->GetCompany ( STATION_COMPANY ) ) {
		Company *company = new Company ();
		company->SetName ( STATION_COMPANY );
		company->setSize ( 30 );
		company->SetTYPE ( COMPANYTYPE_UNKNOWN );									// So that nothing picks it
		company->SetGrowth ( 0 );
		company->SetAlignment ( 0 );
		world->CreateCompany ( company );
		company->SetBoss ( WorldGenerator::GetRandomPerson ()->name );
		company->SetAdmin ( WorldGenerator::GetRandomPerson ()->name );
		world->LoadMailAddress ( NameGenerator::GenerateEmailAddress ( STATION_COMPANY, "timetable" ), NULL );
	}

	Option const *map = app->GetOptions ()->GetOption ( "graphics_worldmap" );		// Every map has its own places
	StationDef const *cities = !map || map->value == 0 ? SATELLITE_STATIONS : SATELLITE_STATIONS_DEFCON;
	for ( int i = 0; i < NUM_STATIONS; ++i ) {
		Computer *comp = MakeComputer ( std::string ( "Ground station " ) + cities [i].city, STATION_COMPANY, COMPUTER_TYPE_GROUNDSTATION,
										Orbits::Spot ( (float) cities [i].x, (float) cities [i].y ), -1 );
		comp->security.AddSystem ( SECURITY_TYPE_PROXY, 1 );
		GenerateStationScreens ( comp );
		stations.push_back ( comp->ip );
	}

}

void Satellites::MakeSatellites ()
{

	std::vector <std::string> taken;
	for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) {

		static int const SIZES [] [2] = { { 20, 40 }, { 28, 50 }, { 51, 64 } };
		int const kind = Kind ( slot );
		std::string owner = kind == SPY || kind == NUMBERS ? "Government" : "Uplink";
		if ( Listed ( slot ) ) {
			std::vector <std::string> const owners = Owners ( SIZES [kind] [0], SIZES [kind] [1], taken );
			if ( !owners.empty () ) owner = owners [0];
			taken.push_back ( owner );
		}

		satellites.push_back ( Satellite () );
		satellites.back ().orbit = Orbits::Orbit ( slot );
		Computer *comp = MakeComputer ( SatelliteTexts::SatelliteName ( kind ), owner.c_str (), COMPUTER_TYPE_SATELLITE, Position ( slot, Now () ),
										kind <= SPY ? TRACESPEED_SATELLITE : -1 );
		satellites.back ().ip = comp->ip;
		VLocation *vl = game->GetWorld ()->GetVLocation ( comp->ip );
		vl->SetListed ( false );
		vl->SetDisplayed ( false );													// It has dots of its own
		if ( kind == COMMUNICATION || kind == SPY ) {
			comp->security.AddSystem ( SECURITY_TYPE_PROXY, kind == SPY ? 4 : 2 );
			comp->security.AddSystem ( SECURITY_TYPE_MONITOR, kind == SPY ? 4 : 2 );
		}
		comp->databank.setSize ( SATELLITE_MEMORY );
		if ( kind > SPY ) comp->SetTraceAction ( COMPUTER_TRACEACTION_NONE );
		GenerateSatelliteScreens ( comp );

	}

}

// ----------------------------------------------------------------------------

static bool Fits ( int kind, Orbits::Spot const &spot )
{

	if ( spot.x < 6 || spot.x > VIRTUAL_WIDTH - 7 || spot.y < 8 || spot.y > VIRTUAL_HEIGHT - 9 ) return false;
	if ( kind == Satellites::POLAR ) return spot.y <= 45 || spot.y >= 252;
	if ( kind == Satellites::BUNKER ) return WorldGenerator::IsLand ( (int) spot.x, (int) spot.y );

	// A ship needs water all around

	int const way = kind == Satellites::SHIP ? SHIP_WAY : 1;
	for ( int x = -way; x <= way; x += way )
		for ( int y = -way; y <= way; y += way )
			if ( WorldGenerator::IsLand ( (int) spot.x + x, (int) spot.y + y ) ) return false;
	return true;

}

static void AddByLevel ( Computer *comp, int TYPE, int size, int smallest )		// As an internal services machine has them
{

	if ( size > smallest ) comp->security.AddSystem ( TYPE, std::max ( 1, std::min ( 5, ( size - smallest ) / 10 ) ) );

}

void Satellites::MakePlaces ()
{

	static int const KINDS [NUM_PLACES] = { POLAR, POLAR, BUNKER, PLATFORM, PLATFORM, SHIP, SHIP };
	long const now = Now ();

	// Each station has one, and one of them two

	std::vector <int> free;
	for ( int i = 0; i < NUM_STATIONS; ++i ) free.push_back ( i );
	Shuffle ( free );
	free.push_back ( free [0] );
	std::vector <std::string> taken;

	for ( int i = 0; i < NUM_PLACES; ++i ) {

		Place place;
		place.kind = KINDS [i];
		place.known = i != 2 && i != 3;												// The bunker and one platform are secrets
		bool found = false;
		for ( int tries = 0; tries < 4000 && !found; ++tries ) {

			// A station where nothing of this kind is possible leaves it to the next one

			size_t const index = tries / 40 % free.size ();
			Orbits::Spot const station = SpotOf ( stations [free [index]].c_str () );
			float const angle = NumberGenerator::RandomNumber ( 628 ) / 100.0f, middle = ( PLACE_NEAREST + PLACE_FARTHEST ) / 2.0f;
			float const way = place.kind == SHIP ? middle : PLACE_NEAREST + NumberGenerator::RandomNumber ( ( PLACE_FARTHEST - PLACE_NEAREST ) * 10 + 1 ) / 10.0f;
			Orbits::Spot spot ( station.x + way * cosf ( angle ), station.y + way * sinf ( angle ) );
			spot.x = floorf ( spot.x );
			spot.y = floorf ( spot.y );
			float const distance = Orbits::Distance ( station, spot );
			if ( distance < PLACE_NEAREST || distance > PLACE_FARTHEST || !Fits ( place.kind, spot ) ) continue;

			bool apart = true;
			for ( size_t j = 0; j < places.size (); ++j )
				apart = apart && Orbits::Distance ( spot, Orbits::Spot ( places [j].x, places [j].y ) ) >= PLACE_APART + ( place.kind == SHIP || places [j].kind == SHIP ? 2 * SHIP_WAY : 0 );
			if ( !apart ) continue;

			std::vector <Orbits::Pass> passes, cameras;
			for ( int slot = 0; Listed ( slot ); ++slot ) {
				std::vector <Orbits::Pass> const some = Passes ( slot, station, spot, HoldOf ( 1 ), SATELLITE_LEAST_PASS, now, now + TWOMONTHS );
				passes.insert ( passes.end (), some.begin (), some.end () );
				if ( Controls ( slot ) & CAMERA ) cameras.insert ( cameras.end (), some.begin (), some.end () );
			}
			if ( LongestWait ( passes, now, now + TWOMONTHS ) > SATELLITE_WAIT_HOURS || LongestWait ( cameras, now, now + TWOMONTHS ) > SATELLITE_WAIT_HOURS ) continue;

			place.x = spot.x;
			place.y = spot.y;
			found = true;
			free.erase ( free.begin () + index );

		}
		if ( !found ) {
			g_console->WriteLine ( "WARNING : no room for a place without a cable" );
			continue;
		}

		std::vector <std::string> const owners = place.kind == BUNKER ? Owners ( 50, 64, taken ) : Owners ( 20, 50, taken );
		std::string const owner = owners.empty () ? "Government" : owners [0];
		taken.push_back ( owner );
		int const size = game->GetWorld ()->GetCompany ( owner.c_str () )->size;
		Computer *comp = MakeComputer ( SatelliteTexts::PlaceName ( place.kind, owner.c_str () ), owner.c_str (), COMPUTER_TYPE_SATELLITEPLACE, Orbits::Spot ( place.x, place.y ),
										place.kind == BUNKER ? TRACESPEED_BUNKER : TRACESPEED_PLACE );
		place.ip = comp->ip;
		places.push_back ( place );
		if ( !place.known ) {
			game->GetWorld ()->GetVLocation ( comp->ip )->SetListed ( false );
			game->GetWorld ()->GetVLocation ( comp->ip )->SetDisplayed ( false );
		}

		if ( place.kind == BUNKER ) {
			comp->security.AddSystem ( SECURITY_TYPE_PROXY, BUNKER_LEVEL );
			comp->security.AddSystem ( SECURITY_TYPE_FIREWALL, BUNKER_LEVEL );
			comp->security.AddSystem ( SECURITY_TYPE_MONITOR, BUNKER_LEVEL );
			comp->security.AddSystem ( SECURITY_TYPE_SENTRY, BUNKER_LEVEL );
		}
		else {
			AddByLevel ( comp, SECURITY_TYPE_PROXY, size, MINCOMPANYSIZE_PROXY );
			AddByLevel ( comp, SECURITY_TYPE_FIREWALL, size, MINCOMPANYSIZE_FIREWALL );
			AddByLevel ( comp, SECURITY_TYPE_MONITOR, size, MINCOMPANYSIZE_MONITOR );
			AddByLevel ( comp, SECURITY_TYPE_SENTRY, size, MINCOMPANYSIZE_SENTRY );
		}

		comp->databank.setSize ( PLACE_MEMORY );
		for ( int j = 0; j < 5; ++j ) {
			Data *file = new Data ();
			file->SetTitle ( SatelliteTexts::FileName ( place.kind ).c_str () );
			file->SetDetails ( DATATYPE_DATA, 2 + NumberGenerator::RandomNumber ( 4 ) );
			if ( !comp->databank.insert ( file ) ) file->Deleteme ( true );
		}
		GeneratePlaceScreens ( comp );

	}

}

void Satellites::Ensure ()
{

	if ( !satellites.empty () ) return;

	MakeStations ();
	MakeSatellites ();
	MakePlaces ();
	Dirty ();

}

// ============================================================================
// Pages


static UserIDScreen *Login ( std::string const &title, int nextpage, int difficulty )
{

	UserIDScreen *login = new UserIDScreen ();
	login->SetMainTitle ( title.c_str () );
	login->SetSubTitle ( "Log in" );
	login->SetDifficulty ( difficulty );
	login->SetNextPage ( nextpage );
	return login;

}

static GenericScreen *Page ( std::string const &title, char const *subtitle, int TYPE, int nextpage )
{

	GenericScreen *page = new GenericScreen ();
	page->SetMainTitle ( title.c_str () );
	page->SetSubTitle ( subtitle );
	page->SetScreenType ( TYPE );
	page->SetNextPage ( nextpage );
	return page;

}

static LogScreen *Logs ( std::string const &title, int nextpage )
{

	LogScreen *logs = new LogScreen ();
	logs->SetTarget ( LOGSCREEN_TARGET_ACCESSLOGS );
	logs->SetMainTitle ( title.c_str () );
	logs->SetSubTitle ( "Access Logs" );
	logs->SetNextPage ( nextpage );
	return logs;

}

void GenerateSatelliteScreens ( Computer *comp )
{

	int const slot = TheSatellites ().SlotOf ( comp->ip ), kind = slot == -1 ? Satellites::RELAY : Satellites::Kind ( slot );		// Not yet in the list when it is made
	std::string const title = comp->name;

	if ( title == SatelliteTexts::SatelliteName ( Satellites::NUMBERS ) ) {
		MessageScreen *nobody = new MessageScreen ();
		nobody->SetMainTitle ( title.c_str () );
		nobody->SetSubTitle ( "No answer" );
		nobody->SetTextMessage ( "A carrier, and a voice that reads digits.\n\nNothing up there listens." );
		nobody->SetButtonMessage ( "Disconnect" );
		nobody->SetNextPage ( -1 );
		comp->AddComputerScreen ( nobody, 0 );
		return;
	}

	comp->AddComputerScreen ( Login ( title, 1, kind == Satellites::SPY ? 90 : 50 ), 0 );
	comp->AddComputerScreen ( Page ( title, "Satellite control", SCREEN_SATELLITESCREEN, -1 ), 1 );
	comp->AddComputerScreen ( Page ( title, "Memory", SCREEN_FILESERVERSCREEN, 1 ), 2 );
	comp->AddComputerScreen ( Logs ( title, 1 ), 3 );

}

void GenerateStationScreens ( Computer *comp )
{

	std::string const title = comp->name;

	MessageScreen *welcome = new MessageScreen ();
	welcome->SetMainTitle ( title.c_str () );
	welcome->SetSubTitle ( STATION_COMPANY );
	welcome->SetTextMessage ( "Our dishes follow every satellite on the public list.\n\n"
							  "Rent one for a single pass, lock the signal with your own receiver,\n"
							  "and connect to the satellite through this station.\n\n"
							  "500 credits for each pass.  No contract, no questions." );
	welcome->SetButtonMessage ( "Continue" );
	welcome->SetNextPage ( 1 );
	comp->AddComputerScreen ( welcome, 0 );

	MenuScreen *menu = new MenuScreen ();
	menu->SetMainTitle ( title.c_str () );
	menu->SetSubTitle ( "Main Menu" );
	menu->AddOption ( "Timetable", "See what passes this station, and rent a pass", 2, 10 );
	menu->AddOption ( "Log in", "For the staff of the station", 3, 10 );
	menu->AddOption ( "View Logs", "View the access logs on this system", 4, 1 );
	comp->AddComputerScreen ( menu, 1 );

	comp->AddComputerScreen ( Page ( title, "Timetable", SCREEN_STATIONSCREEN, 1 ), 2 );
	comp->AddComputerScreen ( Login ( title, 1, 40 ), 3 );
	comp->AddComputerScreen ( Logs ( title, 1 ), 4 );

}

void GeneratePlaceScreens ( Computer *comp )
{

	std::string const title = comp->name;
	comp->AddComputerScreen ( Login ( title, 1, 50 ), 0 );

	MenuScreen *menu = new MenuScreen ();
	menu->SetMainTitle ( title.c_str () );
	menu->SetSubTitle ( comp->companyname );
	menu->AddOption ( "File Server", "Access the file server", 2 );
	menu->AddOption ( "View Logs", "View the access logs on this system", 3, 1 );
	menu->AddOption ( "Security", "View the security systems", 4, 1 );
	comp->AddComputerScreen ( menu, 1 );

	comp->AddComputerScreen ( Page ( title, "File server", SCREEN_FILESERVERSCREEN, 1 ), 2 );
	comp->AddComputerScreen ( Logs ( title, 1 ), 3 );
	comp->AddComputerScreen ( Page ( title, "Security", SCREEN_SECURITYSCREEN, 1 ), 4 );

}

// ============================================================================
// Time


void Satellites::MoveAll ()
{

	// Nothing of this is saved, it follows from the date

	long const now = Now ();
	for ( size_t i = 0; i < satellites.size (); ++i ) {
		VLocation *vl = game->GetWorld ()->GetVLocation ( satellites [i].ip.c_str () );
		if ( !vl ) continue;
		Orbits::Spot const spot = Position ( (int) i, now );
		vl->x = (int) spot.x;
		vl->y = (int) spot.y;
	}
	for ( size_t i = 0; i < places.size (); ++i ) {
		VLocation *vl = places [i].kind == SHIP ? game->GetWorld ()->GetVLocation ( places [i].ip.c_str () ) : NULL;
		if ( !vl ) continue;
		Orbits::Spot const spot = PlaceSpot ( (int) i, now );
		vl->x = (int) spot.x;
		vl->y = (int) spot.y;
	}

}

void Satellites::Update ()
{

	MoveAll ();

}

// ============================================================================
// Lines: station;ip and satellite;ip;changed;minutes and place;kind;ip;x;y;known


static std::vector <std::string> Fields ( std::string const &line )
{

	std::vector <std::string> fields;
	std::istringstream text ( line );
	std::string field;
	while ( std::getline ( text, field, ';' ) ) fields.push_back ( field );
	return fields;

}

void Satellites::Load ( DataFormat *data )
{

	char const *text = data->getData ( "satellites" );
	std::istringstream lines ( text ? text : "" );
	std::string line;
	while ( std::getline ( lines, line ) ) {
		std::vector <std::string> const fields = Fields ( line );
		if ( fields.size () == 2 && fields [0] == "station" ) stations.push_back ( fields [1] );
		else if ( fields.size () == 4 && fields [0] == "satellite" ) {
			Satellite satellite;
			satellite.ip = fields [1];
			satellite.orbit = Orbits::Orbit ( (int) satellites.size () );
			satellite.orbit.changed = atol ( fields [2].c_str () );
			satellite.orbit.minutes = atoi ( fields [3].c_str () );
			satellites.push_back ( satellite );
		}
		else if ( fields.size () == 6 && fields [0] == "place" ) {
			Place place;
			place.kind = std::max ( 0, std::min ( (int) BUNKER, atoi ( fields [1].c_str () ) ) );
			place.ip = fields [2];
			place.x = (float) atof ( fields [3].c_str () );
			place.y = (float) atof ( fields [4].c_str () );
			place.known = fields [5] == "1";
			places.push_back ( place );
		}
	}
	if ( satellites.size () != NUM_SATELLITES || stations.size () != NUM_STATIONS ) {		// An older world.  It gets them anew
		satellites.clear ();
		stations.clear ();
		places.clear ();
	}

}

void Satellites::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );
	std::ostringstream text;
	for ( size_t i = 0; i < stations.size (); ++i ) text << "station;" << stations [i] << "\n";
	for ( size_t i = 0; i < satellites.size (); ++i ) text << "satellite;" << satellites [i].ip << ";" << satellites [i].orbit.changed << ";" << satellites [i].orbit.minutes << "\n";
	for ( size_t i = 0; i < places.size (); ++i ) text << "place;" << places [i].kind << ";" << places [i].ip << ";" << places [i].x << ";" << places [i].y << ";" << ( places [i].known ? 1 : 0 ) << "\n";
	data->insert ( "satellites", text.str ().c_str (), DataFormat::TYPE_STRING );

}
