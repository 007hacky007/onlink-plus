
/*

  Job check

	Plays the new jobs and their tools in a test build, and tells about
	the people in the databases.  Builds for players leave it out

  */

#ifndef MOD_PORT

#include <stdio.h>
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
#include "world/generator/missiongenerator.h"
#include "interface/taskmanager/tokencloner.h"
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
#include "world/computer/computerscreen/tokenscreen.h"
#include "world/computer/recordbank.h"
#include "world/computer/securitysystem.h"
#include "world/generator/freight.h"
#include "world/generator/medical.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/worldgenerator.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/remoteinterfacescreen.h"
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

	if ( strcmp ( what, "state" ) == 0 ) {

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
	if ( career->cpu ) gateway->GiveCPU ( career->cpu == 100 ? "CPU ( 100 Ghz )" : career->cpu == 200 ? "CPU ( Turbo 200 Ghz )" : "CPU ( Nano 400 Ghz )" );
	if ( career->ram ) gateway->GiveRAM ( career->ram == 16 ? "RAM ( 16 Gq )" : career->ram == 32 ? "RAM ( 32 Gq )" : "RAM ( 64 Gq )" );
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

	printf ( "Driver: check agent tier %d, %d GHz, %d Gq memory, %d credits, missing %d\n", tier, (int) gateway->GetCPUSpeed (),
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

	DArray <VLocation *> *all = game->GetWorld ()->locations.ConvertToDArray ();
	for ( size_t i = 0; i < all->size () && connection->GetSize () < hops + 1; ++i ) {
		if ( !all->valid (i) || !all->get (i)->listed || strcmp ( all->get (i)->ip, ip ) == 0 ) continue;
		Computer *comp = all->get (i)->GetComputer ();
		if ( comp && comp->TYPE == COMPUTER_TYPE_PUBLICACCESSSERVER && Me ()->HasAccount ( comp->ip ) == -1 &&
			 !connection->LocationIncluded ( comp->ip ) ) connection->AddVLocation ( comp->ip );
	}
	delete all;

	connection->AddVLocation ( ip );
	connection->Connect ();
	game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();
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
			int found = 0, made = 0;
			std::vector <Mission *> batch;
			for ( int i = 0; i < 400; ++i ) {
				Mission *mission = MissionGenerator::GenerateTierMission ( tier );
				if ( !mission ) continue;
				++made;
				found += mission->TYPE == MISSION_SHIPPING;
				batch.push_back ( mission );
				if ( batch.size () < 40 ) continue;
				for ( size_t j = 0; j < batch.size (); ++j ) {
					MissionGenerator::RemoveFromTierList ( batch [j] );
					TakeFromList ( batch [j] );
					batch [j]->Deleteme ( true );
				}
				batch.clear ();
			}
			printf ( "Driver: check tier %d, %d of %d\n", tier, found, made );
		}

	}
	else if ( strcmp ( what, "waits" ) == 0 )
		printf ( "Driver: check waits %s, %s, %s\n", Jobs::IsOffered ( MISSION_SHIPPING, KNOWN ) ? "offered" : "taken", Freight::Find ( KNOWN ) ? "there" : "gone", Freight::Departed ( KNOWN ) ? "departed" : "not departed" );
	else printf ( "Driver: check new ship %s is unknown\n", what );

}


void JobCheck ( char const *what, char const *step )
{

	if ( strcmp ( what, "faces" ) == 0 )			Faces ();
	else if ( strcmp ( what, "token" ) == 0 )		Token ( step );
	else if ( strcmp ( what, "freight" ) == 0 )		FreightCheck ( step );
	else if ( strcmp ( what, "agent" ) == 0 )		Agent ( atoi ( step ) );
	else if ( strcmp ( what, "ship" ) == 0 )		Ship ( step );
	else											printf ( "Driver: check new %s %s is unknown\n", what, step );

}

#endif
