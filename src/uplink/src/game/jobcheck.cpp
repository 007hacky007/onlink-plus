
/*

  Job check

	Plays the new jobs and their tools in a test build, and tells about
	the people in the databases.  Builds for players leave it out

  */

#ifndef MOD_PORT

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "eclipse.h"
#include "gucci.h"
#include "soundgarden.h"
#include "vanbakel.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/data/data.h"

#define protected public
#include "world/generator/plotgenerator.h"
#include "world/generator/tokens.h"
#include "world/generator/jobs.h"
#include "world/generator/sniffers.h"
#include "world/generator/retina.h"
#include "world/generator/surprises.h"
#include "world/generator/missiongenerator.h"
#include "interface/taskmanager/tokencloner.h"
#include "interface/taskmanager/arppoisoner.h"
#include "interface/taskmanager/lanscan.h"
#include "interface/taskmanager/retinaprinter.h"
#include "interface/remoteinterface/medicalscreen_interface.h"
#include "interface/remoteinterface/criminalscreen_interface.h"
#include "interface/remoteinterface/academicscreen_interface.h"
#include "interface/remoteinterface/recordscreen_interface.h"
#include "interface/remoteinterface/socialsecurityscreen_interface.h"
#include "interface/localinterface/lan_interface.h"
#undef protected

#include "world/world.h"
#include "world/connection.h"
#include "world/message.h"
#include "world/rating.h"
#include "world/person.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/company/news.h"
#include "world/company/sale.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/computer/gatewaydef.h"
#include "world/computer/lancomputer.h"
#include "world/computer/lanmonitor.h"
#include "world/computer/computerscreen/passwordscreen.h"
#include "world/computer/computerscreen/tokenscreen.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/computer/computerscreen/highsecurityscreen.h"
#include "world/computer/computerscreen/menuscreen.h"
#include "world/computer/computerscreen/retinascreen.h"
#include "world/computer/recordbank.h"
#include "world/computer/securitysystem.h"
#include "world/generator/freight.h"
#include "world/generator/newsdatabase.h"
#include "world/generator/newsgenerator.h"
#include "world/generator/medical.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/worldgenerator.h"
#include "world/generator/contracts.h"
#include "world/generator/namegenerator.h"
#include "world/generator/routes.h"

#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/remoteinterfacescreen.h"
#include "interface/remoteinterface/contactscreen_interface.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/bbsscreen.h"
#include "interface/taskmanager/taskmanager.h"

#include "mmgr.h"


static Player *Me ()
{

	return game->GetWorld ()->GetPlayer ();

}

static void Go ( char const *ip )
{

	Connection *connection = Me ()->GetConnection ();
	if ( connection->Connected () ) connection->Disconnect ();
	connection->Reset ();
	connection->AddVLocation ( Me ()->localhost );
	connection->AddVLocation ( IP_INTERNIC );
	connection->AddVLocation ( ip );
	connection->Connect ();
	game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();

}

static void Leave ()
{

	Me ()->GetConnection ()->Disconnect ();
	Me ()->GetConnection ()->Reset ();
	game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();

}


// ============================================================================
// Faces


static void Faces ()
{

	// How the people of this new world share the pictures

	std::map <int, int> shared;
	int most = 0, none = 0, wrong = 0;

	DArray <Person *> *people = game->GetWorld ()->people.ConvertToDArray ();
	for ( size_t i = 0; i < people->size (); ++i ) {

		if ( !people->valid ( i ) ) continue;
		Person *person = people->get ( i );
		if ( person == game->GetWorld ()->GetPlayer () || person->photoindex >= 1000 ) continue;

		int const photo = person->photoindex;
		if ( photo == 0 ) { ++none; continue; }
		if ( ++shared [photo] > most ) most = shared [photo];
		if ( person->female != ( ( photo > 25 && photo <= 50 ) || photo > 200 ) ) ++wrong;

	}
	delete people;

	std::set <int> men, women;
	Person::ShufflePhotos ();
	for ( int i = 0; i < 57; ++i ) men.insert ( Person::DealPhoto ( false, 20 + i % 50 ) );
	for ( int i = 0; i < 53; ++i ) women.insert ( Person::DealPhoto ( true, 20 + i % 50 ) );

	printf ( "Driver: check faces men %d of 57, women %d of 53, most %d, none %d, wrong %d\n",
			 (int) men.size (), (int) women.size (), most, none, wrong );

}


// ============================================================================
// Token locks

static int const LOCKPAGE = 20;								// Behind the pages that the database has
static int const MENUPAGE = 4;

static void Token ( char const *what )
{

	static Date shown;

	Tokens &tokens = game->GetWorld ()->plotgenerator.tokens;
	RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();
	Computer *comp = game->GetWorld ()->GetComputer ( COMPUTERNAME_MEDICALDATABASE );

	if ( strcmp ( what, "codes" ) == 0 ) {

		Date date ( 0, 0, 12, 1, 1, 2010 );
		int same = 0;
		std::string const first = Tokens::CodeAt ( comp->ip, Tokens::Step ( &date ) );
		while ( Tokens::CodeAt ( comp->ip, Tokens::Step ( &date ) ) == first ) {
			date.AdvanceSecond ( 1 );
			++same;
		}

		int changed = 0;
		std::string before = first;
		for ( int i = 1; i <= 2000; ++i ) {
			std::string const code = Tokens::CodeAt ( comp->ip, Tokens::Step ( &date ) );
			if ( code != before ) ++changed;
			before = code;
			date.AdvanceSecond ( 5 );
		}

		printf ( "Driver: check codes same %d, changed %d of 2000, digits %d, other lock %d\n", same, changed,
				 (int) first.size (), Tokens::CodeAt ( IP_INTERNIC, Tokens::Step ( &date ) ) != Tokens::CodeAt ( comp->ip, Tokens::Step ( &date ) ) );

	}
	else if ( strcmp ( what, "lock" ) == 0 || strcmp ( what, "traced" ) == 0 || strcmp ( what, "early" ) == 0 ) {

		if ( !comp->screens.valid ( LOCKPAGE ) ) {
			TokenScreen *screen = new TokenScreen ();
			screen->SetMainTitle ( comp->name );
			screen->SetSubTitle ( "Token required" );
			screen->SetNextPage ( MENUPAGE );
			comp->AddComputerScreen ( screen, LOCKPAGE );
		}

		static int const action = comp->traceaction;
		comp->traceaction = *what == 't' ? action : 0;
		tokens.Forget ( comp->ip );
		Go ( comp->ip );
		remote->RunScreen ( LOCKPAGE );
		shown.SetDate ( &(game->GetWorld ()->date) );

		if ( *what != 'e' ) return;

		game->GetInterface ()->GetTaskManager ()->RunSoftware ( "Token_Cloner", 1.0f );
		TokenCloner *cloner = (TokenCloner *) SvbGetTask ( "Token_Cloner" );
		int opened = 0, kept = 0;
		for ( int i = 0; i < 400; ++i ) {
			remote->RunScreen ( LOCKPAGE );
			tokens.Hear ( comp->ip );
			tokens.entries.back ().count = Tokens::CodesNeeded ( 1.0f ) - 1;
			cloner->ip = comp->ip;
			cloner->UseNow ();
			if ( remote->GetInterfaceScreen ()->ScreenID () != SCREEN_TOKENSCREEN ) ++opened;
			else if ( tokens.Heard ( comp->ip ) ) ++kept;
		}
		SvbRemoveTask ( cloner );
		printf ( "Driver: check early %d of %d, kept %d\n", opened, 400, kept );
		Leave ();

	}
	else if ( strcmp ( what, "state" ) == 0 ) {

		int seconds = 0;
		while ( seconds < 600 && shown.Before ( &(game->GetWorld ()->date) ) ) {
			shown.AdvanceSecond ( 1 );
			++seconds;
		}
		RemoteInterfaceScreen *screen = remote->GetInterfaceScreen ();
		printf ( "Driver: check token heard %d, open %d, after %d\n", tokens.Heard ( comp->ip ),
				 Me ()->IsConnected () && screen && screen->ScreenID () != SCREEN_TOKENSCREEN, seconds );

	}
	else if ( strcmp ( what, "leave" ) == 0 ) Leave ();
	else printf ( "Driver: check new token %s is unknown\n", what );

}


// ============================================================================
// The freight database

static void FreightCheck ( char const *what )
{

	static char const *const KNOWN = "FC-000007";

	Date const *now = &(game->GetWorld ()->date);
	Computer *comp = game->GetWorld ()->GetComputer ( COMPUTERNAME_FREIGHTDATABASE );

	if ( strcmp ( what, "shop" ) == 0 ) {						// The new tools that Uplink really sells in this world
		char const *const tools [] = { "Token_Cloner", "Packet_Sniffer", "ARP_Poisoner", "Retina_Printer", "Latency_Masker", "Ping" };
		int versions = 0;
		LList <Sale *> &sales = ( (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" ) )->sw_sales;
		for ( size_t i = 0; i < sales.size (); ++i )
			for ( int j = 0; j < 6; ++j )
				if ( strcmp ( sales.get (i)->title, tools [j] ) == 0 )
					for ( size_t k = 0; k < sales.get (i)->versions.size (); ++k )
						versions += sales.get (i)->versions.valid (k) && sales.get (i)->versions.get (k)->data > 0;		// The first one is empty
		printf ( "Driver: check sold %d versions of new tools\n", versions );
	}
	else if ( strcmp ( what, "state" ) == 0 ) {

		int computers = 0, waiting = 0, departed = 0, wrong = 0;
		DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
		for ( size_t i = 0; i < all->size (); ++i )
			if ( all->valid (i) && strcmp ( all->get (i)->name, COMPUTERNAME_FREIGHTDATABASE ) == 0 ) ++computers;
		delete all;

		if ( !comp ) { printf ( "Driver: check freight 0 0 0 0 0 0 0 0\n" ); return; }

		RecordBank &bank = comp->recordbank;
		for ( int i = bank.FindNextRecord ( OID_FREIGHTRECORD ); i != -1; i = bank.FindNextRecord ( OID_FREIGHTRECORD, i ) ) {
			FreightRecord *record = (FreightRecord *) bank.GetRecord ( i );
			if ( record->getDeparture ()->After ( now ) ) ++waiting;
			else ++departed;
			if ( !game->GetWorld ()->GetCompany ( record->getFieldValue ( "Sender" ) ) ||
				 !game->GetWorld ()->GetCompany ( record->getFieldValue ( "Receiver" ) ) ||
				 !*record->getFieldValue ( "Destination" ) || !*record->getFieldValue ( "Contents" ) || record->getUnits () < 5 ) ++wrong;
		}

		printf ( "Driver: check freight computers %d, proxy %d, monitor %d, speed %d, waiting %d, departed %d, listed %d, wrong %d\n",
				 computers, (int) comp->security.GetSystemType ( SECURITY_TYPE_PROXY )->level,
				 (int) comp->security.GetSystemType ( SECURITY_TYPE_MONITOR )->level, comp->tracespeed, waiting, departed,
				 game->GetWorld ()->GetVLocation ( comp->ip )->listed, wrong );

	}
	else if ( strcmp ( what, "known" ) == 0 ) {

		// One that the steps of the test can type, and the password

		int const index = comp->recordbank.FindNextRecord ( OID_FREIGHTRECORD );
		FreightRecord *record = (FreightRecord *) comp->recordbank.GetRecord ( index );
		Date departure;
		departure.SetDate ( now );
		departure.AdvanceDay ( 5 );
		record->setName ( KNOWN );
		record->setDeparture ( &departure );

		LogInRecord *admin = (LogInRecord *) comp->recordbank.GetRecordFromName ( RECORDBANK_ADMIN );
		Me ()->GiveOrRemoveCode ( comp->ip, RECORDBANK_ADMIN, admin->getPassword () );
		comp->traceaction = 0;

	}
	else if ( strcmp ( what, "open" ) == 0 )
		comp->security.GetSystemType ( SECURITY_TYPE_PROXY )->enabled = false;
	else if ( strcmp ( what, "depart" ) == 0 )
		Freight::Find ( KNOWN )->setDeparture ( now );
	else if ( strcmp ( what, "tell" ) == 0 )
		printf ( "Driver: check receiver %s\n", Freight::Find ( KNOWN )->getFieldValue ( "Receiver" ) );

}


// ============================================================================
// An agent who could just have reached this tier, with what the rating can pay for.
// The owner's saved agents are made with it as well

struct Tool { int tier; char const *name; int version; };

static Tool const TOOLS [] = {
	{ 3, "File_Copier", 1 }, { 3, "File_Deleter", 1 }, { 3, "Trace_Tracker", 1 }, { 3, "Password_Breaker", 1 },
	{ 3, "Log_Deleter", 2 }, { 3, "Proxy_Disable", 1 },
	{ 4, "Proxy_Disable", 2 }, { 4, "Firewall_Disable", 2 }, { 4, "Decypher", 1 },
	{ 5, "Token_Cloner", 1 }, { 5, "Proxy_Bypass", 3 }, { 5, "Firewall_Bypass", 3 }, { 5, "Monitor_Bypass", 3 }, { 5, "Decypher", 3 },
	{ 6, "LAN_Scan", 1 }, { 6, "LAN_Probe", 2 }, { 6, "LAN_Spoof", 2 }, { 6, "LAN_Force", 2 },
	{ 8, "Proxy_Bypass", 5 }, { 8, "Firewall_Bypass", 5 }, { 8, "Monitor_Bypass", 5 },
	{ 8, "LAN_Probe", 3 }, { 8, "LAN_Spoof", 3 }, { 8, "LAN_Force", 3 }
};

struct Career { int tier, rating, cpu, ram, memory, credits; };			// cpu and ram: items to add

static Career const CAREERS [] = {
	{ 3, 3, 0, 0, 0, 12000 }, { 4, 5, 100, 0, 8, 20000 }, { 5, 5, 200, 16, 24, 40000 },
	{ 6, 6, 200, 32, 40, 60000 }, { 8, 7, 400, 64, 72, 90000 }
};

static void Agent ( int tier )
{

	Career const *career = NULL;
	for ( size_t i = 0; i < sizeof ( CAREERS ) / sizeof ( CAREERS [0] ); ++i )
		if ( CAREERS [i].tier == tier ) career = &CAREERS [i];
	if ( !career ) { printf ( "Driver: check agent of tier %d is unknown\n", tier ); return; }

	Gateway *gateway = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
	if ( tier >= 5 ) {
		GatewayDef *best = NULL;
		DArray <GatewayDef *> &defs = game->GetWorld ()->gatewaydefs;
		for ( size_t i = 0; i < defs.size (); ++i )
			if ( defs.valid (i) && defs.get (i) && defs.get (i)->maxmemory * 8 >= (size_t) ( 24 + career->memory ) && defs.get (i)->bandwidth >= 4 &&
				 ( !best || defs.get (i)->cost < best->cost ) ) best = defs.get (i);
		if ( best ) gateway->SetGateway ( best );
	}
	if ( career->cpu ) gateway->GiveCPU ( career->cpu == 100 ? "CPU ( 100 GHz )" : career->cpu == 200 ? "CPU ( Turbo 200 GHz )" : "CPU ( Nano 400 GHz )" );
	if ( career->ram ) gateway->GiveRAM ( career->ram == 16 ? "RAM ( 16 GB )" : career->ram == 32 ? "RAM ( 32 GB )" : "RAM ( 64 GB )" );
	if ( career->memory ) gateway->ChangeMemorySize ( career->memory );
	if ( tier >= 5 ) gateway->GiveHUDUpgrade ( HUDUPGRADE_CONNECTIONANALYSIS );
	if ( tier >= 6 ) gateway->GiveHUDUpgrade ( HUDUPGRADE_LANVIEW );

	Me ()->rating.SetUplinkRating ( career->rating );
	Me ()->ChangeBalance ( career->credits - Me ()->GetBalance (), "Savings" );

	// The newest version of each tool that this tier has

	int missing = 0;
	for ( size_t i = 0; i < sizeof ( TOOLS ) / sizeof ( TOOLS [0] ); ++i ) {
		Tool const &tool = TOOLS [i];
		if ( tool.tier > tier ) continue;
		bool newer = false;
		for ( size_t j = i + 1; j < sizeof ( TOOLS ) / sizeof ( TOOLS [0] ); ++j )
			if ( TOOLS [j].tier <= tier && strcmp ( TOOLS [j].name, tool.name ) == 0 ) newer = true;
		if ( newer ) continue;
		int upgrade = 0;
		while ( upgrade < NUM_STARTINGSOFTWAREUPGRADES &&
				( strcmp ( SOFTWARE_UPGRADES [upgrade].name, tool.name ) != 0 || SOFTWARE_UPGRADES [upgrade].data != tool.version ) ) ++upgrade;
		if ( upgrade == NUM_STARTINGSOFTWAREUPGRADES ) { ++missing; continue; }
		Data *data = new Data ();
		data->SetTitle ( tool.name );
		data->SetDetails ( DATATYPE_PROGRAM, SOFTWARE_UPGRADES [upgrade].size, 0, 0, 0, (float) tool.version, SOFTWARE_UPGRADES [upgrade].TYPE );
		if ( !gateway->databank.insert ( data ) ) ++missing;
	}

	printf ( "Driver: check agent tier %d, %d GHz, %d GB memory, %d credits, missing %d\n", tier, (int) gateway->GetCPUSpeed (),
			 (int) gateway->memorysize, Me ()->GetBalance (), missing );

}


// ============================================================================
// Jobs

static CompanyUplink *Uplink ()
{

	return (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );

}

static int Mails ( char const *subject )
{

	int found = 0;
	for ( size_t i = 0; i < Me ()->messages.size (); ++i )
		found += strstr ( Me ()->messages.get (i)->GetSubject (), subject ) != NULL;
	return found;

}

static void TakeFromList ( Mission *mission )
{

	LList <Mission *> &offered = Uplink ()->missions;
	for ( size_t i = 0; i < offered.size (); ++i )
		if ( offered.get (i) == mission ) { offered.remove (i); return; }

}

static Mission *Job ()
{

	return Me ()->missions.size () ? Me ()->missions.get ( Me ()->missions.size () - 1 ) : NULL;

}

// Over so many public servers. Each of them holds up the trace for two seconds

static void Route ( char const *ip, int hops )
{

	Connection *connection = Me ()->GetConnection ();
	if ( connection->Connected () ) connection->Disconnect ();
	connection->Reset ();
	connection->AddVLocation ( Me ()->localhost );
	connection->AddVLocation ( IP_INTERNIC );

	std::vector <char const *> servers;
	DArray <VLocation *> *all = game->GetWorld ()->locations.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i ) {
		if ( !all->valid (i) || !all->get (i)->listed || strcmp ( all->get (i)->ip, ip ) == 0 ) continue;
		Computer *comp = all->get (i)->GetComputer ();
		if ( comp && comp->TYPE == COMPUTER_TYPE_PUBLICACCESSSERVER && Me ()->HasAccount ( comp->ip ) == -1 ) servers.push_back ( comp->ip );
	}
	delete all;

	// With a Route Limiter always the nearest one, a little in the direction of the target

	bool const planned = Routes::Limit ( game->GetWorld ()->GetVLocation ( ip )->GetComputer () ) != 0;
	while ( connection->GetSize () < hops + 1 && !servers.empty () ) {
		size_t best = 0;
		int way = 0;
		for ( size_t i = 0; i < ( planned ? servers.size () : 1 ); ++i ) {
			int const next = 4 * Routes::LinkDelay ( connection->GetTarget (), servers [i] ) + Routes::LinkDelay ( servers [i], ip );
			if ( i == 0 || next < way ) { best = i; way = next; }
		}
		connection->AddVLocation ( servers [best] );
		servers.erase ( servers.begin () + best );
	}

	connection->AddVLocation ( ip );
	if ( !Routes::Open () ) printf ( "Driver: check route refused, %d ms\n", Routes::Delay ( connection ) );
	printf ( "Driver: check route of %d places, trace of %d seconds\n", connection->GetSize (), Me ()->TimeRemaining () );

}

// The answer to the client, like that of the mail screen

static bool Report ( Mission *mission, Data *file )
{

	Message *message = new Message ();
	message->SetTo ( mission->contact );
	message->SetFrom ( "PLAYER" );
	message->SetSubject ( mission->description );
	message->SetBody ( mission->description );
	if ( file ) message->AttachData ( file );
	bool const done = MissionGenerator::IsMissionComplete ( mission, Me (), message );
	message->Deleteme ( true );
	if ( done )
		for ( size_t i = 0; i < Me ()->missions.size (); ++i )
			if ( Me ()->missions.get (i) == mission ) Me ()->RemoveMission ( i );
	return done;

}

// How many of 400 jobs of a tier are of that kind

static int Share ( int tier, int TYPE, int &made )
{

	int found = 0;
	std::vector <Mission *> batch;
	for ( int i = 1; i <= 400; ++i ) {
		Mission *mission = MissionGenerator::GenerateTierMission ( tier );
		if ( mission ) {
			++made;
			found += mission->TYPE == TYPE;
			batch.push_back ( mission );
		}
		if ( i % 40 != 0 ) continue;
		for ( size_t j = 0; j < batch.size (); ++j ) {
			MissionGenerator::RemoveFromTierList ( batch [j] );
			TakeFromList ( batch [j] );
			batch [j]->Deleteme ( true );
		}
		batch.clear ();
	}
	return found;

}

static void ManyShippings ()
{

	int made = 0, impossible = 0, twice = 0, soonest = 1000, latest = 0, offers = 0;
	double sum = 0;

	for ( int tries = 0; made < 1000 && tries < 5000; ) {

		std::vector <Mission *> batch;
		std::set <std::string> consignments;
		while ( batch.size () < 25 && made < 1000 && tries < 5000 ) {
			++tries;
			Mission *mission = Jobs::Shipping ( WorldGenerator::GetRandomCompany (), MINDIFFICULTY_MISSION_SHIPPING );
			if ( !mission ) continue;
			++made;
			batch.push_back ( mission );
			if ( !consignments.insert ( mission->completionB ).second ) ++twice;
			FreightRecord *record = Freight::Find ( mission->completionB );
			std::string field = mission->completionC;
			field = field.substr ( 0, field.find ( ';' ) );
			if ( !record || Freight::Departed ( mission->completionB ) || !*mission->completionD ||
				 !record->getFieldValue ( field.c_str () ) || strcmp ( record->getFieldValue ( field.c_str () ), mission->completionD ) == 0 ) ++impossible;
			sum += mission->payment;
		}

		for ( size_t i = 0; i < batch.size (); ++i ) {
			Jobs::Accepted ( batch [i] );
			Date date;
			date.SetDate ( &(game->GetWorld ()->date) );
			int hours = 0;
			while ( hours < 1000 && date.Before ( batch [i]->GetDueDate () ) ) { date.AdvanceHour ( 1 ); ++hours; }
			soonest = std::min ( soonest, hours );
			latest = std::max ( latest, hours );
			if ( *batch [i]->completionE ) ++offers;
			TakeFromList ( batch [i] );
			batch [i]->Deleteme ( true );
		}

	}

	printf ( "Driver: check shipping %d, impossible %d, twice %d, hours %d to %d, average %d, offers %d\n",
			 made, impossible, twice, soonest, latest, (int) ( sum / made ), offers );

}

static void Ship ( char const *what )
{

	static char const *const KNOWN = "FC-000007";
	static int before = 0;

	int const kind = strcmp ( what, "redirect" ) == 0 ? 0 : strcmp ( what, "papers" ) == 0 ? 1 : 2;
	bool const box = strcmp ( what, "box" ) == 0 || strcmp ( what, "early" ) == 0;

	if ( strcmp ( what, "many" ) == 0 ) ManyShippings ();

	else if ( strcmp ( what, "redirect" ) == 0 || strcmp ( what, "papers" ) == 0 || strcmp ( what, "hold" ) == 0 || box ||
			  strcmp ( what, "offered" ) == 0 ) {

		FreightRecord *old = Freight::Find ( KNOWN );
		if ( old ) old->setName ( "FC-1" );

		Jobs::Force ( kind, box );
		Mission *mission = NULL;
		for ( int i = 0; i < 500; ++i ) {

			mission = Jobs::Shipping ( WorldGenerator::GetRandomCompany (), MINDIFFICULTY_MISSION_SHIPPING );
			if ( !mission ) continue;
			if ( strcmp ( what, "offered" ) == 0 ) break;

			TakeFromList ( mission );
			if ( strcmp ( what, "early" ) == 0 ) mission->paymentmethod = MISSIONPAYMENT_HALFATSTART;
			Me ()->GiveMission ( mission );
			if ( strcmp ( what, "box" ) != 0 || *mission->completionE ) break;
			Me ()->RemoveMission ( Me ()->missions.size () - 1 );		// No hardware for this price
			mission = NULL;

		}
		Jobs::Force ( -1, -1 );
		if ( !mission ) { printf ( "Driver: check no job\n" ); return; }

		// Names that the steps of the test can type

		Freight::Find ( mission->completionB )->setName ( KNOWN );
		UplinkStrncpy ( mission->completionB, KNOWN, sizeof ( mission->completionB ) );
		before = Me ()->GetBalance ();

		if ( strcmp ( what, "offered" ) == 0 ) {
			Date tomorrow;
			tomorrow.SetDate ( &(game->GetWorld ()->date) );
			tomorrow.AdvanceDay ( 1 );
			Freight::Find ( KNOWN )->setDeparture ( &tomorrow );
		}

		if ( strcmp ( what, "early" ) == 0 )
			printf ( "Driver: check early %s, departure is %s\n", *mission->completionE ? "a box" : "no box",
					 mission->GetDueDate ()->Equal ( Freight::Find ( KNOWN )->getDeparture () ) ? "the due date" : "another date" );
		else if ( strcmp ( what, "offered" ) != 0 )
			printf ( "Driver: check agreed %d\n", mission->payment );

		if ( strcmp ( what, "box" ) == 0 ) {
			LList <Sale *> &sales = Uplink ()->hw_sales;
			for ( size_t i = 0; i < sales.size (); ++i )
				if ( strcmp ( sales.get (i)->title, strchr ( mission->completionE, ';' ) + 1 ) == 0 )
					printf ( "Driver: check offer %d, worth %d\n", mission->payment, sales.get (i)->GetVersion ( 1 )->cost );
		}

	}
	else if ( strcmp ( what, "route" ) == 0 ) Route ( IP_FREIGHTDATABASE, 16 );
	else if ( strcmp ( what, "known" ) == 0 )
		((LogInRecord *) game->GetWorld ()->GetComputer ( COMPUTERNAME_FREIGHTDATABASE )->recordbank.GetRecordFromName ( RECORDBANK_ADMIN ))->setPassword ( "rosebud" );
	else if ( strcmp ( what, "half" ) == 0 ) Freight::Change ( KNOWN, "Receiver", Job ()->completionD );
	else if ( strcmp ( what, "change" ) == 0 ) {
		std::string const field = Job ()->completionC;
		size_t const city = field.find ( ';' );
		Freight::Change ( KNOWN, field.substr ( 0, city ).c_str (), Job ()->completionD );
		if ( city != std::string::npos ) Freight::Change ( KNOWN, "Destination", field.substr ( city + 1 ).c_str () );
	}
	else if ( strcmp ( what, "take" ) == 0 ) Freight::Change ( KNOWN, "Units", std::string ( Job ()->completionE ).substr ( 0, strchr ( Job ()->completionE, ';' ) - Job ()->completionE ).c_str () );
	else if ( strcmp ( what, "full" ) == 0 ) {

		// Since the job was accepted the gateway has got the best of everything

		Gateway *gateway = Me ()->GetGateway ( GATEWAYSTATUS_PURCHASES );
		for ( size_t i = 0; i < gateway->hardware.size (); ++i ) gateway->hardware.get (i)->value = 100000;
		gateway->memorysize = gateway->curgatewaydef->maxmemory * 8;
		gateway->modemspeed = 1000;

	}
	else if ( strcmp ( what, "report" ) == 0 ) {
		bool const done = Report ( Job (), NULL );
		printf ( "Driver: check report %s, paid %d, boxes %d\n", done ? "yes" : "no", Me ()->GetBalance () - before, Mails ( "A box is missing" ) );
	}
	else if ( strcmp ( what, "late" ) == 0 )
		printf ( "Driver: check late missions %d, mails %d, change %s\n", (int) Me ()->missions.size (), Mails ( "Mission FAILED" ),
				 Freight::Change ( KNOWN, "Contents", "Nothing" ) ? "possible" : "refused" );
	else if ( strcmp ( what, "mails" ) == 0 )
		printf ( "Driver: check mails upgrade complete %d\n", Mails ( "Gateway upgrade complete" ) );
	else if ( strcmp ( what, "news" ) == 0 ) {

		for ( int i = 0; i < 90; ++i ) {
			Mission *mission = NULL;
			while ( !mission ) mission = Jobs::Shipping ( WorldGenerator::GetRandomCompany (), MINDIFFICULTY_MISSION_SHIPPING );
			TakeFromList ( mission );
			Me ()->GiveMission ( mission );
			std::string const field = mission->completionC;
			size_t const city = field.find ( ';' );
			Freight::Change ( mission->completionB, field.substr ( 0, city ).c_str (), mission->completionD );
			if ( city != std::string::npos ) Freight::Change ( mission->completionB, "Destination", field.substr ( city + 1 ).c_str () );
			std::string const number = mission->completionB;
			Report ( mission, NULL );
			game->GetWorld ()->GetComputer ( COMPUTERNAME_FREIGHTDATABASE )->recordbank.RemoveRecord ( number.c_str () );
			Freight::Update ();
		}
		printf ( "Driver: check stories %d of 90\n", (int) game->GetWorld ()->plotgenerator.jobs.stories.size () );

	}
	else if ( strcmp ( what, "printed" ) == 0 ) {

		int printed = 0;
		LList <News *> &news = Uplink ()->news;
		for ( size_t i = 0; i < news.size (); ++i ) {
			char const *headline = news.get (i)->headline;
			if ( strstr ( headline, "Customs hold goods of" ) || strstr ( headline, "Lost consignment of" ) || strstr ( headline, "Boxes full of surprises" ) )
				printed += strlen ( news.get (i)->GetDetails () ) > 80;
		}
		printf ( "Driver: check printed %d, waiting %d\n", printed, (int) game->GetWorld ()->plotgenerator.jobs.stories.size () );

	}
	else if ( strcmp ( what, "tiers" ) == 0 ) {

		for ( int tier = 3; tier <= 5; tier += 2 ) {
			int made = 0;
			int const found = Share ( tier, MISSION_SHIPPING, made );
			printf ( "Driver: check tier %d, %d of %d\n", tier, found, made );
		}

	}
	else if ( strcmp ( what, "waits" ) == 0 )
		printf ( "Driver: check waits %s, %s, %s\n", Jobs::IsOffered ( MISSION_SHIPPING, KNOWN ) ? "offered" : "taken", Freight::Find ( KNOWN ) ? "there" : "gone", Freight::Departed ( KNOWN ) ? "departed" : "not departed" );
	else printf ( "Driver: check new ship %s is unknown\n", what );

}


// ============================================================================
// Sniffers


static Sniffers *Posts ()
{

	return &game->GetWorld ()->plotgenerator.sniffers;

}

static std::vector <Computer *> Sniffable ( int kind, int smallest, int largest )
{

	std::vector <Computer *> found;
	DArray <VLocation *> *places = game->GetWorld ()->locations.ConvertToDArray ();
	for ( size_t i = 0; i < places->size (); ++i ) {
		Computer *comp = places->valid (i) ? places->get (i)->GetComputer () : NULL;
		if ( !comp || comp->TYPE != kind || !Sniffers::Detector ( comp ) || PlotGenerator::IsPlotCompany ( comp->companyname ) ) continue;
		int const size = game->GetWorld ()->GetCompany ( comp->companyname )->size;
		if ( size >= smallest && size <= largest ) found.push_back ( comp );
	}
	delete places;
	return found;

}

static Computer *OfLevel ( int level )
{

	std::vector <Computer *> found = level == 1 ? Sniffable ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, 1, 59 ) :
									 level == 2 ? Sniffable ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, 60, 1000 ) :
									 Sniffable ( COMPUTER_TYPE_CENTRALMAINFRAME, 1, 1000 );
	UplinkAssert ( !found.empty () );
	return found [0];

}

// As if so many days had passed

static void Pass ( int days )
{

	for ( size_t i = 0; i < Posts ()->posts.size (); ++i ) {
		Date &next = Posts ()->posts [i].nextday;
		next.SetDate ( &(game->GetWorld ()->date) );
		next.AdvanceDay ( 1 - days );
		next.AdvanceMinute ( -1 );
	}
	Posts ()->Update ();

}

static int Suspicious ( Computer *comp )
{

	int found = 0;
	for ( size_t i = 0; i < comp->logbank.logs.size (); ++i ) {
		AccessLog *log = comp->logbank.logs.valid (i) ? comp->logbank.logs.get (i) : NULL;
		found += log && log->data1 && strstr ( log->data1, "promiscuous" ) && log->SUSPICIOUS != LOG_NOTSUSPICIOUS;
	}
	return found;

}

static void Sniff ( char const *step )
{

	static Computer *place = NULL;
	Sniffers *posts = Posts ();
	std::string login;

	// The log of an installation needs a connection

	bool const quiet = !Me ()->IsConnected () && strcmp ( step, "state" ) != 0 && strcmp ( step, "loaded" ) != 0;
	if ( quiet ) Go ( IP_INTERNIC );

	if ( strcmp ( step, "all" ) == 0 ) {

		for ( int level = 1; level <= 3; ++level ) {
			Computer *comp = OfLevel ( level );
			for ( int version = 1; version <= 3; ++version ) {
				int early = 0, sum = 0;
				for ( int run = 0; run < 2000; ++run ) {
					posts->posts.clear ();
					posts->Install ( comp, -1, (float) version );
					int days = 0;
					while ( posts->Count () ) { Pass ( 1 ); ++days; }
					early += days <= 4;
					sum += days;
					if ( run % 50 == 0 ) comp->logbank.empty ();
				}
				comp->logbank.empty ();
				printf ( "Driver: check sniffer %d version %d runs 2000 early %.1f middle %.2f\n", level, version, early / 20.0, sum / 2000.0 );
			}
		}

	}
	else if ( strcmp ( step, "levels" ) == 0 ) {
		std::vector <Computer *> found [6];
		found [0] = Sniffable ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, 1, 59 );
		found [1] = Sniffable ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, 60, 1000 );
		found [2] = Sniffable ( COMPUTER_TYPE_LAN, 1, 64 );
		found [3] = Sniffable ( COMPUTER_TYPE_LAN, 65, 1000 );
		found [4] = Sniffable ( COMPUTER_TYPE_CENTRALMAINFRAME, 1, 1000 );
		found [5].push_back ( game->GetWorld ()->GetVLocation ( IP_INTERNIC )->GetComputer () );
		printf ( "Driver: check levels" );
		for ( int i = 0; i < 6; ++i ) printf ( " %d", found [i].empty () ? -1 : Sniffers::Detector ( found [i] [0] ) );
		printf ( "\n" );
	}
	else if ( strncmp ( step, "place", 5 ) == 0 || strcmp ( step, "back" ) == 0 ) {
		if ( strcmp ( step, "back" ) != 0 ) place = OfLevel ( 1 );
		Go ( place->ip );
		SecuritySystem *monitor = place->security.GetSystemType ( SECURITY_TYPE_MONITOR );
		if ( monitor ) monitor->Bypass ();
		game->GetInterface ()->GetRemoteInterface ()->SetSecurity ( "admin", 1 );
	}
	else if ( strcmp ( step, "install" ) == 0 ) posts->Install ( place, -1, 1.0f );
	else if ( strcmp ( step, "leave" ) == 0 ) {
		Leave ();											// And nobody has seen anything
		place->logbank.empty ();
		game->GetWorld ()->GetVLocation ( IP_INTERNIC )->GetComputer ()->logbank.empty ();
	}
	else if ( strcmp ( step, "loaded" ) == 0 ) place = game->GetWorld ()->GetVLocation ( posts->posts [0].ip.c_str () )->GetComputer ();
	else if ( strcmp ( step, "state" ) == 0 ) {
		int files = 0, size = 0;
		DataBank &bank = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;
		for ( size_t i = 0; i < bank.GetDataSize (); ++i )
			if ( bank.GetDataFile (i) && strncmp ( bank.GetDataFile (i)->title, "capture_", 8 ) == 0 ) { ++files; size += (int) bank.GetDataFile (i)->size; }
		Sniffers::Post const *post = posts->Get ( 0 );
		printf ( "Driver: check sniff posts %d, days %d, suspicion %d, files %d of %d, suspicious %d\n", (int) posts->Count (), post ? post->days : 0,
				 post ? (int) ( post->suspicion * 10 + 0.5f ) : 0, files, size, Suspicious ( place ) );
	}
	else if ( strcmp ( step, "shown" ) == 0 ) {
		Message *last = Me ()->messages.get ( Me ()->messages.size () - 1 );
		EclButton *title = EclGetButton ( "analyser_remotehost_title" );
		printf ( "Driver: check shown probe %s, analyser %s\n", strstr ( last->GetBody (), "Intrusion Detector level 1.0" ) ? "yes" : "no",
				 title && strstr ( title->caption, "Intrusion Detector" ) ? "yes" : "no" );
	}
	else if ( strcmp ( step, "six" ) == 0 ) {
		std::vector <Computer *> found = Sniffable ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, 1, 1000 );
		char const *answer = NULL;
		for ( int i = 0; i < 6; ++i ) answer = posts->Install ( found [i], -1, 1.0f );
		printf ( "Driver: check six %s, posts %d\n", answer ? answer : "worked", (int) posts->Count () );
	}
	else if ( strcmp ( step, "gone" ) == 0 ) {
		posts->posts [0].ip = "250.1.2.3";
		posts->Update ();
		printf ( "Driver: check gone posts %d\n", (int) posts->Count () );
	}
	else if ( strcmp ( step, "full" ) == 0 ) {
		posts->posts.resize ( 1 );
		posts->posts [0].days = 3;
		DataBank &bank = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;
		std::vector <Data *> fill;
		for ( bool fits = true; fits; ) {
			Data *data = new Data ();
			data->SetTitle ( "fill" );
			data->SetDetails ( DATATYPE_DATA, 1 );
			fits = bank.insert ( data );
			if ( !fits ) data->Deleteme ( true );
		}
		char const *answer = posts->Collect ( posts->posts [0].ip.c_str (), -1, login );
		printf ( "Driver: check full %s, days %d\n", answer ? answer : "worked", posts->posts [0].days );
		for ( int i = (int) bank.GetDataSize () - 1; i >= 0; --i )
			if ( bank.GetDataFile (i) && strcmp ( bank.GetDataFile (i)->title, "fill" ) == 0 ) bank.RemoveDataFile ( i );
	}
	else if ( strcmp ( step, "merged" ) == 0 ) {							// In parts, with a new sniffer each time
		DataBank &bank = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;
		Computer *comp = OfLevel ( 1 );
		for ( int round = 0; round < 4; ++round ) {							// Alone, a job from before, a job from between, no room for one file
			for ( int i = (int) bank.GetDataSize () - 1; i >= 0; --i )
				if ( bank.GetDataFile (i) && strncmp ( bank.GetDataFile (i)->title, "capture_", 8 ) == 0 ) bank.RemoveDataFile ( i );
			Mission *mission = NULL;
			char place [64];
			for ( int part = 0; part < 3; ++part ) {
				if ( round == 1 + part && round < 3 ) {
					mission = new Mission ();
					mission->SetTYPE ( MISSION_HARVEST );
					mission->SetCompletion ( comp->ip, "4", "-1", NULL, NULL );
					mission->SetCreateDate ( &(game->GetWorld ()->date) );
					Me ()->GiveMission ( mission );
				}
				if ( round == 3 && part == 1 ) {							// Two blocks are left, at the end
					for ( bool fits = true; fits; ) {
						Data *data = new Data ();
						data->SetTitle ( "fill" );
						data->SetDetails ( DATATYPE_DATA, 1 );
						fits = bank.insert ( data );
						if ( !fits ) data->Deleteme ( true );
					}
					bank.remove ( bank.GetSize () - 1 );
					bank.remove ( bank.GetSize () - 2 );
				}
				posts->posts.clear ();
				posts->Install ( comp, -1, 1.0f );
				posts->posts [0].days = part + 1;
				posts->Collect ( comp->ip, -1, login );
				game->GetWorld ()->date.AdvanceDay ( 1 );
			}
			std::string sizes;
			for ( size_t i = 0; i < bank.GetDataSize (); ++i ) {
				Data const *file = bank.GetDataFile (i);
				if ( !file || strncmp ( file->title, "capture_", 8 ) != 0 ) continue;
				UplinkSnprintf ( place, sizeof ( place ), "%s%d GB%s", sizes.empty () ? "" : " and ", (int) file->size, mission && Jobs::Fits ( mission, file ) ? " for the job" : "" );
				sizes += place;
			}
			printf ( "Driver: check merged %d: %s\n", round, sizes.c_str () );
			for ( int i = (int) bank.GetDataSize () - 1; i >= 0; --i )
				if ( bank.GetDataFile (i) && strcmp ( bank.GetDataFile (i)->title, "fill" ) == 0 ) bank.RemoveDataFile ( i );
			if ( mission ) Me ()->RemoveMission ( (int) Me ()->missions.size () - 1 );
		}
		posts->posts.clear ();
	}
	else if ( strcmp ( step, "sentry" ) == 0 ) {
		posts->posts.clear ();
		Computer *comp = OfLevel ( 1 );
		if ( !comp->security.IsInstalled ( SECURITY_TYPE_SENTRY ) ) comp->security.AddSystem ( SECURITY_TYPE_SENTRY, 5 );
		int const before = comp->databank.NumDataFiles ();
		Go ( comp->ip );
		posts->Install ( comp, -1, 1.0f );
		Leave ();
		Go ( comp->ip );
		posts->Remove ( comp->ip, -1 );
		Leave ();
		printf ( "Driver: check sentry posts %d, new files %d\n", (int) posts->Count (), comp->databank.NumDataFiles () - before );
	}
	else if ( strcmp ( step, "found" ) == 0 ) {
		for ( int clean = 0; clean < 2; ++clean ) {
			posts->posts.clear ();
			Computer *comp = OfLevel ( 1 );
			comp->logbank.empty ();
			posts->Install ( comp, -1, 1.0f );
			if ( clean ) comp->logbank.empty ();
			Pass ( 60 );
			printf ( "Driver: check found posts %d, suspicious %d\n", (int) posts->Count (), Suspicious ( comp ) );
		}
	}
	else if ( strcmp ( step, "noticed" ) == 0 ) {
		posts->posts.clear ();
		Computer *comp = OfLevel ( 1 );
		posts->Install ( comp, -1, 1.0f );
		int const before = (int) posts->posts [0].suspicion;
		AccessLog *log = new AccessLog ();
		log->SetProperties ( &(game->GetWorld ()->date), "1.2.3.4", "PLAYER", LOG_SUSPICIOUS );
		comp->logbank.empty ();
		comp->logbank.AddLog ( log );
		comp->SetTraceAction ( COMPUTER_TRACEACTION_WARNINGMAIL );
		comp->CheckForSecurityBreaches ();
		printf ( "Driver: check noticed before %d, after %d\n", before, (int) posts->posts [0].suspicion );
		comp->logbank.empty ();
	}
	else if ( strcmp ( step, "warned" ) == 0 ) {
		posts->posts.clear ();
		Computer *comp = OfLevel ( 1 );
		posts->Install ( comp, -1, 1.0f );
		Go ( comp->ip );
		int watched [2] = { 0, 0 };
		for ( int warn = 0; warn < 2; ++warn ) {
			posts->posts [0].suspicion = warn ? 85.0f : 75.0f;
			for ( int i = 0; i < 200; ++i ) {
				game->GetWorld ()->plotgenerator.surprises.PlayerConnects ();
				watched [warn] += game->GetWorld ()->plotgenerator.surprises.watching;
			}
		}
		game->GetWorld ()->plotgenerator.surprises.watching = false;
		Leave ();
		printf ( "Driver: check warned %d, %d\n", watched [0], watched [1] );
	}
	else if ( strcmp ( step, "logins" ) == 0 ) {
		posts->posts.clear ();
		std::vector <Computer *> found = Sniffable ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, 1, 59 );
		DataBank &bank = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;
		int captures = 0, logins = 0, usable = 0, early = 0;

		// A company where somebody else than an administrator has a login

		size_t company = 0;
		std::string login;
		while ( company < found.size () && ( login = posts->GiveLogin ( found [company] ) ).empty () ) ++company;
		if ( company == found.size () ) { printf ( "Driver: check logins of 0 captures 0, usable 0, short 0\n" ); return; }
		Me ()->GiveOrRemoveCode ( login.substr ( 0, login.find ( ' ' ) ).c_str (),
								  login.substr ( login.find ( "  " ) + 2, login.find ( " / " ) - login.find ( "  " ) - 2 ).c_str (), NULL );
		posts->Install ( found [company], -1, 1.0f );
		std::string const ip = found [company]->ip;
		for ( int i = 0; i < 400; ++i ) {
			bool const tooshort = i >= 300;
			posts->posts [0].days = tooshort ? 1 : 3;
			posts->Collect ( ip.c_str (), -1, login );
			for ( int j = (int) bank.GetDataSize () - 1; j >= 0; --j )
				if ( bank.GetDataFile (j) && strncmp ( bank.GetDataFile (j)->title, "capture_", 8 ) == 0 ) bank.RemoveDataFile ( j );
			if ( tooshort ) { early += !login.empty (); continue; }
			++captures;
			if ( login.empty () ) continue;
			++logins;
			std::string const other = login.substr ( 0, login.find ( ' ' ) );
			usable += Me ()->HasAccount ( other.c_str () ) != -1;
			std::string const name = login.substr ( login.find ( "  " ) + 2, login.find ( " / " ) - login.find ( "  " ) - 2 );
			Me ()->GiveOrRemoveCode ( other.c_str (), name.c_str (), NULL );
		}
		posts->posts.clear ();
		printf ( "Driver: check logins of %d captures %d, usable %d, short %d\n", captures, logins, usable, early );
	}
	else if ( strcmp ( step, "others" ) == 0 ) {

		// No account of a bank's customer, and never the administrator

		std::vector <Computer *> found = Sniffable ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, 1, 1000 );
		int banks = 0, admins = 0, given = 0;
		DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
		for ( size_t i = 0; i < all->size (); ++i ) {
			Computer *comp = all->valid (i) && all->get (i)->TYPE == COMPANYTYPE_FINANCIAL ?
							 game->GetWorld ()->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( all->get (i)->name ) ) : NULL;
			if ( comp ) found.push_back ( comp );
		}
		delete all;
		for ( size_t i = 0; i < found.size (); ++i )
			for ( int j = 0; j < 5; ++j ) {
				std::string const gift = posts->GiveLogin ( found [i] );
				if ( gift.empty () ) continue;
				++given;
				std::string const ip = gift.substr ( 0, gift.find ( ' ' ) );
				std::string const user = gift.substr ( gift.find ( "  " ) + 2, gift.find ( " / " ) - gift.find ( "  " ) - 2 );
				banks += game->GetWorld ()->GetVLocation ( ip.c_str () )->GetComputer ()->TYPE == COMPUTER_TYPE_PUBLICBANKSERVER;
				admins += user == RECORDBANK_ADMIN;
				Me ()->GiveOrRemoveCode ( ip.c_str (), user.c_str (), NULL );
			}
		printf ( "Driver: check others of %d logins %d of banks, %d of administrators\n", given, banks, admins );

	}
	else printf ( "Driver: check new sniff %s is unknown\n", step );

	if ( quiet && strcmp ( Me ()->GetConnection ()->GetTarget (), IP_INTERNIC ) == 0 ) Leave ();

}


// ============================================================================
// Harvest


static Data *Capture ( char const *ip, int size, Date const *date )
{

	Data *file = new Data ();
	file->SetTitle ( "capture_000001" );
	file->SetDetails ( DATATYPE_DATA, size, 0, 0, 0, 1.0f, SOFTWARETYPE_NONE, ( std::string ( ip ) + ";-1;" + Sniffers::Stamp ( date ) ).c_str () );
	return file;

}

static Mission *NewHarvest ()
{

	Mission *mission = NULL;
	while ( !mission || strcmp ( mission->completionB, "4" ) != 0 ) {
		Company *employer = WorldGenerator::GetRandomCompany ();
		Computer *target = Jobs::HarvestTarget ( employer );
		mission = target ? Jobs::Harvest ( employer, target, -1, MINDIFFICULTY_MISSION_HARVEST ) : NULL;
	}
	return mission;

}

static Mission *AcceptHarvest ()
{

	while ( Me ()->missions.size () ) Me ()->RemoveMission ( 0 );
	Mission *mission = NewHarvest ();
	TakeFromList ( mission );
	Me ()->GiveMission ( mission );
	return mission;

}

// The page where the client is asked about a job

static void Talk ( Mission *mission )
{

	Computer *comp = game->GetWorld ()->GetComputer ( "Uplink Internal Services System" );
	Go ( comp->ip );
	for ( size_t i = 0; i < comp->screens.size (); ++i )
		if ( comp->screens.valid (i) && comp->screens.get (i)->GetOBJECTID () == OID_BBSSCREEN )
			game->GetInterface ()->GetRemoteInterface ()->RunScreen ( ( (BBSScreen *) comp->screens.get (i) )->contactpage, comp );
	ContactScreenInterface *contact = (ContactScreenInterface *) game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
	contact->SetTYPE ( CONTACT_TYPE_MISSION );
	contact->SetMission ( mission );

}

static void Harvest ( char const *step )
{

	static int before = 0;
	Date const *now = &(game->GetWorld ()->date);
	Date old;
	old.SetDate ( now );
	old.AdvanceDay ( -1 );

	if ( strcmp ( step, "many" ) == 0 ) {

		int made = 0, impossible = 0, twice = 0, smallest = 1000, largest = 0, three = 0;
		for ( int tries = 0; made < 1000 && tries < 5000; ) {
			std::vector <Mission *> batch;
			std::set <std::string> targets;
			while ( batch.size () < 5 && made < 1000 && tries < 5000 ) {
				++tries;
				Company *employer = WorldGenerator::GetRandomCompany ();
				Computer *target = Jobs::HarvestTarget ( employer );
				Mission *mission = target ? Jobs::Harvest ( employer, target, -1, MINDIFFICULTY_MISSION_HARVEST ) : NULL;
				if ( !mission ) continue;
				++made;
				batch.push_back ( mission );
				if ( !targets.insert ( mission->completionA ).second ) ++twice;
				if ( strcmp ( employer->name, target->companyname ) == 0 || !Sniffers::Possible ( target, -1 ) || !Backdoors::Possible ( target ) ) ++impossible;
				int const size = game->GetWorld ()->GetCompany ( target->companyname )->size;
				smallest = std::min ( smallest, size );
				largest = std::max ( largest, size );
				three += strcmp ( mission->completionB, "3" ) == 0;
			}
			for ( size_t i = 0; i < batch.size (); ++i ) {
				TakeFromList ( batch [i] );
				batch [i]->Deleteme ( true );
			}
		}
		printf ( "Driver: check harvests %d, impossible %d, twice %d, size %d to %d, three %d\n", made, impossible, twice, smallest, largest, three );

	}
	else if ( strcmp ( step, "tiers" ) == 0 ) {
		int made = 0;
		int const found = Share ( 4, MISSION_HARVEST, made );
		printf ( "Driver: check share %d of %d\n", found, made );
	}
	else if ( strcmp ( step, "accept" ) == 0 ) {
		Mission *mission = AcceptHarvest ();
		int days = 0;
		Date date;
		for ( date.SetDate ( now ); days < 100 && date.Before ( mission->GetDueDate () ); date.AdvanceDay ( 1 ) ) ++days;
		( (LogInRecord *) game->GetWorld ()->GetVLocation ( mission->completionA )->GetComputer ()->recordbank.GetRecordFromName ( RECORDBANK_ADMIN ) )->setPassword ( "rosebud" );
		before = Me ()->GetBalance ();
		printf ( "Driver: check agreed %d, days %d\n", mission->payment, days );
	}
	else if ( strcmp ( step, "route" ) == 0 ) Route ( Job ()->completionA, 16 );
	else if ( strcmp ( step, "leave" ) == 0 ) {
		Leave ();											// The logs would take another visit
		game->GetWorld ()->GetVLocation ( Job ()->completionA )->GetComputer ()->logbank.empty ();
		game->GetWorld ()->GetVLocation ( IP_INTERNIC )->GetComputer ()->logbank.empty ();
	}
	else if ( strcmp ( step, "report" ) == 0 ) {
		DataBank &bank = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;
		Data *file = NULL;
		for ( size_t i = 0; i < bank.GetDataSize (); ++i )
			if ( bank.GetDataFile (i) && strncmp ( bank.GetDataFile (i)->title, "capture_", 8 ) == 0 ) file = new Data ( bank.GetDataFile (i) );
		bool const done = Report ( Job (), file );
		printf ( "Driver: check report %s, paid %d, missions %d\n", done ? "yes" : "no", Me ()->GetBalance () - before, (int) Me ()->missions.size () );
	}
	else if ( strcmp ( step, "extra" ) == 0 ) {
		printf ( "Driver: check extra" );
		int agreed = 0;
		for ( int size = 6; size <= 9; size += 3 ) {
			Mission *mission = AcceptHarvest ();
			mission->SetPayment ( 7500 );
			if ( !agreed ) printf ( " %d", agreed = 7500 );
			int const money = Me ()->GetBalance ();
			Report ( mission, Capture ( mission->completionA, size, now ) );
			printf ( " %d", Me ()->GetBalance () - money );
		}
		printf ( "\n" );
	}
	else if ( strcmp ( step, "little" ) == 0 ) {
		Mission *mission = AcceptHarvest ();
		bool const done = Report ( mission, Capture ( mission->completionA, 3, now ) );
		Message *last = Me ()->messages.get ( Me ()->messages.size () - 1 );
		printf ( "Driver: check little %s, missing 1 %s, missions %d\n", done ? "yes" : "no",
				 strstr ( last->GetBody (), "1 GB is missing" ) ? "yes" : "no", (int) Me ()->missions.size () );
	}
	else if ( strcmp ( step, "old" ) == 0 || strcmp ( step, "foreign" ) == 0 ) {
		Mission *mission = AcceptHarvest ();
		bool const foreign = strcmp ( step, "foreign" ) == 0;
		bool const done = Report ( mission, Capture ( foreign ? "1.2.3.4" : mission->completionA, 5, foreign ? now : &old ) );
		printf ( "Driver: check %s %s, missions %d\n", step, done ? "yes" : "no", (int) Me ()->missions.size () );
	}
	else if ( strcmp ( step, "found" ) == 0 || strcmp ( step, "safe" ) == 0 ) {
		bool const safe = strcmp ( step, "safe" ) == 0;
		Mission *mission = AcceptHarvest ();
		Go ( IP_INTERNIC );
		Posts ()->posts.clear ();
		Posts ()->Install ( game->GetWorld ()->GetVLocation ( mission->completionA )->GetComputer (), -1, 1.0f );
		Leave ();
		if ( safe ) Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank.insert ( Capture ( mission->completionA, 4, now ) );
		int const mails = Mails ( "Mission FAILED" ), score = Me ()->rating.uplinkscore;
		Pass ( 60 );
		if ( safe ) {
			printf ( "Driver: check safe missions %d", (int) Me ()->missions.size () );
			printf ( ", then %s\n", Me ()->missions.size () && Report ( mission, Capture ( mission->completionA, 4, now ) ) ? "yes" : "no" );
		}
		else printf ( "Driver: check found missions %d, mails %d, rating down %s\n", (int) Me ()->missions.size (), Mails ( "Mission FAILED" ) - mails,
					  Me ()->rating.uplinkscore < score ? "yes" : "no" );
	}
	else if ( strcmp ( step, "words" ) == 0 ) {
		std::string text = NewHarvest ()->GetFullDetails ();
		std::replace ( text.begin (), text.end (), '\n', ' ' );
		printf ( "Driver: check text %s\n", text.c_str () );
	}
	else if ( strcmp ( step, "talk" ) == 0 ) Talk ( NewHarvest () );
	else printf ( "Driver: check new harvest %s is unknown\n", step );

}



// ============================================================================
// Local networks


static void Lan ( char const *step )
{

	static LanComputer *lan = NULL;
	static int system = -1, before = 0;
	static bool atserver = false;
	static int version = 0;

	LocalInterface *panel = game->GetInterface ()->GetLocalInterface ();

	if ( strncmp ( step, "accept", 6 ) == 0 ) {

		int const tier = atoi ( step + 6 );
		Mission *mission = NULL;
		for ( int i = 0; !mission; ++i ) {
			Company *employer = WorldGenerator::GetRandomCompany ();
			Computer *target = Jobs::HarvestNetwork ( employer, tier == 6 ? 2 : 3, system );
			if ( !target && i > 20 ) {						// This world has none, so that one gets a better system
				std::vector <Computer *> all = Sniffable ( COMPUTER_TYPE_LAN, tier == 6 ? 1 : 65, tier == 6 ? 64 : 71 );
				LanComputer *comp = (LanComputer *) all [i % all.size ()];
				system = Jobs::HarvestSystem ( comp, tier == 6 ? 1 : 2 );
				if ( system != -1 ) comp->systems.get ( system )->security = tier == 6 ? 2 : 3;
				continue;
			}
			if ( target ) mission = Jobs::Harvest ( employer, target, system, tier == 6 ? 7 : 9 );
		}
		TakeFromList ( mission );
		Me ()->GiveMission ( mission );
		lan = (LanComputer *) game->GetWorld ()->GetVLocation ( mission->completionA )->GetComputer ();
		before = Me ()->GetBalance ();
		atserver = false;
		printf ( "Driver: check agreed %d for %s\n", mission->payment, mission->completionD );

	}
	else if ( strcmp ( step, "open" ) == 0 ) {

		// As if everything was found and opened, and the player went straight to the system

		if ( lan->security.GetSystemType ( SECURITY_TYPE_SESSIONKEY ) ) lan->security.GetSystemType ( SECURITY_TYPE_SESSIONKEY )->Bypass ();
		lan->isexternallyopen = true;
		Go ( lan->ip );
		std::map <int, int> camefrom;
		std::vector <int> open ( 1, LanMonitor::currentSystem );
		camefrom [open [0]] = -1;
		for ( size_t i = 0; i < open.size (); ++i )
			for ( size_t j = 0; j < lan->links.size (); ++j ) {
				if ( !lan->links.valid (j) ) continue;
				LanComputerLink *link = lan->links.get (j);
				link->IncreaseVisibility ( LANLINKVISIBLE_AWARE );
				int const next = link->from == open [i] ? link->to : link->to == open [i] ? link->from : -1;
				if ( next == -1 || camefrom.count ( next ) || lan->systems.get ( next )->TYPE == LANSYSTEM_MAINSERVER ) continue;
				camefrom [next] = open [i];
				open.push_back ( next );
			}
		for ( size_t i = 0; i < lan->systems.size (); ++i )
			if ( lan->systems.valid (i) ) lan->systems.get (i)->IncreaseVisibility ( LANSYSTEMVISIBLE_TYPE );
		std::vector <int> way;
		for ( int i = system; i != LanMonitor::currentSystem; i = camefrom [i] ) way.push_back ( i );
		for ( size_t i = way.size (); i-- > 0; ) LanMonitor::ForceExtendConnection ( way [i] );
		panel->RunScreen ( SCREEN_LAN );

	}
	else if ( strcmp ( step, "aim" ) == 0 ) {
		char name [32];
		UplinkSnprintf ( name, sizeof ( name ), "lansystem %d", system );
		( (LanInterface *) panel->GetInterfaceScreen () )->SelectSystem ( system );
		game->GetInterface ()->GetTaskManager ()->SetProgramTarget ( lan, name, system );
	}
	else if ( strcmp ( step, "password" ) == 0 ) {
		char const *password = ArpPoisoner::Password ( lan, system );
		BTree <char *> *codes = Me ()->codes.find ( lan->ip );
		char *code = codes ? codes->find ( "Unused" ) : NULL;
		printf ( "Driver: check password %s\n", password && code && strcmp ( code, password ) == 0 ? "known" : "missing" );
	}
	else if ( strcmp ( step, "leave" ) == 0 ) {
		if ( LanMonitor::currentSystem != -1 && lan->systems.get ( LanMonitor::currentSystem )->TYPE == LANSYSTEM_MAINSERVER ) atserver = true;
		Leave ();
		lan->logbank.empty ();
		game->GetWorld ()->GetVLocation ( IP_INTERNIC )->GetComputer ()->logbank.empty ();
	}
	else if ( strcmp ( step, "report" ) == 0 ) {
		DataBank &bank = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;
		Data *file = NULL;
		for ( size_t i = 0; i < bank.GetDataSize (); ++i )
			if ( bank.GetDataFile (i) && strncmp ( bank.GetDataFile (i)->title, "capture_", 8 ) == 0 ) file = new Data ( bank.GetDataFile (i) );
		bool const done = Report ( Job (), file );
		printf ( "Driver: check report %s, paid %d, missions %d\n", done ? "yes" : "no", Me ()->GetBalance () - before, (int) Me ()->missions.size () );
		printf ( "Driver: check main server %s\n", atserver ? "visited" : "never" );
	}
	else if ( strcmp ( step, "seconds" ) == 0 ) {
		printf ( "Driver: check seconds" );
		for ( int guard = 0; guard < 2; ++guard )
			for ( int i = 1; i <= 3; ++i ) printf ( " %d", ArpPoisoner::Seconds ( (float) i, guard != 0 ) );
		printf ( "\n" );
	}
	else if ( strcmp ( step, "jobs" ) == 0 ) {

		for ( int tier = 6; tier <= 8; tier += 2 ) {
			int made = 0, impossible = 0, least = 9, greatest = 0, smallest = 1000, largest = 0;
			for ( int tries = 0; made < 200 && tries < 1000; ++tries ) {
				Company *employer = WorldGenerator::GetRandomCompany ();
				int which;
				Computer *target = Jobs::HarvestNetwork ( employer, tier == 6 ? 2 : 3, which );
				if ( !target && tries == 50 ) {				// See above
					Lan ( tier == 6 ? "accept6" : "accept8" );
					Me ()->RemoveMission ( Me ()->missions.size () - 1 );
				}
				Mission *mission = target ? Jobs::Harvest ( employer, target, which, tier == 6 ? 7 : 9 ) : NULL;
				if ( !mission ) continue;
				++made;
				LanComputer *network = (LanComputer *) target;
				int const wanted = atoi ( mission->completionC ), size = game->GetWorld ()->GetCompany ( target->companyname )->size;
				if ( !network->systems.valid ( wanted ) || !strstr ( mission->GetFullDetails (), LanInterface::SystemName ( network, wanted ).c_str () ) ||
					 network->systems.get ( wanted )->TYPE == LANSYSTEM_MAINSERVER ) ++impossible;
				else {
					least = std::min ( least, network->systems.get ( wanted )->security );
					greatest = std::max ( greatest, network->systems.get ( wanted )->security );
				}
				smallest = std::min ( smallest, size );
				largest = std::max ( largest, size );
				TakeFromList ( mission );
				mission->Deleteme ( true );
			}
			printf ( "Driver: check network jobs %d, made %d, impossible %d, level %d to %d, size %d to %d\n", tier, made, impossible, least, greatest, smallest, largest );
		}

	}
	else if ( strcmp ( step, "tiers" ) == 0 ) {
		for ( int tier = 6; tier <= 8; tier += 2 ) {
			int made = 0;
			int const found = Share ( tier, MISSION_HARVEST, made );
			printf ( "Driver: check tier %d, %d of %d\n", tier, found, made );
		}
	}
	else if ( strcmp ( step, "names" ) == 0 ) {
		std::vector <Computer *> all = Sniffable ( COMPUTER_TYPE_LAN, 1, 1000 );
		bool different = true, single = true;
		for ( size_t i = 0; i < all.size (); ++i ) {
			LanComputer *comp = (LanComputer *) all [i];
			if ( comp->generate ) comp->GenerateLan ();
			std::set <std::string> names;
			for ( size_t j = 0; j < comp->systems.size (); ++j ) {
				if ( !comp->systems.valid (j) ) continue;
				std::string const name = LanInterface::SystemName ( comp, (int) j );
				different = names.insert ( name ).second && different;
				if ( comp->systems.get (j)->TYPE == LANSYSTEM_ROUTER ) single = single && name == "Router";
			}
		}
		printf ( "Driver: check names different %s, single without a number %s\n", different ? "yes" : "no", single ? "yes" : "no" );
	}
	else if ( strcmp ( step, "gone" ) == 0 ) {
		while ( Me ()->missions.size () ) Me ()->RemoveMission ( 0 );
		Lan ( "accept6" );
		Go ( IP_INTERNIC );
		Posts ()->Install ( lan, system, 2.0f );
		Leave ();
		int const mails = Mails ( "Mission FAILED" );
		lan->SetIsRunning ( false );
		game->GetWorld ()->plotgenerator.jobs.Update ();
		Posts ()->Update ();
		printf ( "Driver: check gone missions %d, mails %d, sniffers %d\n", (int) Me ()->missions.size (), Mails ( "Mission FAILED" ) - mails, (int) Posts ()->Count () );
	}
	else if ( strcmp ( step, "levels" ) == 0 ) {
		Lan ( "accept8" );
		Lan ( "open" );
	}
	else if ( strncmp ( step, "try", 3 ) == 0 ) {

		// Systems of level 1 to 3, with one version.

		version = atoi ( step + 3 );
		game->GetInterface ()->GetTaskManager ()->RunSoftware ( "ARP_Poisoner", (float) version );
	}
	else if ( strcmp ( step, "tried" ) == 0 ) {
		ArpPoisoner *tool = (ArpPoisoner *) SvbGetTask ( "ARP_Poisoner" );
		std::string text;
		for ( int security = 1; security <= 3; ++security ) {
			LanMonitor::poisoned = -1;
			lan->systems.get ( system )->security = security;
			tool->state = ArpPoisoner::IDLE;
			Lan ( "aimtool" );
			tool->Tick ( TICKSREQUIRED_SPOOFLANSYSTEM );
			text += LanMonitor::poisoned == system ? " yes" : " no";
		}
		LanMonitor::poisoned = -1;
		printf ( "Driver: check tried version %d:%s\n", version, text.c_str () );
		SvbRemoveTask ( SvbLookupPID ( tool ) );
	}
	else if ( strcmp ( step, "aimtool" ) == 0 ) {
		char name [32];
		UplinkSnprintf ( name, sizeof ( name ), "lansystem %d", system );
		( (ArpPoisoner *) SvbGetTask ( "ARP_Poisoner" ) )->SetTarget ( lan, name, system );
	}
	else if ( strcmp ( step, "over" ) == 0 ) {
		Lan ( "accept8" );
		Lan ( "open" );
		LanMonitor::Poison ( system, 1 );
		before = LanMonitor::sysAdminState;
	}
	else if ( strcmp ( step, "admin" ) == 0 )
		printf ( "Driver: check admin before %d, after %d, link %s\n", before, LanMonitor::sysAdminState, LanMonitor::poisoned == -1 ? "closed" : "open" );
	else if ( strcmp ( step, "scan" ) == 0 ) {
		LanMonitor::SysAdminSleep ();
		game->GetInterface ()->GetTaskManager ()->RunSoftware ( "LAN_Scan", 3.0f );
		LanScan *scan = (LanScan *) SvbGetTask ( "LAN_Scan" );
		char name [32];
		UplinkSnprintf ( name, sizeof ( name ), "lanscan_title %d", SvbLookupPID ( scan ) );
		if ( scan && EclGetButton ( name ) )	LanScan::GoClick ( EclGetButton ( name ) );
		else									printf ( "Driver: check no window of the LAN Scan\n" );
	}
	else printf ( "Driver: check new lan %s is unknown\n", step );

}


// ============================================================================
// Retina Scanner and Printer

static bool Replaced ( Retina &retina, std::string const &gone )
{

	Person *next = retina.OnDuty ();
	return next && gone != next->name && std::find ( retina.editors.begin (), retina.editors.end (), gone ) == retina.editors.end ();

}

static void RouteCheck ( char const *step );

static void RetinaCheck ( char const *step )
{

	static std::string shown;							// Whose record is open
	static size_t files = 0;

	World *world = game->GetWorld ();
	Retina &retina = world->plotgenerator.retina;
	RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();
	DataBank &memory = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;

	if ( strcmp ( step, "duty" ) == 0 ) {

		Date before;
		before.SetDate ( &(world->date) );
		std::string last = retina.OnDuty ()->name;
		world->date.AdvanceMinute ( 1 );
		int run = 0, runs = 0, least = 99, most = 0;
		for ( int day = 0; day < 140; ++day ) {
			world->date.AdvanceDay ( 1 );
			++run;
			if ( last == retina.OnDuty ()->name ) continue;
			last = retina.editor;
			least = std::min ( least, run );
			most = std::max ( most, run );
			run = 0;
			++runs;
		}
		world->date.SetDate ( &before );
		retina.nextduty.SetDate ( &before );
		retina.nextduty.AdvanceDay ( DAYS_EDITORDUTY );

		int noticed = 0, known = 0;
		for ( int i = 0; i < 50; ++i ) {
			last = retina.OnDuty ()->name;
			retina.Noticed ();
			noticed += last != retina.OnDuty ()->name;
		}
		for ( size_t i = 0; i < retina.editors.size (); ++i ) {
			Person *person = world->GetPerson ( retina.editors [i].c_str () );
			known += person->GetOBJECTID () != OID_PERSON || !person->istargetable;
		}
		printf ( "Driver: check duty editors %d, days %d to %d, noticed %d, known %d\n", (int) retina.editors.size (), least, most, noticed / 50, known );

	}
	else if ( strcmp ( step, "gone" ) == 0 ) {

		std::string name = retina.OnDuty ()->name;
		world->GetPerson ( name.c_str () )->SetStatus ( PERSON_STATUS_INJAIL );
		bool const jail = Replaced ( retina, name );
		name = retina.editor;
		world->GetPerson ( name.c_str () )->SetStatus ( PERSON_STATUS_DEAD );
		bool const dead = Replaced ( retina, name );
		name = retina.editor;
		Retina::Archive ()->recordbank.RemoveRecord ( name.c_str () );
		bool const record = Replaced ( retina, name );
		name = retina.editor = "Nobody Atall";
		retina.editors [0] = name;
		bool const person = Replaced ( retina, name );
		printf ( "Driver: check gone jail %s, dead %s, no record %s, no person %s, editors %d\n", jail ? "yes" : "no", dead ? "yes" : "no",
				 record ? "yes" : "no", person ? "yes" : "no", (int) retina.editors.size () );

	}
	else if ( strcmp ( step, "moved" ) == 0 ) {								// Somebody comes into a database and goes again while a record is on the screen

		static char const *const DATABASES [] = { COMPUTERNAME_MEDICALDATABASE, "International Social Security Database", "Global Criminal Database", "International Academic Database" };
		static int const SCREENS [] = { SCREEN_MEDICALSCREEN, SCREEN_SOCSECSCREEN, SCREEN_CRIMINALSCREEN, SCREEN_ACADEMICSCREEN, SCREEN_RECORDSCREEN };
		for ( int i = 0; i < 5; ++i ) {
			Computer *comp = i < 4 ? world->GetComputer ( DATABASES [i] ) : NULL;
			DArray <Computer *> *all = world->computers.ConvertToDArray ();
			for ( size_t j = 0; j < all->size () && !comp; ++j ) {			// One with a list of records
				Computer *server = all->valid (j) ? all->get (j) : NULL;
				if ( !server || server->recordbank.records.size () < 6 ) continue;
				for ( size_t k = 0; k < server->screens.size (); ++k )
					if ( server->screens.valid (k) && server->screens.get (k)->GetOBJECTID () == OID_GENERICSCREEN &&
						 ((GenericScreen *) server->screens.get (k))->SCREEN_TYPE == SCREEN_RECORDSCREEN ) comp = server;
			}
			delete all;
			if ( !comp ) { printf ( "Driver: check moved %d has no such computer\n", i ); continue; }
			comp->traceaction = 0;
			Go ( comp->ip );
			remote->SetSecurity ( RECORDBANK_ADMIN, 1 );
			bool open = false;
			for ( size_t j = 0; j < comp->screens.size () && !open; ++j ) {
				if ( !comp->screens.valid (j) ) continue;
				ComputerScreen *page = comp->screens.get (j);
				open = page->GetOBJECTID () == OID_GENERICSCREEN && ((GenericScreen *) page)->SCREEN_TYPE == SCREENS [i];
				if ( open ) remote->RunScreen ( (int) j, comp );
			}
			int *index = open ? remote->GetInterfaceScreen ()->ShownRecord () : NULL;
			if ( !index ) { printf ( "Driver: check moved %d has no such page\n", i ); continue; }
			if ( i == 4 ) RecordScreenInterface::CreateRecord ( 3 );
			else *index = 3;
			std::string const name = comp->recordbank.GetRecord ( *index )->getName ();
			MedicalRecord *record = new MedicalRecord ();
			record->setName ( " First" );
			comp->recordbank.AddRecordSorted ( record );
			bool const after = comp->recordbank.GetRecord ( *index ) && name == comp->recordbank.GetRecord ( *index )->getName ();
			comp->recordbank.RemoveRecord ( " First" );
			bool const again = comp->recordbank.GetRecord ( *index ) && name == comp->recordbank.GetRecord ( *index )->getName ();
			comp->recordbank.RemoveRecord ( name.c_str () );
			printf ( "Driver: check moved %d %s, %s, %s\n", i, after ? "same" : "another", again ? "same" : "another", *index == -1 ? "gone" : "another" );
		}

	}
	else if ( strcmp ( step, "medical" ) == 0 || strcmp ( step, "social" ) == 0 ) {

		bool const medical = *step == 'm';
		Computer *comp = world->GetComputer ( medical ? COMPUTERNAME_MEDICALDATABASE : "International Social Security Database" );
		comp->traceaction = 0;
		Go ( comp->ip );
		remote->SetSecurity ( RECORDBANK_ADMIN, 1 );
		shown = retina.OnDuty ()->name;
		int const wanted = medical ? SCREEN_MEDICALSCREEN : SCREEN_SOCSECSCREEN;
		for ( size_t i = 0; i < comp->screens.size (); ++i )
			if ( comp->screens.valid (i) && comp->screens.get (i)->GetOBJECTID () == OID_GENERICSCREEN &&
				 ((GenericScreen *) comp->screens.get (i))->SCREEN_TYPE == wanted ) { remote->RunScreen ( (int) i, comp ); break; }

		// Without all the pages before it

		int record = -1;
		for ( size_t i = 0; i < comp->recordbank.records.size (); ++i )
			if ( comp->recordbank.records.valid (i) && shown == comp->recordbank.GetRecord ( (int) i )->getName () ) record = (int) i;
		if ( medical ) {
			MedicalScreenInterface *screen = (MedicalScreenInterface *) remote->GetInterfaceScreen ();
			screen->SetSearchName ( shown.c_str () );
			screen->recordindex = record;
		}
		else {
			std::vector <char> name ( shown.begin (), shown.end () );
			name.push_back ( 0 );
			SocialSecurityScreenInterface *screen = (SocialSecurityScreenInterface *) remote->GetInterfaceScreen ();
			screen->SetSearchName ( &name [0] );
			screen->recordindex = record;
		}

	}
	else if ( strcmp ( step, "shown" ) == 0 ) {

		bool const medical = remote->GetInterfaceScreen ()->ScreenID () == SCREEN_MEDICALSCREEN;
		EclButton *name = EclGetButton ( medical ? "medical_name" : "ss_name" );
		printf ( "Driver: check record %s, right person %s, sample %s\n", medical ? "medical" : "social", name && shown == name->caption ? "yes" : "no",
				 EclGetButton ( "retina_download" ) ? "yes" : "no" );

	}
	else if ( strcmp ( step, "full" ) == 0 ) {

		for ( bool room = true; room; ) {
			Data *data = new Data ();
			data->SetTitle ( "ballast" );
			data->SetDetails ( DATATYPE_DATA, 1 );
			room = memory.insert ( data );
			if ( !room ) data->Deleteme ( true );
		}
		files = memory.NumDataFiles ();

	}
	else if ( strcmp ( step, "room" ) == 0 ) {

		for ( size_t i = 0; i < memory.GetDataSize (); ++i )
			if ( memory.GetDataFile (i) && strcmp ( memory.GetDataFile (i)->title, "ballast" ) == 0 ) memory.RemoveDataFile (i);
		files = memory.NumDataFiles ();

	}
	else if ( strcmp ( step, "files" ) == 0 ) {

		int samples = 0;
		Data *sample = NULL;
		for ( size_t i = 0; i < memory.GetDataSize (); ++i )
			if ( Retina::IsSample ( memory.GetDataFile (i) ) ) { ++samples; sample = memory.GetDataFile (i); }
		int const lost = (int) files + samples - (int) memory.NumDataFiles ();
		if ( sample && shown != sample->contents )
			printf ( "Driver: check sample is %s with %s, not %s, who is called %s\n", sample->title, sample->contents, shown.c_str (), world->GetPerson ( shown.c_str () ) ? world->GetPerson ( shown.c_str () )->name : "nobody" );
		if ( sample ) printf ( "Driver: check files samples %d, size %d, named %s, lost %d\n", samples, (int) sample->size,
							   shown == sample->contents && Retina::SampleName ( world->GetPerson ( shown.c_str () ) ) == sample->title ? "yes" : "no", lost );
		else printf ( "Driver: check files samples %d, lost %d\n", samples, lost );

	}
	else if ( strcmp ( step, "right" ) == 0 || strcmp ( step, "wrong" ) == 0 ) {

		shown = retina.OnDuty ()->name;
		if ( *step == 'w' )
			for ( size_t i = 0; i < retina.editors.size (); ++i )
				if ( retina.editors [i] != retina.editor ) shown = retina.editors [i];
		memory.insert ( Retina::MakeSample ( world->GetPerson ( shown.c_str () ) ) );

	}
	else if ( strcmp ( step, "lock" ) == 0 ) {

		Computer *comp = world->GetComputer ( COMPUTERNAME_MEDICALDATABASE );
		RetinaScreen *screen = new RetinaScreen ();
		screen->SetMainTitle ( comp->name );
		screen->SetSubTitle ( "Retina scan required" );
		screen->SetNextPage ( MENUPAGE );
		comp->AddComputerScreen ( screen, LOCKPAGE );
		Go ( comp->ip );
		remote->RunScreen ( LOCKPAGE );

	}
	else if ( strcmp ( step, "choose" ) == 0 ) {

		for ( size_t i = 0; i < memory.GetSize (); ++i )
			if ( Retina::IsSample ( memory.get (i) ) ) {
				game->GetInterface ()->GetTaskManager ()->SetProgramTarget ( &memory, "memory_title", (int) i );
				break;
			}

	}
	else if ( strcmp ( step, "again" ) == 0 ) {

		// Passed once, then the player has gone and comes back

		Computer *comp = world->GetComputer ( COMPUTERNAME_NEWSDATABASE );
		HighSecurityScreen *security = (HighSecurityScreen *) comp->GetComputerScreen ( 3 );
		for ( size_t i = 0; i < security->systems.size (); ++i ) security->systems.get (i)->security = 1;
		RouteCheck ( "open" );
		printf ( "Driver: check again password %d, scanner %d\n", security->systems.get (0)->security, security->systems.get (1)->security );
		Leave ();

	}
	else if ( strcmp ( step, "state" ) == 0 )
		printf ( "Driver: check state open %s\n", remote->GetInterfaceScreen ()->ScreenID () != SCREEN_RETINASCREEN ? "yes" : "no" );
	else if ( strcmp ( step, "prints" ) == 0 ) {
		int kept = 0;
		DArray <Person *> *people = world->people.ConvertToDArray ();
		for ( size_t i = 0; i < people->size (); ++i )
			if ( people->valid (i) && retina.HasPrint ( people->get (i) ) ) ++kept;
		delete people;
		printf ( "Driver: check prints %d\n", kept );
	}
	else if ( strcmp ( step, "leave" ) == 0 ) {
		Leave ();
		world->GetComputer ( COMPUTERNAME_MEDICALDATABASE )->logbank.empty ();
		world->GetVLocation ( IP_INTERNIC )->GetComputer ()->logbank.empty ();
	}
	else if ( strcmp ( step, "nomedical" ) == 0 ) world->GetComputer ( COMPUTERNAME_MEDICALDATABASE )->SetIsRunning ( false );
	else if ( strcmp ( step, "time" ) == 0 ) {

		RetinaCheck ( "right" );
		printf ( "Driver: check steps" );
		for ( int i = 1; i <= 3; ++i ) {
			RetinaCheck ( "lock" );
			retina.prints.clear ();
			game->GetInterface ()->GetTaskManager ()->RunSoftware ( "Retina_Printer", (float) i );
			RetinaPrinter *printer = (RetinaPrinter *) SvbGetTask ( "Retina_Printer" );
			printer->LoadSample ( retina.OnDuty () );
			printer->Start ();
			int steps = 0;
			while ( !printer->ip.empty () ) { printer->Tick ( 1 ); ++steps; }
			SvbRemoveTask ( printer );
			printf ( " %d", steps );
		}
		printf ( "\n" );
		Leave ();

	}
	else printf ( "Driver: check new retina %s is unknown\n", step );

}


// ============================================================================
// The news database

static int SharesTogether ()
{

	int sum = 0;
	DArray <Company *> *companies = game->GetWorld ()->companies.ConvertToDArray ();
	for ( size_t i = 0; i < companies->size (); ++i )
		if ( companies->valid (i) ) sum += companies->get (i)->GetSharePrice ();
	delete companies;
	return sum;

}

static void Press ( char const *step )
{

	static int shares = 0;
	static std::string oldname, files;							// In the arrest, and the headline of the other one

	World *world = game->GetWorld ();
	Retina &retina = world->plotgenerator.retina;
	Computer *comp = world->GetComputer ( COMPUTERNAME_NEWSDATABASE );
	LList <News *> &news = Uplink ()->news;

	if ( strcmp ( step, "state" ) == 0 ) {

		int computers = 0;
		DArray <Computer *> *all = world->computers.ConvertToDArray ();
		for ( size_t i = 0; i < all->size (); ++i )
			if ( all->valid (i) && strcmp ( all->get (i)->name, COMPUTERNAME_NEWSDATABASE ) == 0 ) ++computers;
		delete all;
		if ( !comp ) { printf ( "Driver: check database 0 0 0 0 0 0\n" ); return; }
		printf ( "Driver: check database %d, proxy %d, firewall %d, monitor %d, speed %d, listed %d\n", computers,
				 (int) comp->security.GetSystemType ( SECURITY_TYPE_PROXY )->level, (int) comp->security.GetSystemType ( SECURITY_TYPE_FIREWALL )->level,
				 (int) comp->security.GetSystemType ( SECURITY_TYPE_MONITOR )->level, comp->tracespeed, world->GetVLocation ( comp->ip )->listed );

	}
	else if ( strcmp ( step, "stories" ) == 0 ) {

		while ( news.size () ) Uplink ()->DeleteNews ( 0 );
		shares = SharesTogether ();

		News *plot = new News ();
		plot->SetHeadline ( "The whale is back" );
		plot->SetDetails ( "Nobody knows why." );
		Uplink ()->CreateNews ( plot );

		Person *arrested = world->GetPerson ( retina.OnDuty ()->name );		// Anybody would do
		oldname = arrested->name;
		NewsGenerator::Arrested ( arrested, NULL, "hacking" );

		std::vector <Computer *> mainframes = Sniffable ( COMPUTER_TYPE_CENTRALMAINFRAME, 0, 1000 );
		size_t robbed = 0;
		while ( !mainframes [robbed]->istargetable ) ++robbed;				// Not one of a plot
		NewsGenerator::AllFilesStolen ( mainframes [robbed], "0", 40 );
		files = news.get (0)->headline;

		((LogInRecord *) comp->recordbank.GetRecordFromName ( RECORDBANK_ADMIN ))->setPassword ( "rosebud" );
		Me ()->GiveOrRemoveCode ( comp->ip, RECORDBANK_ADMIN, "rosebud" );
		comp->traceaction = 0;

	}
	else if ( strcmp ( step, "open" ) == 0 ) {
		comp->security.GetSystemType ( SECURITY_TYPE_PROXY )->enabled = false;
		comp->security.GetSystemType ( SECURITY_TYPE_FIREWALL )->enabled = false;
	}
	else if ( strcmp ( step, "tell" ) == 0 ) {

		std::string named = "nobody";
		bool old = false, stolen = false, plot = false;
		int planted = 0;
		for ( size_t i = 0; i < news.size (); ++i ) {
			News *story = news.get (i);
			if ( story->NEWSTYPE == NEWS_TYPE_ARREST ) named = NewsDatabase::NameIn ( story );
			old = old || strstr ( story->GetDetails (), oldname.c_str () ) != NULL;
			stolen = stolen || files == story->headline;
			plot = plot || strcmp ( story->headline, "The whale is back" ) == 0;
			planted += story->NEWSTYPE == NEWS_TYPE_PLANTED;
		}
		printf ( "Driver: check stories arrest names %s, old name %s, files story %s, plot story %s, planted %d\n", named.c_str (),
				 old ? "yes" : "no", stolen ? "yes" : "no", plot ? "yes" : "no", planted );

	}
	else if ( strcmp ( step, "file" ) == 0 )
		Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank.insert (
			NewsDatabase::MakeFile ( "story_1234.txt", "The whale has left", "Nobody has seen the whale since." ) );
	else if ( strcmp ( step, "expire" ) == 0 ) {
		for ( size_t i = 0; i < news.size (); ++i )
			if ( news.get (i)->NEWSTYPE == NEWS_TYPE_ARREST ) news.get (i)->date.AdvanceDay ( -40 );
		Uplink ()->ExpireOldStuff ();
	}
	else if ( strcmp ( step, "shares" ) == 0 ) printf ( "Driver: check shares moved %d\n", SharesTogether () - shares );
	else if ( strcmp ( step, "logs" ) == 0 ) {
		int changed = 0, withdrawn = 0, submitted = 0;
		for ( size_t i = 0; i < comp->logbank.logs.size (); ++i ) {
			AccessLog *log = comp->logbank.logs.valid (i) ? comp->logbank.logs.get (i) : NULL;
			if ( !log || !log->data1 ) continue;
			changed += strcmp ( log->data1, "Changed a story" ) == 0;
			withdrawn += strcmp ( log->data1, "Withdrew a story" ) == 0;
			submitted += strcmp ( log->data1, "Submitted a story" ) == 0;
		}
		printf ( "Driver: check logs changed %d, withdrawn %d, submitted %d\n", changed, withdrawn, submitted );
	}
	else if ( strcmp ( step, "leave" ) == 0 ) {
		Leave ();
		comp->logbank.empty ();
		world->GetVLocation ( IP_INTERNIC )->GetComputer ()->logbank.empty ();
	}
	else if ( strcmp ( step, "week" ) == 0 ) {
		std::string const before = retina.OnDuty ()->name;
		comp->traceaction = 0;
		Go ( comp->ip );
		retina.nextduty.SetDate ( &(world->date) );
		retina.nextduty.AdvanceDay ( -1 );
		bool const inside = before == retina.OnDuty ()->name;
		Press ( "leave" );
		printf ( "Driver: check week inside %s, outside %s\n", inside ? "same" : "another", before == retina.OnDuty ()->name ? "same" : "another" );
	}
	else if ( strcmp ( step, "noticed" ) == 0 ) {
		std::string const before = retina.OnDuty ()->name;
		AccessLog *log = new AccessLog ();
		log->SetProperties ( &(world->date), "1.2.3.4", "PLAYER", LOG_SUSPICIOUS );
		comp->logbank.empty ();
		comp->logbank.AddLog ( log );
		comp->SetTraceAction ( COMPUTER_TRACEACTION_WARNINGMAIL );
		comp->CheckForSecurityBreaches ();
		printf ( "Driver: check noticed %s\n", before == retina.OnDuty ()->name ? "same" : "another" );
		comp->logbank.empty ();
	}
	else printf ( "Driver: check new press %s is unknown\n", step );

}


// ============================================================================
// News jobs

static Mission *AcceptNews ( int kind )
{

	Jobs::Force ( kind, -1 );
	Mission *mission = NULL;
	for ( int i = 0; !mission && i < 5000; ++i ) mission = Jobs::News ( WorldGenerator::GetRandomCompany (), MINDIFFICULTY_MISSION_NEWS );
	Jobs::Force ( -1, -1 );
	UplinkAssert ( mission );
	TakeFromList ( mission );
	Me ()->GiveMission ( mission );
	return mission;

}

// Does what the job wants, without the way to it

static void DoNews ( Mission const *mission )
{

	std::string const reference = mission->completionE;
	News *story = NewsDatabase::Find ( mission->completionB, reference.substr ( 0, reference.find ( ';' ) ).c_str () );
	if ( strcmp ( mission->completionC, "withdraw" ) == 0 ) NewsDatabase::Withdraw ( story );
	else if ( strcmp ( mission->completionC, "name" ) == 0 ) NewsDatabase::ChangeName ( story, mission->completionD );
	else
		for ( size_t i = Me ()->messages.size (); i-- > 0; ) {				// An older job may have had a file with the same number
			Data *data = Me ()->messages.get (i)->get ();
			if ( data && strcmp ( data->title, mission->completionD ) == 0 ) { NewsDatabase::Submit ( data ); return; }
		}

}

// A month of news about many people and companies

static void ManyNews ()
{

	while ( Uplink ()->news.size () ) Uplink ()->DeleteNews ( 0 );
	std::vector <Computer *> mainframes = Sniffable ( COMPUTER_TYPE_CENTRALMAINFRAME, 0, 1000 );
	for ( int i = 0; i < 60; ++i ) {
		Computer *comp = mainframes [i % mainframes.size ()];
		char const kind [2] = { (char) ( '0' + i % 4 ), 0 };
		if ( i % 3 == 0 )		NewsGenerator::AllFilesStolen ( comp, kind, 40 );
		else if ( i % 3 == 1 )	NewsGenerator::Arrested ( WorldGenerator::GetRandomPerson (), comp, "hacking" );
		else					NewsGenerator::Released ( WorldGenerator::GetRandomPerson (), comp, "hacking" );
		Uplink ()->news.get (0)->date.AdvanceDay ( -( i % 28 ) );
	}

}

static void NewsCheck ( char const *step )
{

	static int before = 0;
	static std::string about;									// In the second story

	World *world = game->GetWorld ();
	Jobs &jobs = world->plotgenerator.jobs;
	Computer *comp = world->GetComputer ( COMPUTERNAME_NEWSDATABASE );
	int const kind = strcmp ( step, "withdraw" ) == 0 ? 0 : strcmp ( step, "name" ) == 0 ? 1 : strcmp ( step, "plant" ) == 0 ? 2 : -1;

	if ( kind != -1 ) {

		int const action = comp->traceaction;
		Press ( "stories" );
		comp->traceaction = action;
		Uplink ()->news.get (0)->date.AdvanceDay ( -14 );			// Too old for a job, so it is the arrest

		Mission *mission = AcceptNews ( kind );
		std::string const reference = mission->completionE;
		about = reference.substr ( reference.find ( ';' ) + 1 );
		if ( kind == 1 ) {
			about = "Clair Patterson";
			UplinkStrncpy ( mission->completionD, about.c_str (), sizeof ( mission->completionD ) );
		}
		if ( kind == 2 ) {
			Message *mail = Me ()->messages.get ( Me ()->messages.size () - 1 );
			Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank.insert ( new Data ( mail->get () ) );
		}
		before = Me ()->GetBalance ();
		printf ( "Driver: check agreed %d\n", mission->payment );

	}
	else if ( strcmp ( step, "route" ) == 0 ) Route ( comp->ip, 16 );
	else if ( strcmp ( step, "leave" ) == 0 ) Press ( "leave" );
	else if ( strcmp ( step, "report" ) == 0 ) {
		bool const done = Report ( Job (), NULL );
		printf ( "Driver: check report %s, paid %d, missions %d\n", done ? "yes" : "no", Me ()->GetBalance () - before, (int) Me ()->missions.size () );
	}
	else if ( strcmp ( step, "follow" ) == 0 ) {
		int more = 0;
		bool right = false;
		for ( size_t i = 0; i < Uplink ()->news.size (); ++i ) {
			News *story = Uplink ()->news.get (i);
			if ( story->NEWSTYPE != NEWS_TYPE_NONE || strcmp ( story->headline, "The whale is back" ) == 0 ) continue;
			if ( !strstr ( story->headline, about.c_str () ) && !strstr ( story->GetDetails (), about.c_str () ) ) continue;
			++more;
			right = strstr ( story->GetDetails (), "#" ) == NULL;
		}
		printf ( "Driver: check follow %d more, about the right one %s\n", more, right ? "yes" : "no" );
	}
	else if ( strcmp ( step, "late" ) == 0 ) {

		// The mission is gone, and a change afterwards pays nothing

		int const mails = Mails ( "Mission FAILED" );
		int const balance = Me ()->GetBalance ();
		bool changed = false;
		for ( size_t i = 0; i < Uplink ()->news.size () && !changed; ++i ) changed = NewsDatabase::Withdraw ( Uplink ()->news.get (i) );
		printf ( "Driver: check late missions %d, mails %d, change possible %s, paid %d\n", (int) Me ()->missions.size (), mails, changed ? "yes" : "no",
				 Me ()->GetBalance () - balance );

	}
	else if ( strcmp ( step, "many" ) == 0 ) {

		int made = 0, impossible = 0, twice = 0, oldest = 0, kinds [3] = { 0, 0, 0 };
		ManyNews ();
		for ( int tries = 0; made < 1000 && tries < 20000; ) {

			std::vector <Mission *> batch;
			std::set <std::string> stories;
			while ( batch.size () < 8 && made < 1000 && tries < 20000 ) {
				++tries;
				Mission *mission = Jobs::News ( WorldGenerator::GetRandomCompany (), MINDIFFICULTY_MISSION_NEWS );
				if ( !mission ) continue;
				++made;
				batch.push_back ( mission );
				std::string const reference = mission->completionE;
				std::string const time = reference.substr ( 0, reference.find ( ';' ) ), name = reference.substr ( reference.find ( ';' ) + 1 );
				bool const plant = strcmp ( mission->completionC, "plant" ) == 0;
				if ( !stories.insert ( std::string ( mission->completionB ) + ( plant ? "" : time ) ).second ) ++twice;
				if ( plant ) {
					++kinds [2];
					if ( strncmp ( mission->completionD, "story_", 6 ) != 0 || !world->GetCompany ( name.c_str () ) ) ++impossible;
					continue;
				}
				bool const change = strcmp ( mission->completionC, "name" ) == 0;
				++kinds [change ? 1 : 0];
				News *story = NewsDatabase::Find ( mission->completionB, time.c_str () );
				if ( !story || !NewsDatabase::CanBeEdited ( story ) || NewsDatabase::NameIn ( story ) != name ||
					 ( change && !world->GetPerson ( mission->completionD ) && !world->GetCompany ( mission->completionD ) ) ) { ++impossible; continue; }
				int days = 0;
				Date date;
				for ( date.SetDate ( &(story->date) ); date.Before ( &(world->date) ) && days < 99; date.AdvanceDay ( 1 ) ) ++days;
				oldest = std::max ( oldest, days );
			}
			for ( size_t i = 0; i < batch.size (); ++i ) {
				TakeFromList ( batch [i] );
				batch [i]->Deleteme ( true );
			}

		}
		printf ( "Driver: check news %d, impossible %d, twice %d, oldest %d, withdraw %d, name %d, plant %d\n", made, impossible, twice, oldest,
				 kinds [0], kinds [1], kinds [2] );

	}
	else if ( strcmp ( step, "duty" ) == 0 ) {

		ManyNews ();
		Retina &retina = world->plotgenerator.retina;
		std::string const editor = retina.OnDuty ()->name;
		Mission *mission = AcceptNews ( 0 );
		std::string const text = mission->GetFullDetails ();
		retina.Noticed ();
		DoNews ( mission );
		bool const done = Report ( mission, NULL );
		printf ( "Driver: check duty database named %s, editor named %s, done %s\n", text.find ( COMPUTERNAME_NEWSDATABASE ) != std::string::npos ? "yes" : "no",
				 text.find ( editor ) != std::string::npos ? "yes" : "no", done ? "yes" : "no" );

	}
	else if ( strcmp ( step, "days" ) == 0 ) {

		int least = 99, most = 0, big = 0, unfilled = 0;
		for ( int i = 0; i < 90; ++i ) {
			if ( i % 20 == 0 ) ManyNews ();
			Mission *mission = AcceptNews ( i % 3 );
			DoNews ( mission );
			if ( !Report ( mission, NULL ) ) { ++unfilled; continue; }
			Jobs::Story const &story = jobs.stories.back ();
			int days = 0;
			Date date;
			for ( date.SetDate ( &(world->date) ); date.Before ( &(story.date) ) && days < 99; date.AdvanceDay ( 1 ) ) ++days;
			least = std::min ( least, days );
			most = std::max ( most, days );
			big += story.headline.size () >= SIZE_NEWS_HEADLINE;
			unfilled += ( story.headline + story.details ).find_first_of ( "#~|" ) != std::string::npos;
		}
		jobs.stories.clear ();
		printf ( "Driver: check days %d to %d, too long %d, unfilled %d\n", least, most, big, unfilled );

	}
	else if ( strcmp ( step, "lost" ) == 0 ) {

		char const *subject = "The story for the news";
		while ( Mails ( subject ) )
			for ( size_t i = 0; i < Me ()->messages.size (); ++i )
				if ( strstr ( Me ()->messages.get (i)->GetSubject (), subject ) ) { Me ()->RemoveMessage ( (int) i ); break; }

		Mission *mission = AcceptNews ( 2 );
		int const first = Mails ( subject );
		Message *mail = Me ()->messages.get ( Me ()->messages.size () - 1 );
		std::string const story = mail->get ()->contents;
		Report ( mission, NULL );
		int const kept = Mails ( subject );
		mail->AttachData ( NULL );
		Report ( mission, NULL );
		Message *again = NULL;
		for ( size_t i = 0; i < Me ()->messages.size (); ++i )
			if ( strstr ( Me ()->messages.get (i)->GetSubject (), subject ) ) again = Me ()->messages.get (i);
		printf ( "Driver: check lost before %d, kept %d, lost %d, same story %s\n", first, kept, Mails ( subject ),
				 again->get () && story == again->get ()->contents ? "yes" : "no" );

	}
	else if ( strcmp ( step, "tiers" ) == 0 ) {

		for ( int tier = 5; tier <= 7; tier += 2 ) {
			int made = 0;
			int const found = Share ( tier, MISSION_NEWS, made );
			printf ( "Driver: check share %d: %d of %d\n", tier, found, made );
		}

	}
	else printf ( "Driver: check new news %s is unknown\n", step );

}


// ============================================================================
// Route limiters


// A route to the news database that takes so many milliseconds, and is not used yet

static void LayRoute ( int least, int most )
{

	Connection *connection = Me ()->GetConnection ();
	if ( connection->Connected () ) connection->Disconnect ();
	connection->Reset ();

	DArray <VLocation *> *all = game->GetWorld ()->locations.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i ) {
		if ( !all->valid (i) || !all->get (i)->listed ) continue;
		Computer *comp = all->get (i)->GetComputer ();
		if ( !comp || comp->TYPE != COMPUTER_TYPE_PUBLICACCESSSERVER || !comp->isrunning || connection->LocationIncluded ( comp->ip ) ) continue;
		int const whole = Routes::Delay ( connection ) + Routes::LinkDelay ( connection->GetTarget (), comp->ip ) + Routes::LinkDelay ( comp->ip, IP_NEWSDATABASE );
		if ( whole <= most ) connection->AddVLocation ( comp->ip );
		if ( Routes::Delay ( connection ) + Routes::LinkDelay ( connection->GetTarget (), IP_NEWSDATABASE ) > least ) break;
	}
	delete all;
	connection->AddVLocation ( IP_NEWSDATABASE );

}

static void TellLimits ()
{

	int news = 0, banks = 0, own = 0, limited = 0, mainframes = 0, guarded = 0, others = 0;
	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i ) {
		if ( !all->valid (i) ) continue;
		Computer *comp = all->get (i);
		int const limit = Routes::Limit ( comp );
		int const size = game->GetWorld ()->GetCompany ( comp->companyname )->size;
		bool const mainframe = comp->TYPE == COMPUTER_TYPE_CENTRALMAINFRAME && comp->istargetable && !PlotGenerator::IsPlotCompany ( comp->companyname );
		if ( mainframe && ( limit || ( size >= 60 && size <= 71 ) ) ) ++mainframes;		// Some have grown since then
		if ( !limit ) continue;
		if ( strcmp ( comp->ip, IP_NEWSDATABASE ) == 0 )											news = limit;
		else if ( comp->TYPE == COMPUTER_TYPE_PUBLICBANKSERVER && limit == ROUTELIMIT_BANK )		++( strcmp ( comp->companyname, "Uplink" ) == 0 ? own : banks );
		else if ( comp->security.IsRunning_AccessControl () )										++guarded;
		else if ( mainframe && size >= 55 && limit == ROUTELIMIT_MAINFRAME )						++limited;
		else																						++others;
	}
	delete all;
	printf ( "Driver: check where news %d, banks %d, own %d, limited %d of %d, guarded %d, others %d\n", news, banks, own, limited, mainframes, guarded, others );

}

static void RouteCheck ( char const *step )
{

	Connection *connection = Me ()->GetConnection ();

	if ( strcmp ( step, "far" ) == 0 ) {
		LayRoute ( 620, 880 );
		printf ( "Driver: check far %d places, %d ms\n", connection->GetSize (), Routes::Delay ( connection ) );
	}
	else if ( strcmp ( step, "near" ) == 0 ) LayRoute ( 480, 590 );
	else if ( strcmp ( step, "open" ) == 0 ) {
		LayRoute ( 200, 590 );
		Routes::Open ();
	}
	else if ( strcmp ( step, "state" ) == 0 ) {
		LogBank &logs = game->GetWorld ()->GetVLocation ( IP_NEWSDATABASE )->GetComputer ()->logbank;
		int mine = 0;
		for ( size_t i = 0; i < logs.logs.size (); ++i )
			mine += logs.logs.valid (i) && strcmp ( logs.logs.get (i)->fromname, "PLAYER" ) == 0;
		printf ( "Driver: check state connected %s, logs %d, trace %s, route kept %s\n", Me ()->IsConnected () ? "yes" : "no", mine,
				 connection->TraceInProgress () ? "yes" : "no", connection->GetSize () > 3 ? "yes" : "no" );
	}
	else if ( strcmp ( step, "links" ) == 0 )
		printf ( "Driver: check links %d, %d\n", connection->GetSize () - 1, Routes::Delay ( connection ) );

	else if ( strcmp ( step, "formula" ) == 0 ) {
		DArray <VLocation *> *all = game->GetWorld ()->locations.ConvertToDArray ();
		int difference = 0;
		for ( int route = 0; route < 500; ++route ) {
			connection->Reset ();
			int wanted = 0;
			VLocation *last = game->GetWorld ()->GetVLocation ( Me ()->localhost );
			for ( int hop = 0; hop < 1 + route % 20; ) {
				int const index = NumberGenerator::RandomNumber ( (int) all->size () );
				if ( !all->valid ( index ) || connection->LocationIncluded ( all->get ( index )->ip ) ) continue;
				VLocation *next = all->get ( index );
				double const x = next->x - last->x, y = next->y - last->y;
				wanted += (int) floor ( 12 + 0.32 * sqrt ( x * x + y * y ) + 0.5 );
				connection->AddVLocation ( next->ip );
				last = next;
				++hop;
			}
			difference += abs ( wanted - Routes::Delay ( connection ) );
		}
		delete all;
		connection->Reset ();
		printf ( "Driver: check formula %d routes, difference %d\n", 500, difference );
	}
	else if ( strcmp ( step, "told" ) == 0 ) {
		EclButton *message = EclGetButton ( "messagescreen_message" );
		std::string text = message ? message->caption : "";
		for ( size_t i = 0; i < text.size (); ++i ) if ( text [i] == '\r' || text [i] == '\n' ) text [i] = ' ';		// The box breaks the lines
		printf ( "Driver: check told %s\n", text.c_str () );
	}
	else if ( strcmp ( step, "where" ) == 0 ) TellLimits ();
	else if ( strcmp ( step, "place" ) == 0 ) {
		DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();		// Again, some have grown since the first time
		for ( size_t i = 0; i < all->size (); ++i )
			if ( all->valid (i) && strcmp ( all->get (i)->ip, IP_NEWSDATABASE ) != 0 ) all->get (i)->SetRouteLimit ( 0 );
		delete all;
		Routes::PlaceLimits ();
		TellLimits ();
	}

	else if ( strcmp ( step, "text" ) == 0 ) {
		Mission *mission = NULL;
		std::string told [2];
		for ( int kind = 0; kind < 2; ++kind ) {
			do mission = MissionGenerator::GenerateTierMission ( kind ? 3 : 7 );
			while ( !mission || mission->TYPE != ( kind ? MISSION_SHIPPING : MISSION_NEWS ) );
			game->GetInterface ()->GetRemoteInterface ();
			Computer *limited = Routes::Limited ( mission );
			char text [64] = "-";
			if ( limited ) UplinkSnprintf ( text, sizeof ( text ), "%d ms", Routes::Limit ( limited ) );
			told [kind] = text;
		}
		bool probe = false;
		for ( size_t i = 0; i < Me ()->messages.size (); ++i ) if ( strstr ( Me ()->messages.get (i)->GetBody (), "Route Limiter 600 ms" ) ) probe = true;
		printf ( "Driver: check text news %s, shipping %s, probe %s\n", told [0].c_str (), told [1].c_str (),
				 probe ? "yes" : "no" );
	}
	else if ( strcmp ( step, "talk" ) == 0 ) {
		Mission *mission;
		do mission = MissionGenerator::GenerateTierMission ( 7 );
		while ( !mission || mission->TYPE != MISSION_NEWS );
		Talk ( mission );
	}
	else if ( strcmp ( step, "chat" ) == 0 ) {
		for ( int i = 0; ; ++i ) {
			char name [32];
			UplinkSnprintf ( name, sizeof ( name ), "contact_text %d", i );
			EclButton *line = EclGetButton ( name );
			if ( !line ) break;
			std::string text = line->caption;
			if ( GciTextWidth ( line->caption ) > line->width - 10 ) text += "|";		// Goes on in a line that cannot be seen
			printf ( "Driver: check chat %s\n", text.c_str () );
		}
	}
	else if ( strcmp ( step, "contracts" ) == 0 ) {
		int made = 0, limited = 0, stories = 0;
		for ( int rating = 4; made < 300; rating = rating == 15 ? 4 : rating + 1 ) {
			Me ()->rating.SetUplinkRating ( rating );
			Company *employer = WorldGenerator::GetRandomCompany ();
			if ( strcmp ( employer->name, "Uplink" ) == 0 || !ContractGenerator::MakeOffer ( employer ) ) continue;
			++made;
			size_t const last = Me ()->messages.size () - 1;
			std::string const rival = strchr ( Me ()->messages.get ( last )->GetSubject (), ':' ) + 2;
			limited += Routes::Limit ( game->GetWorld ()->GetComputer ( NameGenerator::GenerateCentralMainframeName ( rival.c_str () ) ) ) != 0;
			Me ()->messages.remove ( last );
		}
		for ( int i = 0; i < 300; ++i ) {
			stories += Routes::Limit ( Routes::GetRandomComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE | COMPUTER_TYPE_CENTRALMAINFRAME, NULL, 72 ) ) != 0;
			stories += Routes::Limit ( Routes::GetRandomComputer ( COMPUTER_TYPE_PUBLICBANKSERVER ) ) != 0;
		}
		char const *const plot [] = { "ARC", "Arunmor", "Government" };
		for ( int i = 0; i < 3; ++i ) stories += Routes::Limit ( game->GetWorld ()->GetComputer ( NameGenerator::GenerateCentralMainframeName ( plot [i] ) ) ) != 0;
		printf ( "Driver: check contracts %d, limited %d, stories limited %d\n", made, limited, stories );
	}
	else printf ( "Driver: check new route %s is unknown\n", step );

}


void JobCheck ( char const *what, char const *step )
{

	if ( strcmp ( what, "faces" ) == 0 )			Faces ();
	else if ( strcmp ( what, "token" ) == 0 )		Token ( step );
	else if ( strcmp ( what, "freight" ) == 0 )		FreightCheck ( step );
	else if ( strcmp ( what, "agent" ) == 0 )		Agent ( atoi ( step ) );
	else if ( strcmp ( what, "ship" ) == 0 )		Ship ( step );
	else if ( strcmp ( what, "sniff" ) == 0 )		Sniff ( step );
	else if ( strcmp ( what, "harvest" ) == 0 )		Harvest ( step );
	else if ( strcmp ( what, "lan" ) == 0 )			Lan ( step );
	else if ( strcmp ( what, "retina" ) == 0 )		RetinaCheck ( step );
	else if ( strcmp ( what, "press" ) == 0 )		Press ( step );
	else if ( strcmp ( what, "news" ) == 0 )		NewsCheck ( step );
	else if ( strcmp ( what, "route" ) == 0 )		RouteCheck ( step );
	else											printf ( "Driver: check new %s %s is unknown\n", what, step );

}

#endif
