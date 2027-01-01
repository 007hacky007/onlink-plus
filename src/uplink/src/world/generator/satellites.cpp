#include "stdafx.h"

#include <math.h>
#include <string.h>

#include <algorithm>
#include <sstream>

#include "soundgarden.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "options/options.h"

#include "game/diary.h"
#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/connection.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/computer/logbank.h"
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
#include "world/generator/routes.h"
#include "world/generator/satellites.h"
#include "world/generator/satellitetexts.h"
#include "world/generator/worldgenerator.h"

#include "interface/interface.h"
#include "interface/localinterface/hud_interface.h"
#include "interface/remoteinterface/remoteinterface.h"

#include "mmgr.h"

static long const TWOMONTHS = 60 * 86400L;


Satellites &TheSatellites ()
{

	return game->GetWorld ()->plotgenerator.satellites;

}

static Player *Me ()
{

	return game->GetWorld ()->GetPlayer ();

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
// Who can hear them


Satellites::Satellites ()
{

	lockslot = lockreceiver = -1;
	lockversion = 1;
	warned = opening = false;

}

int Satellites::DishLevel () const
{

	return 0;

}

Orbits::Spot Satellites::ReceiverSpot ( int receiver ) const
{

	return SpotOf ( stations [receiver].c_str () );

}

std::string Satellites::ReceiverName ( int receiver ) const
{

	Computer const *comp = At ( stations [receiver] );
	char const *const first = "Ground station ";
	return !comp ? "" : strncmp ( comp->name, first, strlen ( first ) ) == 0 ? comp->name + strlen ( first ) : comp->name;

}

std::vector <int> Satellites::Receivers () const
{

	std::vector <int> receivers;
	long const now = Now ();
	for ( int i = 0; i < (int) stations.size (); ++i )
		for ( size_t j = 0; j < rents.size (); ++j )
			if ( rents [j].receiver == i && rents [j].paid && now >= rents [j].start - RENT_EARLY && now < rents [j].end ) {
				receivers.push_back ( i );
				break;
			}
	if ( DishLevel () ) receivers.push_back ( NUM_STATIONS );
	return receivers;

}

int Satellites::TunerVersion ()
{

	int best = 0;
	DataBank const &memory = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;
	for ( size_t i = 0; i < memory.GetDataSize (); ++i ) {
		Data const *file = memory.GetDataFile (i);
		if ( file && file->TYPE == DATATYPE_PROGRAM && strcmp ( file->title, "SDR_Tuner" ) == 0 ) best = std::max ( best, (int) file->version );
	}
	return best;

}

float Satellites::BestHold ()
{

	return HoldOf ( TunerVersion () );

}

// ============================================================================
// Passes that were rented or marked


static bool Earlier ( Orbits::Pass const &a, Orbits::Pass const &b )
{

	return a.start < b.start;

}

std::vector <Orbits::Pass> Satellites::Timetable ( int receiver, size_t most ) const
{

	Orbits::Spot const spot = ReceiverSpot ( receiver );
	long const now = Now ();
	std::vector <Orbits::Pass> passes;
	for ( long until = now; passes.size () < most && until < now + 5 * 86400L; ) {
		until += 6 * 3600;
		passes.clear ();
		for ( int slot = 0; slot < (int) satellites.size (); ++slot ) {
			if ( !Listed ( slot ) ) continue;
			std::vector <Orbits::Pass> const some = Passes ( slot, spot, spot, BestHold (), TIMETABLE_LEAST, now, until );
			passes.insert ( passes.end (), some.begin (), some.end () );
		}
	}
	std::sort ( passes.begin (), passes.end (), Earlier );
	if ( passes.size () > most ) passes.resize ( most );
	return passes;

}

std::vector <int> Satellites::Reaches ( int receiver, Orbits::Pass const &pass ) const
{

	std::vector <int> reached;
	Orbits::Pass common;
	for ( int i = 0; i < (int) places.size (); ++i )
		if ( places [i].known && Orbits::NextPass ( satellites [pass.slot].orbit, ReceiverSpot ( receiver ), PlaceSpot ( i, pass.start ), BestHold (), TIMETABLE_LEAST, pass.start, pass.end, common ) )
			reached.push_back ( i );
	return reached;

}

Satellites::Rent const *Satellites::FindRent ( int receiver, int slot, long when ) const
{

	for ( size_t i = 0; i < rents.size (); ++i )
		if ( rents [i].receiver == receiver && rents [i].slot == slot && when >= rents [i].start && when < rents [i].end ) return &rents [i];
	return NULL;

}

bool Satellites::AddRent ( int receiver, int slot, long when, bool paid )
{

	// It counts for the whole circle, so a better tuner can use more of it.  The clock stops for what the one of today can use

	Orbits::Spot const spot = ReceiverSpot ( receiver );
	Orbits::Pass whole, held;
	if ( !Orbits::NextPass ( satellites [slot].orbit, spot, spot, SATELLITE_RADIUS, 0, when, when + 1, whole ) ) return false;
	if ( !Orbits::NextPass ( satellites [slot].orbit, spot, spot, BestHold (), 0, when, whole.end, held ) ) held = whole;

	Rent rent;
	rent.slot = slot;
	rent.receiver = receiver;
	rent.start = whole.start;
	rent.end = whole.end;
	rent.alarm = ( paid ? held.start : when ) - PASS_WARNING;
	rent.paid = paid;
	rent.rung = rent.alarm <= Now ();
	{
		CrissCross::System::MutexHolder lock ( &m );
		Rent *found = const_cast <Rent *> ( FindRent ( receiver, slot, when ) );
		if ( found ) {
			rent.paid = rent.paid || found->paid;
			if ( paid ) { rent.alarm = found->alarm; rent.rung = found->rung; }			// Marked before, so the player knows when they want to begin
			*found = rent;
		}
		else if ( rents.size () < RENT_MOST ) rents.push_back ( rent );
		else return false;
	}
	Dirty ();
	return true;

}

bool Satellites::RentPass ( int station, int slot, long when )
{

	if ( station < 0 || station >= (int) stations.size () || slot < 0 || slot >= (int) satellites.size () || !Listed ( slot ) ) return false;
	Rent const *found = FindRent ( station, slot, when );
	if ( ( found && found->paid ) || Me ()->GetBalance () < RENT_PRICE || !AddRent ( station, slot, when, true ) ) return false;

	Me ()->ChangeBalance ( -RENT_PRICE, ( "Rent of ground station " + ReceiverName ( station ) ).c_str () );
	Diary::Write ( "satellite", "rented " + Name ( slot ) + " at " + ReceiverName ( station ) );
	return true;

}

bool Satellites::Mark ( int receiver, int slot, long when )
{

	return AddRent ( receiver, slot, when, false );

}

bool Satellites::Rented ( int receiver, int slot ) const
{

	if ( receiver == NUM_STATIONS ) return DishLevel () > 0;
	long const now = Now ();
	for ( size_t i = 0; i < rents.size (); ++i )
		if ( rents [i].receiver == receiver && rents [i].slot == slot && rents [i].paid && now >= rents [i].start - RENT_EARLY && now < rents [i].end ) return true;
	return false;

}

bool Satellites::PassNow () const
{

	long const now = Now ();
	for ( size_t i = 0; i < rents.size (); ++i ) if ( now >= rents [i].alarm && now < rents [i].end ) return true;
	return LineSlot () != -1;

}

long Satellites::NextStop () const
{

	long const now = Now ();
	long stop = 0;
	for ( size_t i = 0; i < rents.size (); ++i )
		if ( !rents [i].rung && rents [i].alarm > now && ( !stop || rents [i].alarm < stop ) ) stop = rents [i].alarm;
	if ( LineSlot () != -1 ) {
		long const end = now + std::max ( 1, SecondsLeft () );
		if ( !stop || end < stop ) stop = end;
	}
	return stop;

}

void Satellites::UpdateRents ()
{

	long const now = Now ();
	for ( size_t i = rents.size (); i-- > 0; ) {
		if ( !rents [i].rung && now >= rents [i].alarm ) {
			{
				CrissCross::System::MutexHolder lock ( &m );
				rents [i].rung = true;
			}
			Dirty ();
			HUDInterface::NormalSpeed ();
			SgPlaySound ( "sounds/tracebleep.wav", false );
		}
		if ( now >= rents [i].end ) {
			{
				CrissCross::System::MutexHolder lock ( &m );
				rents.erase ( rents.begin () + i );
			}
			Dirty ();
		}
	}

}

// ============================================================================
// The signal


bool Satellites::InReach ( int slot, Orbits::Spot const &spot, float radius ) const
{

	return Orbits::Distance ( Position ( slot, Now () ), spot ) <= radius;

}

float Satellites::Hold () const
{

	return HoldOf ( lockversion );

}

bool Satellites::Lock ( int receiver, int slot, int version )
{

	if ( slot < 0 || slot >= (int) satellites.size () || !Comp ( slot ) || !InReach ( slot, ReceiverSpot ( receiver ), HoldOf ( version ) ) ) return false;
	lockslot = slot;
	lockreceiver = receiver;
	lockversion = version;
	if ( !Listed ( slot ) && !satellites [slot].found ) {
		{
			CrissCross::System::MutexHolder lock ( &m );
			satellites [slot].found = true;
		}
		Dirty ();
		Diary::Write ( "satellite", "found " + Name ( slot ) );
	}
	return true;

}

float Satellites::Speed () const
{

	int const slot = LineSlot () != -1 ? LineSlot () : lockslot;
	if ( slot == -1 || lockreceiver == -1 ) return 0;

	// Best over the middle between both ends, a third at the edge

	Orbits::Spot const here = ReceiverSpot ( lockreceiver ), there = LinePlace () == -1 ? here : PlaceSpot ( LinePlace (), Now () ), spot = Position ( slot, Now () );
	float const hold = Hold (), least = std::min ( 0.99f, Orbits::Distance ( here, there ) / 2 / hold );
	float const away = ( std::max ( Orbits::Distance ( here, spot ), Orbits::Distance ( there, spot ) ) / hold - least ) / ( 1 - least );
	return LINK_SPEED [lockreceiver == NUM_STATIONS ? DishLevel () : 0] * ( 1 - 2 / 3.0f * std::max ( 0.0f, std::min ( 1.0f, away ) ) );

}

void Satellites::Unlock ()
{

	lockslot = lockreceiver = -1;

}

// ============================================================================
// The line


static std::string const NO_CABLE = "No cable. Reached by satellite.";
static std::string const LAST_PLACE = "A satellite is the last place of a route.";


std::string Satellites::Refuses ( Connection const *connection ) const
{

	int const last = (int) connection->vlocations.size () - 1;
	int slot = -1;
	for ( int i = 1; i <= last; ++i ) {
		char const *ip = connection->vlocations.get (i);
		if ( PlaceOf ( ip ) != -1 && !( opening && i == last ) ) return NO_CABLE;
		if ( SlotOf ( ip ) == -1 ) continue;
		if ( i != last && !( opening && i == last - 1 ) ) return LAST_PLACE;
		slot = SlotOf ( ip );
	}
	if ( slot == -1 ) return "";

	int const before = last - ( opening ? 2 : 1 );
	int receiver = NUM_STATIONS;
	if ( before > 0 ) {
		receiver = StationOf ( connection->vlocations.get ( before ) );
		if ( receiver == -1 ) return DishLevel () ? "The dish talks to the satellite directly. Take out the places between." : "No receiver. Rent a pass at a ground station, or use your own dish.";
	}
	else if ( !DishLevel () ) return "No receiver. Rent a pass at a ground station, or use your own dish.";

	if ( !Rented ( receiver, slot ) ) return "You have not rented this pass.";
	if ( lockslot != slot || lockreceiver != receiver || !InReach ( slot, ReceiverSpot ( receiver ), Hold () ) ) return "No signal. Lock it with the SDR_Tuner.";
	return "";

}

std::string Satellites::RefusesOnMap ( Connection const *connection, char const *ip ) const
{

	if ( PlaceOf ( ip ) != -1 ) return NO_CABLE;
	bool const behind = connection->GetTarget () && SlotOf ( connection->GetTarget () ) != -1;
	return behind && SlotOf ( ip ) == -1 ? LAST_PLACE : "";							// Another satellite takes its place

}

int Satellites::LineSlot () const
{

	Player *player = Me ();
	if ( !player->IsConnected () ) return -1;
	LList <char *> const &way = player->GetConnection ()->vlocations;
	for ( size_t i = way.size (); i-- > 1; ) if ( SlotOf ( way.get (i) ) != -1 ) return SlotOf ( way.get (i) );
	return -1;

}

int Satellites::LinePlace () const
{

	return LineSlot () == -1 ? -1 : PlaceOf ( Me ()->GetConnection ()->GetTarget () );

}

bool Satellites::Direct () const
{

	return LineSlot () != -1 && SlotOf ( Me ()->GetConnection ()->vlocations.get ( 1 ) ) != -1;

}

int Satellites::SecondsLeft () const
{

	int const slot = LineSlot () != -1 ? LineSlot () : lockslot;
	if ( slot == -1 || lockreceiver == -1 ) return -1;
	long const now = Now ();
	Orbits::Spot const here = ReceiverSpot ( lockreceiver );
	Orbits::Pass pass;
	if ( !Orbits::NextPass ( satellites [slot].orbit, here, LinePlace () == -1 ? here : PlaceSpot ( LinePlace (), now ), Hold (), 0, now, now + 1, pass ) ) return 0;
	return (int) ( pass.end - now );

}

static std::vector <std::string> Way ()
{

	std::vector <std::string> way;
	LList <char *> const &ips = Me ()->GetConnection ()->vlocations;
	for ( size_t i = 1; i < ips.size (); ++i ) way.push_back ( ips.get (i) );
	return way;

}

bool Satellites::OpenLink ( char const *ip )
{

	int const slot = LineSlot (), place = PlaceOf ( ip );
	if ( slot == -1 || LinePlace () != -1 || place == -1 || !( Controls ( slot ) & TRANSPONDER ) || !InReach ( slot, PlaceSpot ( place, Now () ), Hold () ) ) return false;

	// A new line over the same way, so the logs are those of every other server

	std::vector <std::string> const way = Way ();
	Connection *connection = Me ()->GetConnection ();
	connection->Disconnect ();
	for ( size_t i = 0; i < way.size (); ++i ) connection->AddVLocation ( way [i].c_str () );
	connection->AddVLocation ( ip );
	opening = true;
	bool const open = Routes::Open ();
	opening = false;
	if ( open ) Diary::Write ( "satellite", "link from " + Name ( slot ) + " to " + At ( ip )->name );
	return open;

}

bool Satellites::CanHopTo ( int slot ) const
{

	int const place = LinePlace ();
	if ( place == -1 || slot == LineSlot () || lockreceiver == -1 || !Comp ( slot ) || !( Controls ( slot ) & TRANSPONDER ) ) return false;
	if ( lockreceiver == NUM_STATIONS ? DishLevel () < 2 : !Rented ( lockreceiver, slot ) ) return false;
	return Me ()->HasAccount ( satellites [slot].ip.c_str () ) != -1 && InReach ( slot, ReceiverSpot ( lockreceiver ), Hold () ) && InReach ( slot, PlaceSpot ( place, Now () ), Hold () );

}

bool Satellites::HopTo ( int slot )
{

	if ( !CanHopTo ( slot ) ) return false;

	Connection *connection = Me ()->GetConnection ();
	size_t const position = connection->vlocations.size () - 2;
	connection->ReplaceVLocation ( position, satellites [slot].ip.c_str () );
	lockslot = slot;
	warned = false;

	char number [16];
	UplinkSnprintf ( number, sizeof ( number ), "%lu", connection->bounceid );
	AccessLog *log = new AccessLog ();
	log->SetProperties ( &(game->GetWorld ()->date), connection->vlocations.get ( position - 1 ), connection->owner->name, LOG_NOTSUSPICIOUS, LOG_TYPE_BOUNCE );
	log->SetData1 ( connection->GetTarget () );
	log->SetData2 ( number );
	Comp ( slot )->logbank.AddLog ( log );
	Diary::Write ( "satellite", "hopped to " + Name ( slot ) );
	return true;

}

void Satellites::Cut ( char const *reason )
{

	Diary::Write ( "satellite", "line cut, " + Name ( LineSlot () ) + ": " + reason );
	Me ()->GetConnection ()->Disconnect ();
	game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();
	Routes::ShowLost ( reason );

}

void Satellites::UpdateLine ()
{

	int const slot = LineSlot ();
	bool const holds = lockslot != -1 && Comp ( lockslot ) && ( lockreceiver != NUM_STATIONS || DishLevel () ) && InReach ( lockslot, ReceiverSpot ( lockreceiver ), Hold () );
	if ( slot != -1 ) {
		if ( lockslot != slot )																Cut ( "The receiver has lost the signal." );
		else if ( !holds )																	Cut ( "The satellite has set." );
		else if ( LinePlace () != -1 && !InReach ( slot, PlaceSpot ( LinePlace (), Now () ), Hold () ) )	Cut ( "The satellite has set at the other end." );
		else if ( SecondsLeft () <= PASS_WARNING && !warned ) {
			warned = true;
			SgPlaySound ( "sounds/tracebleep.wav", false );
		}
	}
	else warned = false;
	if ( !holds ) Unlock ();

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
		vl->x = std::min ( VIRTUAL_WIDTH - 1, (int) spot.x );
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

	if ( satellites.empty () ) return;
	MoveAll ();
	UpdateLine ();
	UpdateRents ();

}

// ============================================================================
// Lines: station;ip and satellite;ip;changed;minutes;found and place;kind;ip;x;y;known and rent;slot;receiver;start;end;alarm;paid;rung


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
		else if ( fields.size () == 5 && fields [0] == "satellite" ) {
			Satellite satellite;
			satellite.ip = fields [1];
			satellite.orbit = Orbits::Orbit ( (int) satellites.size () );
			satellite.orbit.changed = atol ( fields [2].c_str () );
			satellite.orbit.minutes = atoi ( fields [3].c_str () );
			satellite.found = fields [4] == "1";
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
		else if ( fields.size () == 8 && fields [0] == "rent" ) {
			Rent rent;
			rent.slot = atoi ( fields [1].c_str () );
			rent.receiver = atoi ( fields [2].c_str () );
			rent.start = atol ( fields [3].c_str () );
			rent.end = atol ( fields [4].c_str () );
			rent.alarm = atol ( fields [5].c_str () );
			rent.paid = fields [6] == "1";
			rent.rung = fields [7] == "1";
			if ( rent.slot >= 0 && rent.slot < NUM_SATELLITES && rent.receiver >= 0 && rent.receiver <= NUM_STATIONS ) rents.push_back ( rent );
		}
	}
	if ( satellites.size () != NUM_SATELLITES || stations.size () != NUM_STATIONS ) {		// An older world.  It gets them anew
		satellites.clear ();
		stations.clear ();
		places.clear ();
		rents.clear ();
	}

}

void Satellites::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );
	std::ostringstream text;
	for ( size_t i = 0; i < stations.size (); ++i ) text << "station;" << stations [i] << "\n";
	for ( size_t i = 0; i < satellites.size (); ++i ) text << "satellite;" << satellites [i].ip << ";" << satellites [i].orbit.changed << ";" << satellites [i].orbit.minutes << ";" << satellites [i].found << "\n";
	for ( size_t i = 0; i < places.size (); ++i ) text << "place;" << places [i].kind << ";" << places [i].ip << ";" << places [i].x << ";" << places [i].y << ";" << ( places [i].known ? 1 : 0 ) << "\n";
	for ( size_t i = 0; i < rents.size (); ++i )
		text << "rent;" << rents [i].slot << ";" << rents [i].receiver << ";" << rents [i].start << ";" << rents [i].end << ";" << rents [i].alarm << ";" << rents [i].paid << ";" << rents [i].rung << "\n";
	data->insert ( "satellites", text.str ().c_str (), DataFormat::TYPE_STRING );

}
