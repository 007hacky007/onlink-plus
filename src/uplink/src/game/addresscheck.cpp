/*

  Address check

	What a test build tells about the addresses of the player, about files
	that fit their job and about false pages.  Builds for players leave it
	out

  */

#ifndef MOD_PORT

#include <unistd.h>
#include <sstream>

#include <GL/gl.h>

#include "stdafx.h"

#include "eclipse.h"

#define protected public
#include "world/generator/jobs.h"
#include "world/generator/offers.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/affairs.h"
#include "world/generator/breakin.h"
#include "world/generator/framing.h"
#include "world/generator/rival.h"
#include "world/generator/trail.h"
#include "world/generator/orbits.h"
#include "interface/taskmanager/filecatalogue.h"
#include "interface/taskmanager/logdeleter.h"
#include "interface/taskmanager/traceroute.h"
#include "world/scheduler/eventscheduler.h"
#include "interface/localinterface/admin_interface.h"
#undef protected
#include "interface/localinterface/localinterface.h"

#include "game/checktools.h"

#include "game/data/satellitedata.h"
#define protected public
#include "world/generator/satellites.h"
#include "world/generator/satellitejobs.h"
#include "world/generator/traps.h"
#undef protected
#include "world/generator/filetexts.h"
#include "world/generator/newsdatabase.h"
#include "world/generator/pictures.h"
#include "world/generator/satellitetexts.h"
#include "world/computer/computerscreen/messagescreen.h"
#include "world/generator/consequencegenerator.h"
#include "world/scheduler/seizegatewayevent.h"


// Takes it from the list and gives it to the player

static Mission *Take ( Mission *mission )
{

	if ( !mission ) return NULL;
	int const index = Uplink ()->missions.find ( mission );
	if ( index != -1 ) Uplink ()->RemoveMission ( index );
	Me ()->GiveMission ( mission );
	return mission;

}

static std::string Body ( Message *message )
{

	return message && message->GetBody () ? OneLine ( message->GetBody () ) : "";

}

// ============================================================================
// Files that fit their job


// What the player would read: page of the job, its subject, name of the file, text

static void Tell ( char const *kind, Mission const *mission, std::string const &subject, Data const *file, std::string const &mail = "" )
{

	printf ( "Driver: check address file %s~%s~%s~%s~%s~%s~%s\n", kind, mission->description, mission->employer, subject.c_str (), file ? file->title : "no file", mail.c_str (),
			 file ? OneLine ( FileTexts::Read ( file ) ).c_str () : "" );

}

static Data *Copied ( Computer *comp, char const *title )
{

	Data *file = comp->databank.get ( title );
	if ( !file ) return NULL;
	file->SetEncryption ( 0 );
	file->SetCompression ( 0 );
	FileTexts::Mark ( file, comp );
	return file;

}

static void PlantJobs ( int count )											// So many of each story
{

	std::vector <Computer *> const servers = Servers ();
	std::map <std::string, int> made;
	for ( int i = 0; i < 400; ++i ) {
		Computer *target = servers [NumberGenerator::RandomNumber ( (int) servers.size () )];
		Mission *mission = MissionGenerator::Generate_PlantFile ( Companies () [i % 20], target, 4 );
		if ( !mission ) continue;
		Take ( mission );
		if ( made [mission->description]++ < count ) {
			Tell ( "plant", mission, target->companyname, LastMail ()->get (), Body ( LastMail () ) );
		}
		Drop ();
	}

}

static Mission *SatelliteJob ( int kind )
{

	Mission *mission = NULL;
	for ( int i = 0; !mission && i < 50; ++i ) mission = SatelliteJobs::Generate ( Companies () [i % 20], kind );
	return Take ( mission );

}

static void FileSteps ( char const *step )
{

	std::vector <Computer *> const servers = Servers ();
	std::string const what = step;
	Me ()->rating.SetUplinkRating ( 9 );

	if ( what == "plant" ) PlantJobs ( 8 );
	else if ( what == "steal" || what == "destroy" || what == "offer" ) {
		for ( int i = 0; i < 12; ++i ) {
			Company *employer = Companies () [i];
			Computer *target = servers [i + 30];
			if ( strcmp ( employer->name, target->companyname ) == 0 ) continue;
			Mission *mission = Take ( what == "steal" ? MissionGenerator::Generate_StealSingleFile ( employer, target, 4 ) :
									  what == "destroy" ? MissionGenerator::Generate_DestroySingleFile ( employer, target, 4 ) :
									  game->GetWorld ()->plotgenerator.offers.Make ( employer, MISSION_DESTROYFILE ) );
			if ( !mission || !At ( mission->completionA ) ) continue;
			target = At ( mission->completionA );
			if ( strcmp ( mission->completionB, "ALL" ) != 0 ) Tell ( step, mission, target->companyname, Copied ( target, mission->completionB ) );
			Drop ();
		}
	}
	else if ( what == "stealall" || what == "destroyall" ) {
		for ( int i = 0; i < 16; ++i ) {
			Company *employer = Companies () [i];
			Computer *target = servers [i + 60];
			if ( strcmp ( employer->name, target->companyname ) == 0 ) continue;
			Mission *mission = Take ( what == "stealall" ? MissionGenerator::Generate_StealAllFiles ( employer, target, 5 )
														 : MissionGenerator::Generate_DestroyAllFiles ( employer, target, 5 ) );
			if ( !mission || !At ( mission->completionA ) ) continue;
			target = At ( mission->completionA );
			int told = 0;
			for ( size_t j = 0; j < target->databank.GetDataSize () && told < 2; ++j ) {
				Data const *file = target->databank.GetDataFile (j);
				if ( !file || !strstr ( file->title, ".dat" ) ) continue;
				Tell ( step, mission, target->companyname, Copied ( target, std::string ( file->title ).c_str () ) );
				++told;
			}
			Drop ();
		}
	}
	else if ( what == "news" ) {
		for ( int i = 0; i < 60; ++i ) {
			Mission *mission = Take ( Jobs::News ( Companies () [i % 20], 6 ) );
			if ( !mission ) continue;
			if ( strcmp ( mission->description, "Plant a story in the news" ) == 0 ) {
				Jobs::SendStory ( mission );
				Tell ( step, mission, mission->completionB, LastMail ()->get (), Body ( LastMail () ) );
			}
			Drop ();
		}
	}
	else if ( what == "harvest" ) {
		for ( int i = 0; i < 5; ++i ) {
			Data *file = new Data ();
			char contents [96];
			UplinkSnprintf ( contents, sizeof ( contents ), "%s;-1;20200324000000", servers [i]->ip );
			file->SetTitle ( "capture_000001" );
			file->SetDetails ( DATATYPE_DATA, 3, 0, 0, 0, 1.0f, SOFTWARETYPE_NONE, contents );
			Mission *mission = TestMission ( Companies () [0], MISSION_HARVEST );
			Tell ( step, mission, servers [i]->companyname, file );
			mission->Deleteme ( true );
			file->Deleteme ( true );
		}
	}
	else if ( what == "trap" ) {
		Traps &traps = game->GetWorld ()->plotgenerator.traps;
		Mission *mission = Take ( traps.Make ( Companies () [3]->name ) );
		if ( !mission ) { printf ( "Driver: check address no trap\n" ); return; }
		Tell ( step, mission, At ( mission->completionA )->companyname, Copied ( At ( mission->completionA ), mission->completionB ) );
	}
	else if ( what == "satellite" ) {
		for ( int i = 0; i < 30; ++i ) {									// A place at a time, each word of a name
			Mission *mission = SatelliteJob ( i % 2 ? SatelliteJobs::FETCH : SatelliteJobs::FALSIFY );
			if ( !mission ) continue;
			Computer *place = At ( mission->completionA );
			if ( i % 2 ) Tell ( "fetch", mission, place->name, Copied ( place, mission->completionB ) );
			else {
				Tell ( "real", mission, place->name, Copied ( place, mission->completionB ) );
				SatelliteJobs::SendFalseFile ( mission );
				Tell ( "false", mission, place->name, LastMail ()->get (), Body ( LastMail () ) );
			}
			Drop ();
		}
		for ( int kind = 0; kind < 4; ++kind )
			for ( int i = 0; i < 24; ++i ) {
				Data *file = new Data ();
				file->SetTitle ( SatelliteTexts::FileName ( kind ).c_str () );
				file->SetDetails ( DATATYPE_DATA, 2 );
				printf ( "Driver: check address place %d~%s~%s\n", kind, file->title, OneLine ( FileTexts::Read ( file ) ).c_str () );
				file->Deleteme ( true );
			}
		for ( int i = 0; i < 3; ++i ) {
			Mission *mission = SatelliteJob ( SatelliteJobs::LISTEN );
			if ( !mission ) continue;
			Satellites const &satellites = TheSatellites ();
			Data *file = new Data ();
			file->SetTitle ( "recording" );
			file->SetDetails ( DATATYPE_DATA, 2 );
			file->SetContents ( SatelliteTexts::Recording ( satellites.SlotOf ( mission->completionA ) ).c_str () );
			Tell ( "listen", mission, At ( mission->completionA )->name, file );
			file->Deleteme ( true );
			Drop ();
		}
	}
	else printf ( "Driver: check address file %s is unknown\n", step );

}

// ============================================================================
// Loose ends


static std::string Counter ()												// What the page of the button says
{

	LocalInterface *screens = game->GetInterface ()->GetLocalInterface ();
	screens->RunScreen ( SCREEN_ADMIN );
	AdminInterface::CountersClick ( NULL );
	screens->RunScreen ( SCREEN_NONE );
	screens->RunScreen ( SCREEN_ADMIN );
	EclButton *button = EclGetButton ( "admin_counter" );
	return button ? OneLine ( button->caption ) : "no page";

}

static void CatalogueTicks ()												// Two equal files, ten times, and each time other rubbish in the memory
{

	static char const *const BUTTON = "address_check";
	Gateway *gateway = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
	Computer *comp = OpenServer ();
	Empty ( comp );
	for ( int i = 0; i < 2; ++i ) {
		Data *file = new Data ();
		file->SetTitle ( i ? "aa-data-72" : "aa-data-71" );
		file->SetDetails ( DATATYPE_DATA, 2 );
		comp->databank.insert ( file );
	}
	Route ( comp, 3 );
	gateway->databank.setSize ( gateway->databank.GetSize () + 40 );
	gateway->databank.insert ( Program ( "File_Copier", 1 ) );
	gateway->freeram += 20;
	EclRegisterButton ( 10, 10, 10, 10, "", "", BUTTON );
	for ( int i = 0; i < 10; ++i ) {
		DeleteFile ( gateway, "aa-data-71" );
		DeleteFile ( gateway, "aa-data-72" );
		char *rubbish = new char [sizeof ( FileCatalogue )];
		memset ( rubbish, i * 25, sizeof ( FileCatalogue ) );
		delete [] rubbish;
		FileCatalogue *task = new FileCatalogue ();
		SvbRegisterTask ( "File_Catalogue", task );
		task->SetVersion ( 1 );
		task->AddItem ( "aa-data-71" );
		task->AddItem ( "aa-data-72" );
		task->source = &comp->databank;
		task->remote = true;
		task->SetTarget ( &gateway->databank, BUTTON, (int) gateway->databank.FindValidPlacement ( 1 ) );
		int first = 0, second = 0;
		for ( int ticks = 1; ticks < 2000 && !second; ++ticks ) {
			task->Tick ( 1 );
			if ( !first && gateway->databank.ContainsData ( "aa-data-71" ) ) first = ticks;
			if ( gateway->databank.ContainsData ( "aa-data-72" ) ) second = ticks - first;
		}
		printf ( "Driver: check address catalogue %d %d\n", first, second );
		SvbRemoveTask ( task );
	}
	Leave ();
	EclRemoveButton ( BUTTON );

}

static void Statements ()													// Age of the oldest entry in days, of accounts that had none
{

	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	int told = 0;
	for ( size_t i = 0; i < all->size () && told < 12; ++i ) {
		if ( !all->valid (i) || all->get (i)->GetOBJECTID () != OID_BANKCOMPUTER ) continue;
		BankComputer *bank = (BankComputer *) all->get (i);
		for ( int j = 0; j < 8 && told < 12; ++j ) {
			BankAccount *account = bank->GetRandomAccount ();
			if ( !account || !account->log.generate || account->balance < 1000 ) continue;
			account->log.empty ();
			generateRandomBankLogs ( bank, account );
			int oldest = 0, count = 0;
			for ( size_t k = 0; k < account->log.logs.size (); ++k ) {
				if ( !account->log.logs.valid (k) ) continue;
				++count;
				oldest = std::max ( oldest, game->GetWorld ()->date.DaysSince ( account->log.logs.get (k)->date ) );
			}
			printf ( "Driver: check address statement %d entries, %d days\n", count, oldest );
			++told;
		}
	}
	delete all;

}

static void EndSteps ( std::string const &step )
{

	if ( step == "counter" ) {
		Gateway *gateway = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
		printf ( "Driver: check address counter none;%s\n", Counter ().c_str () );
		gateway->databank.setSize ( gateway->databank.GetSize () + 20 );
		gateway->databank.insert ( Program ( "PC_Firewall", 1 ) );
		gateway->databank.insert ( Program ( "PC_TraceBack", 1 ) );
		gateway->databank.insert ( Program ( "PC_Vault", 1 ) );
		gateway->GiveHUDUpgrade ( HUDUPGRADE_PCSECURE );
		gateway->HUDActivate ( HUDUPGRADE_PCSECURE );
		game->GetWorld ()->plotgenerator.breakin.firewall = true;
		game->GetWorld ()->plotgenerator.breakin.traceback = false;
		printf ( "Driver: check address counter some;%s\n", Counter ().c_str () );
		DeleteFile ( gateway, "PC_Vault" );
		game->GetWorld ()->plotgenerator.breakin.traceback = true;
		game->GetWorld ()->plotgenerator.framing.Watch ();
		Data *decoy = NewFile ( Servers () [0] );
		decoy->SetContents ( "DECOY" );
		gateway->databank.insert ( decoy );
		printf ( "Driver: check address counter more;%s\n", Counter ().c_str () );
	}
	else if ( step == "reactor" ) {
		Computer *comp = game->GetWorld ()->GetComputer ( "Source Reactor Public Server" );
		MessageScreen *screen = (MessageScreen *) comp->GetComputerScreen ( 0 );
		printf ( "Driver: check address reactor %s\n", OneLine ( screen->textmessage ).c_str () );
	}
	else if ( step == "catalogue" ) CatalogueTicks ();
	else if ( step == "statement" ) Statements ();
	else if ( step == "released" ) {
		Mission *mission = TestMission ( Companies () [0], MISSION_FREEAGENT );
		mission->SetCompletion ( "Nobody Atall", NULL, NULL, NULL, NULL );
		Message *report = new Message ();
		report->SetFrom ( "PLAYER" );
		report->SetTo ( mission->contact );
		report->SetSubject ( "Test" );
		MissionGenerator::IsMissionComplete_FreeAgent ( mission, Me (), report );
		printf ( "Driver: check address released %s\n", Body ( LastMail () ).c_str () );
	}
	else if ( step == "tip" ) {
		Rival &rival = TheRival ();
		rival.tips = 0;
		Company *company = Companies () [2];
		company->SetOpinion ( -60 );
		game->GetWorld ()->plotgenerator.affairs.phase = Affairs::WARNED;
		game->GetWorld ()->plotgenerator.affairs.by = company->name;
		rival.Tip ();
		printf ( "Driver: check address tip %s;%s\n", company->name, Body ( LastMail () ).c_str () );
	}

}

// ============================================================================
// What traces and logs do.  Written before the player had an address, and it has to say the same afterwards


static void Seed ()															// So that every variance is the same each time
{

	srand ( 11 );

}

static std::vector <Computer *> Places ( int count, Computer const *except )	// Ordinary servers that everybody can follow a log over
{

	std::vector <Computer *> const servers = Servers ();
	std::vector <Computer *> places;
	for ( size_t i = 0; i < servers.size () && (int) places.size () < count; ++i )
		if ( servers [i] != except && servers [i]->TYPE == COMPUTER_TYPE_INTERNALSERVICESMACHINE && strcmp ( servers [i]->companyname, "Government" ) != 0 && servers [i]->gatewayip [0] == 0 &&
			 servers [i]->istargetable && !servers [i]->security.IsRunning_Sentry () ) places.push_back ( servers [i] );
	return places;

}

static void Over ( std::vector <Computer *> const &places, Computer *target )
{

	Connection *connection = Me ()->GetConnection ();
	if ( connection->Connected () ) connection->Disconnect ();
	connection->Reset ();
	for ( size_t i = 0; i < places.size (); ++i ) {
		places [i]->logbank.setGenerate ( false );
		places [i]->logbank.empty ();
		connection->AddVLocation ( places [i]->ip );
	}
	target->logbank.setGenerate ( false );
	target->logbank.empty ();
	At ( Me ()->localhost )->logbank.empty ();
	connection->AddVLocation ( target->ip );
	connection->Connect ();
	game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();

}

static long Seconds ( Date const &date )
{

	return Orbits::Seconds ( &date );

}

static int Seizure ()														// In minutes, -1 = nobody comes
{

	LList <UplinkEvent *> &events = game->GetWorld ()->scheduler.events;
	for ( size_t i = 0; i < events.size (); ++i ) {
		if ( !events.valid (i) || events.get (i)->GetOBJECTID () != OID_SEIZEGATEWAYEVENT ) continue;
		Date const &when = events.get (i)->truedate ? *events.get (i)->truedate : events.get (i)->rundate;
		return (int) ( ( Seconds ( when ) - Seconds ( game->GetWorld ()->date ) + 30 ) / 60 );
	}
	return -1;

}

static void NoPolice ()
{

	LList <UplinkEvent *> &events = game->GetWorld ()->scheduler.events;
	for ( size_t i = events.size (); i-- > 0; ) if ( events.valid (i) && events.get (i)->GetOBJECTID () == OID_SEIZEGATEWAYEVENT ) events.remove (i);
	for ( size_t i = Me ()->missions.size (); i-- > 0; ) if ( Me ()->missions.get (i)->TYPE == MISSION_PAYFINE ) Me ()->RemoveMission ( (int) i );
	Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->proximity = 0;

}

static int Fines ()
{

	int count = 0;
	for ( size_t i = 0; i < Me ()->missions.size (); ++i ) if ( Me ()->missions.get (i)->TYPE == MISSION_PAYFINE ) ++count;
	return count;

}

static int TraceOut ()														// Lets it run to its end.  Seconds
{

	Seed ();
	Me ()->GetConnection ()->BeginTrace ();
	int seconds = 0;
	while ( Me ()->IsConnected () && seconds < 5000 ) {
		game->GetWorld ()->date.AdvanceSecond ( 1 );
		Me ()->Update ();
		++seconds;
	}
	return seconds;

}

static int const ACTIONS [] = { COMPUTER_TRACEACTION_DISCONNECT | COMPUTER_TRACEACTION_FINE, COMPUTER_TRACEACTION_DISCONNECT | COMPUTER_TRACEACTION_LEGAL,
								COMPUTER_TRACEACTION_DISCONNECT | COMPUTER_TRACEACTION_TACTICAL };
static char const *const ACTIONNAMES [] = { "fine", "legal", "tactical" };

static void LiveTraces ()
{

	static int const HOPS [] = { 0, 1, 5, 12 };
	Computer *comp = OpenServer ();
	comp->SetTraceSpeed ( 10 );
	for ( int action = 0; action < 3; ++action )
		for ( int i = 0; i < 4; ++i )
			for ( int account = 0; account < ( HOPS [i] ? 2 : 1 ); ++account ) {
				comp->SetTraceAction ( ACTIONS [action] );
				std::vector <Computer *> const places = Places ( HOPS [i], comp );
				LogInRecord *login = HOPS [i] ? (LogInRecord *) places [0]->recordbank.GetRecordFromName ( RECORDBANK_ADMIN ) : NULL;
				if ( login ) Me ()->GiveOrRemoveCode ( places [0]->ip, RECORDBANK_ADMIN, account ? login->getPassword () : NULL );
				Over ( places, comp );
				int const shown = Me ()->TimeRemaining (), seconds = TraceOut ();
				printf ( "Driver: check address live %s %d hops, %s: shown %d, took %d, %s, %d fines, police in %d\n", ACTIONNAMES [action], HOPS [i], account ? "account" : "no account",
						 shown, seconds, Me ()->IsConnected () ? "connected" : "cut", Fines (), Seizure () );
				if ( login && account ) Me ()->GiveOrRemoveCode ( places [0]->ip, RECORDBANK_ADMIN, NULL );
				NoPolice ();
			}

}

static std::string Found ( Computer *comp, int rating )						// Who is at the end of the logs
{

	LList <Computer *> *traced = comp->logbank.TraceLog ( comp->ip, NULL, rating, NULL, NULL );
	std::string const who = traced->size () == 0 ? "nobody" : traced->size () > 1 ? "several" : strcmp ( traced->get (0)->companyname, "PLAYER" ) == 0 ? "the player" : traced->get (0)->name;
	delete traced;
	return who;

}

static void Suspicious ()													// Leaves in the middle of a trace
{

	Me ()->GetConnection ()->BeginTrace ();
	Leave ();

}

static void PassiveTraces ()
{

	static int const HOPS [] = { 1, 2, 5 }, RATINGS [] = { 5, 8, 10 };
	static char const *const DELETED [] = { "nothing", "target", "first", "middle", "last", "own" };
	Computer *comp = OpenServer ();
	for ( int i = 0; i < 3; ++i )
		for ( int d = 0; d < 6; ++d ) {
			std::string text;
			for ( int r = 0; r < 3; ++r ) {
				std::vector <Computer *> const places = Places ( HOPS [i], comp );
				Over ( places, comp );
				Date const now = game->GetWorld ()->date;
				Suspicious ();
				if ( d == 1 ) CleanLogs ( comp, 4 );
				else if ( d == 5 ) CleanLogs ( At ( Me ()->localhost ), 4 );
				else if ( d ) CleanLogs ( places [d == 2 ? 0 : d == 3 ? HOPS [i] / 2 : HOPS [i] - 1], 4 );
				if ( r == 0 ) text += comp->logbank.LeadsToPlayer ( comp->ip, &now ) ? "looks like the player" : "looks like nobody";
				text += "; " + Found ( comp, RATINGS [r] );
			}
			printf ( "Driver: check address passive %d hops, %s deleted: %s\n", HOPS [i], DELETED [d], text.c_str () );
		}

}

static int Counted ( char const *subject )
{

	int count = 0;
	for ( size_t i = 0; i < Me ()->messages.size (); ++i ) if ( strcmp ( Me ()->messages.get (i)->GetSubject (), subject ) == 0 ) ++count;
	return count;

}

static Gateway *Auxiliary ()												// One that runs the software
{

	if ( Me ()->gateways.size () < 2 ) generateAuxiliaryGateway ( 1, Me () );
	Me ()->ChangeGatewayStatusMask ( GATEWAYSTATUS_SOFTWARE, 1 );
	return Me ()->gateways.get (1);

}

static std::string PoliceCome ()											// Until the time is over, at most two days
{

	int const old = Counted ( "Gateway seizure" ), router = Counted ( "Router seizure" );
	int minutes = 0;
	while ( Seizure () != -1 && minutes < 2880 ) {
		game->GetWorld ()->date.AdvanceMinute ( 1 );
		game->GetWorld ()->scheduler.Update ();
		++minutes;
	}
	bool const over = game->GameSpeed () == GAMESPEED_GAMEOVER;
	game->SetGameSpeed ( GAMESPEED_NORMAL );
	char text [96];
	UplinkSnprintf ( text, sizeof ( text ), "%s after %d minutes, old gateway %d, router %d", over ? "game over" : "goes on", minutes, Counted ( "Gateway seizure" ) - old, Counted ( "Router seizure" ) - router );
	return text;

}

static void Caught ( int action )
{

	Computer *comp = OpenServer ();
	comp->SetTraceAction ( ACTIONS [action] );
	Over ( Places ( 2, comp ), comp );
	TraceOut ();

}

static void Police ()
{

	Gateway *home = Me ()->gateways.get (0);
	char const *const CASES [] = { "nothing", "router", "auxiliary", "self destruct", "auxiliary destroyed", "unpaid fine", "self destruct after unpaid fine" };
	for ( int i = 0; i < 7; ++i ) {
		NoPolice ();
		if ( i == 1 ) home->GiveHardware ( "Wireless Router" );
		if ( i == 2 || i == 4 ) Auxiliary ();
		if ( i >= 5 ) {
			Caught ( 0 );
			for ( size_t j = 0; j < Me ()->missions.size (); ++j ) if ( Me ()->missions.get (j)->TYPE == MISSION_PAYFINE ) ConsequenceGenerator::DidntPayFine ( Me (), Me ()->missions.get (j) );
		}
		else Caught ( i == 0 ? 2 : 1 );
		if ( i == 3 || i == 4 || i == 6 ) Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->Nuke ( false );
		printf ( "Driver: check address police %s: %s\n", CASES [i], PoliceCome ().c_str () );
		home->RemoveHardware ( "Wireless Router" );
		Me ()->ChangeGatewayStatusMask ( GATEWAYSTATUS_SOFTWARE, 0 );
	}

}

static void OldLogAfterNuke ()												// Somebody follows a log from before
{

	Computer *comp = OpenServer ();
	Over ( Places ( 2, comp ), comp );
	Suspicious ();
	Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->Nuke ( false );
	printf ( "Driver: check address nuked, then the log leads to: %s\n", Found ( comp, 10 ).c_str () );

}

static void Blame ()														// Framing, a thief, other agents
{

	PlotGenerator &plot = game->GetWorld ()->plotgenerator;
	Me ()->rating.SetUplinkRating ( 9 );
	std::vector <Company *> const companies = Companies ();
	for ( size_t i = 0; i < 20; ++i ) companies [i]->SetOpinion ( 20 );
	::Agent *agent = WorldGenerator::GetRandomAgent ();
	while ( !At ( agent->localhost ) ) agent = WorldGenerator::GetRandomAgent ();

	plot.framing.Clear ();
	bool const made = plot.framing.MakeLog ( "", agent );
	size_t index = 0;
	AccessLog *log = plot.framing.TheLog ( &index );
	bool const before = plot.framing.Solved ();
	Computer *server = At ( plot.framing.server.c_str () );
	bool const points = log && At ( log->fromip ) == At ( Me ()->localhost );
	server->logbank.RemoveLog ( (int) index );
	printf ( "Driver: check address framing log %s, %s, points at %s, %s, then %s\n", made ? "made" : "not made", log ? "found" : "not found", points ? "the player" : "somebody else",
			 before ? "settled" : "open", plot.framing.Solved () ? "settled" : "open" );
	plot.framing.Clear ();

	bool const entry = plot.framing.MakeEntry ( "", agent );
	bool const open = !plot.framing.Solved ();
	LList <Computer *> *traced = Framing::Database ()->logbank.TraceLog ( Framing::Database ()->ip, NULL, 10, NULL, NULL );
	plot.framing.TakeBack ();
	printf ( "Driver: check address framing entry %s, %s, trail of the other agent %s\n", entry ? "made" : "not made", open ? "open" : "settled",
			 plot.trail.Home () == agent->localhost ? "leads home" : "leads nowhere" );
	delete traced;

	Computer *comp = OpenServer ();
	comp->logbank.setGenerate ( false );
	comp->logbank.empty ();
	agent->Connect ( comp->ip );
	agent->Disconnect ();
	std::string const who = Found ( comp, 10 );
	Computer const *home = At ( agent->localhost );
	printf ( "Driver: check address agent found %s\n", who == home->name ? "at home" : who == "nobody" ? "not" : who.c_str () );

}

static void Finished ( UplinkTask *task )
{

	for ( int i = 0; i < 4000; ++i ) task->Tick ( 1 );
	SvbRemoveTask ( task );

}

static void LogTools ()
{

	Computer *comp = OpenServer ();
	Places ( 1, comp );
	EclRegisterButton ( 10, 10, 10, 10, "", "", "address_check" );
	for ( int version = 1; version <= 4; ++version ) {
		std::vector <Computer *> const places = Places ( 2, comp );
		Over ( places, comp );
		Suspicious ();
		Over ( std::vector <Computer *> (), places [0] );						// Without a hop: its first log is the player's own
		LogBank &bank = places [0]->logbank;
		AccessLog *other = new AccessLog ();
		other->SetProperties ( &(game->GetWorld ()->date), IP_INTERNIC, " ", LOG_NOTSUSPICIOUS, LOG_TYPE_TEXT );
		other->SetData1 ( "Accessed File" );
		bank.AddLog ( other );
		LogDeleter *task = new LogDeleter ();
		SvbRegisterTask ( "Log_Deleter", task );
		task->SetVersion ( (float) version );
		task->SetTarget ( &bank, "address_check", 0 );
		Finished ( task );
		AccessLog const *log = bank.logs.valid ( 0 ) ? bank.logs.get ( 0 ) : NULL;
		printf ( "Driver: check address deleter v%d: %d logs, first %s %s\n", version, (int) bank.logs.used (), !log ? "none" : log->TYPE == LOG_TYPE_DELETED ? "deleted" : "there",
				 !log ? "" : strcmp ( log->fromip, IP_INTERNIC ) == 0 ? "from InterNIC" : At ( log->fromip ) == At ( Me ()->localhost ) ? "from the player" : log->fromip );
		Leave ();
	}
	EclRemoveButton ( "address_check" );

}

static void Consoles ()
{

	Gateway *home = Me ()->gateways.get (0);
	int const before = home->gwid;
	home->logbank.setFormatted ( false );
	home->Nuke ( true );
	int const kept = home->gwid;
	home->logbank.setFormatted ( true );
	home->databank.Format ();
	home->Nuke ( true );
	printf ( "Driver: check address console: with logs %s, without logs %s\n", kept == before ? "the same" : "another", home->gwid == kept ? "the same" : "another" );

}

static void Ways ()
{

	Computer *comp = OpenServer ();
	std::vector <std::string> const way = Traceroute::WayTo ( comp->ip );
	std::vector <Traceroute::Line> const lines = Traceroute::Lines ( comp->ip );
	std::vector <Computer *> const places = Places ( 3, comp );
	Connection *connection = Me ()->GetConnection ();
	connection->Reset ();
	for ( size_t i = 0; i < places.size (); ++i ) connection->AddVLocation ( places [i]->ip );
	connection->AddVLocation ( comp->ip );
	int const expected = Routes::LinkDelay ( Me ()->localhost, places [0]->ip ) + Routes::LinkDelay ( places [0]->ip, places [1]->ip ) + Routes::LinkDelay ( places [1]->ip, places [2]->ip ) +
						 Routes::LinkDelay ( places [2]->ip, comp->ip );
	int const old = comp->routelimit;
	int delay, limit;
	comp->routelimit = expected;
	bool const enough = Routes::Accepts ( connection, delay, limit );
	comp->routelimit = expected - 1;
	bool const less = Routes::Accepts ( connection, delay, limit );
	comp->routelimit = old;
	printf ( "Driver: check address ways: traceroute %d places, %d lines, starts at %s; route of %d, delay %s, limiter %s and %s\n", (int) way.size (), (int) lines.size (),
			 At ( way [0].c_str () ) == At ( Me ()->localhost ) ? "home" : "another place", connection->GetSize (), delay == expected ? "as the sum" : "different",
			 enough ? "accepts" : "refuses", less ? "accepts one less" : "refuses one less" );
	connection->Reset ();

}

static void BeforeSteps ( std::string const &step )
{

	if ( step == "live" )			LiveTraces ();
	else if ( step == "passive" )	PassiveTraces ();
	else if ( step == "police" )	Police ();
	else if ( step == "nuked" )		OldLogAfterNuke ();
	else if ( step == "blame" )		Blame ();
	else if ( step == "tools" )		LogTools ();
	else if ( step == "console" )	Consoles ();
	else if ( step == "ways" )		Ways ();

}

// ============================================================================


void AddressCheck ( char const *what, char const *step )
{

	std::string const name = what;
	if ( name == "file" )			FileSteps ( step );
	else if ( name == "end" )		EndSteps ( step );
	else if ( name == "before" )	BeforeSteps ( step );
	else							printf ( "Driver: check address %s is unknown\n", what );
	fflush ( stdout );

}

#endif
