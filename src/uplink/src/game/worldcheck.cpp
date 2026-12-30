
/*

  World check

	Lets time pass in a test build, and tells what companies, the rival
	agent and the saved game make of it.  Builds for players leave it out

  */

#ifndef MOD_PORT

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <string>
#include <vector>

#include "eclipse.h"
#include "gucci.h"
#include "sgplaylist.h"
#include "vanbakel.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "options/options.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/connection.h"
#include "world/message.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/company/news.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/computer/lancomputer.h"
#include "world/computer/logbank.h"
#include "world/computer/recordbank.h"
#include "world/generator/backdoors.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/newsgenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/retina.h"
#include "world/generator/sniffers.h"
#include "world/generator/worldgenerator.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"

#include "mmgr.h"


static Player *Me ()
{

	return game->GetWorld ()->GetPlayer ();

}

static CompanyUplink *Uplink ()
{

	return (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );

}

static Computer *At ( char const *ip )
{

	VLocation *vl = ip ? game->GetWorld ()->GetVLocation ( ip ) : NULL;
	return vl ? vl->GetComputer () : NULL;

}

// Four times a day the game does what was planned

static void Day ()
{

	for ( int i = 0; i < 4; ++i ) {
		game->GetWorld ()->date.AdvanceHour ( 6 );
		game->GetWorld ()->Update ();
	}

}

// Until everything that has changed is in the file

static void SaveNow ()
{

	for ( int i = 0; i < 600; ++i ) {
		app->sync.forceSync ( app->savegameid );
		usleep ( 20000 );
		if ( app->sync.isReady ( app->savegameid ) ) return;
	}
	printf ( "Driver: check world could not save\n" );

}

// Over so many other computers to this one

static void Route ( Computer *target, int hops )
{

	Connection *connection = Me ()->GetConnection ();
	if ( connection->Connected () ) connection->Disconnect ();
	connection->Reset ();

	std::vector <VLocation *> others;
	DArray <VLocation *> *all = game->GetWorld ()->locations.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i )
		if ( all->valid (i) && all->get (i)->listed && !strchr ( all->get (i)->ip, '-' ) && all->get (i)->GetComputer () &&
			 all->get (i)->GetComputer () != target && !( all->get (i)->GetComputer ()->TYPE & COMPUTER_TYPE_LOCALMACHINE ) ) others.push_back ( all->get (i) );
	delete all;

	for ( int i = 0; i < hops && !others.empty (); ++i ) {
		size_t const next = NumberGenerator::RandomNumber ( (int) others.size () );
		connection->AddVLocation ( others [next]->ip );
		others.erase ( others.begin () + next );
	}

	connection->AddVLocation ( target->ip );
	connection->Connect ();
	game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();

}

static void Leave ()
{

	Me ()->GetConnection ()->Disconnect ();
	game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();

}

// What the Log Deleter of this version leaves of the player's logs

static void CleanLogs ( Computer *comp, int version )
{

	LogBank *bank = &(comp->logbank);
	for ( size_t i = bank->logs.size (); i-- > 0; ) {
		if ( !bank->logs.valid (i) || strcmp ( bank->logs.get (i)->fromname, "PLAYER" ) != 0 ) continue;
		if ( version == 4 ) {
			bank->RemoveLog ( (int) i );
			for ( size_t j = i; j + 1 < bank->logs.size (); ++j ) {
				if ( !bank->logs.valid (j + 1) ) continue;
				bank->AddLog ( bank->logs.get (j + 1), j );
				bank->logs.remove (j + 1);
			}
			bank->logs.setSize ( bank->logs.size () - 1 );
		}
		else {
			AccessLog *log = new AccessLog ();
			char const *from = version == 1 ? "Unknown" : version == 2 ? " " : IP_INTERNIC;
			log->SetProperties ( &(bank->logs.get (i)->date), from, " ", LOG_NOTSUSPICIOUS, version == 3 ? LOG_TYPE_TEXT : LOG_TYPE_DELETED );
			if ( version == 3 ) log->SetData1 ( "Accessed File" );
			bank->AddLog ( log, i );
		}
	}

}

static void DeleteFile ( Computer *comp, char const *title )
{

	for ( size_t i = 0; comp && i < comp->databank.GetDataSize (); ++i ) {
		Data *data = comp->databank.GetDataFile (i);
		if ( data && strcmp ( data->title, title ) == 0 ) comp->databank.RemoveDataFile (i);
	}

}

static bool CanDo ( Mission const *mission )
{

	if ( !At ( mission->completionA ) || !At ( mission->completionA )->isrunning ) return false;
	if ( mission->TYPE == MISSION_REMOVECOMPUTER ) return true;
	if ( mission->TYPE != MISSION_STEALFILE && mission->TYPE != MISSION_DESTROYFILE && mission->TYPE != MISSION_CHANGEDATA ) return false;

	Computer *target = At ( mission->completionA );
	if ( !mission->completionB || strcmp ( mission->completionB, "ALL" ) == 0 ) return false;
	return mission->TYPE == MISSION_CHANGEDATA ? target->recordbank.GetRecordFromName ( mission->completionB ) != NULL
											   : target->databank.get ( mission->completionB ) != NULL;

}

// Does what the job asks for on its computer, and writes to the client

static void Work ( Mission *mission )
{

	Computer *target = At ( mission->completionA );
	Message *report = new Message ();
	report->SetTo ( mission->contact );
	report->SetFrom ( "PLAYER" );
	report->SetSubject ( mission->description );
	report->SetBody ( mission->description );

	if ( mission->TYPE == MISSION_STEALFILE ) {
		Gateway *gateway = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
		Data *copy = new Data ( target->databank.get ( mission->completionB ) );
		copy->SetEncryption ( 0 );
		if ( !gateway->databank.insert ( copy ) ) copy->Deleteme ( true );
		copy = new Data ( target->databank.get ( mission->completionB ) );
		copy->SetEncryption ( 0 );
		report->AttachData ( copy );
	}
	else if ( mission->TYPE == MISSION_DESTROYFILE ) {
		if ( target->gatewayip [0] != 0 ) DeleteFile ( At ( target->gatewayip ), mission->completionB );
		DeleteFile ( target, mission->completionB );
	}
	else if ( mission->TYPE == MISSION_CHANGEDATA )
		target->recordbank.GetRecordFromName ( mission->completionB )->setFieldValue ( mission->completionC, mission->completionD );
	else
		NewsGenerator::ComputerDestroyed ( target, true, true );

	report->Send ();

}

static int jobsdone = 0, networks = 0;

static void DoJobOfTheList ( bool clean )
{

	std::vector <int> open;
	for ( size_t i = 0; i < Uplink ()->missions.size (); ++i )
		if ( CanDo ( Uplink ()->missions.get (i) ) ) open.push_back ( (int) i );
	if ( open.empty () ) return;

	Mission *mission = Uplink ()->RemoveMission ( open [NumberGenerator::RandomNumber ( (int) open.size () )] );
	Me ()->GiveMission ( mission );
	std::string const file = mission->TYPE == MISSION_STEALFILE ? mission->completionB : "";
	std::string const ip = mission->completionA;
	Route ( At ( ip.c_str () ), 10 );
	std::string const first = Me ()->GetConnection ()->GetSize () > 2 ? Me ()->GetConnection ()->vlocations.get ( 1 ) : "";
	Work ( mission );
	if ( At ( ip.c_str () ) && clean ) CleanLogs ( At ( ip.c_str () ), jobsdone / 2 % 4 + 1 );
	Leave ();
	if ( clean && At ( first.c_str () ) ) CleanLogs ( At ( first.c_str () ), jobsdone / 2 % 4 + 1 );
	if ( !file.empty () ) DeleteFile ( Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE ), file.c_str () );
	++jobsdone;

}

static void VisitNetwork ()
{

	std::vector <Computer *> lans;
	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i )
		if ( all->valid (i) && all->get (i)->GetOBJECTID () == OID_LANCOMPUTER && all->get (i)->isrunning ) lans.push_back ( all->get (i) );
	delete all;
	if ( lans.empty () ) return;

	LanComputer *lan = (LanComputer *) lans [NumberGenerator::RandomNumber ( (int) lans.size () )];
	Route ( lan, 10 );
	for ( size_t i = 0; i < lan->systems.size (); ++i )
		if ( lan->systems.valid (i) ) lan->systems.get (i)->IncreaseVisibility ( LANSYSTEMVISIBLE_TYPE );
	for ( size_t i = 0; i < lan->links.size (); ++i )
		if ( lan->links.valid (i) ) lan->links.get (i)->IncreaseVisibility ( LANLINKVISIBLE_AWARE );
	Leave ();
	++networks;

}

static int const SAVEDAYS = 5;								// A save takes a second of real time

// So many days of an agent who works all the time

static void Busy ( int days )
{

	for ( int day = 0; day < days; ++day ) {
		if ( Me ()->GetBalance () < 50000 ) Me ()->ChangeBalance ( 50000, "Savings" );
		if ( day % 2 == 0 ) DoJobOfTheList ( day % 4 == 0 );
		if ( day % 10 == 5 ) VisitNetwork ();
		Day ();
		if ( day % SAVEDAYS == 0 || day == days - 1 ) SaveNow ();
	}
	printf ( "Driver: check busy %d days, %d jobs, %d networks, %d mails\n", days, jobsdone, networks, (int) Me ()->messages.size () );

}

// ============================================================================
// PC Force

static void PcForce ( char const *step )
{

	Gateway *gateway = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );

	if ( strcmp ( step, "connect" ) == 0 || strcmp ( step, "lifter" ) == 0 ) {
		int const TYPE = *step == 'c' ? COMPUTER_TYPE_PERSONALCOMPUTER : COMPUTER_TYPE_LIFTER;
		Computer *comp = NULL;
		DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
		for ( size_t i = 0; i < all->size () && !comp; ++i )
			if ( all->valid (i) && all->get (i)->TYPE == TYPE && all->get (i)->isrunning ) comp = all->get (i);
		delete all;
		if ( !comp ) { printf ( "Driver: check pcforce found no computer\n" ); return; }
		gateway->GiveHUDUpgrade ( HUDUPGRADE_PCFORCE );
		comp->traceaction = 0;
		Route ( comp, 5 );
	}
	else if ( strcmp ( step, "crack" ) == 0 )					// As the four programs do it
		At ( Me ()->remotehost )->SetiTSR ( At ( Me ()->remotehost )->iTSR | 0xF00 );
	else if ( strcmp ( step, "forget" ) == 0 ) {
		DeleteFile ( gateway, "PC_MainMenuInject" );
		DeleteFile ( gateway, "PC_AdminMenuInject" );
		DeleteFile ( gateway, "PC_ConsoleEnable" );
	}
	else if ( strcmp ( step, "state" ) == 0 ) {
		long const open = At ( Me ()->remotehost )->iTSR;
		printf ( "Driver: check pcforce open%s%s%s%s\n", open & 0x10 ? " login" : "", open & 0x20 ? " main" : "",
				 open & 0x40 ? " admin" : "", open & 0x80 ? " console" : "" );
	}
	else printf ( "Driver: check world pcforce %s is unknown\n", step );

}

// ============================================================================
// Music

extern char currentsong [256];
SgPlaylist *SgPlaylist_GetPlaylist ( char const *pname );

static void Music ()
{

	printf ( "Driver: check music %d songs, volume %d, plays %s\n", SgPlaylist_GetPlaylist ( "main" )->NumSongs (),
			 app->GetOptions ()->GetOptionValue ( "sound_volume" ), currentsong );

}

// ============================================================================
// Biometrics and PC Control

static Computer *FirstOf ( int TYPE, Computer const *but = NULL )
{

	Computer *found = NULL;
	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < all->size () && !found; ++i )
		if ( all->valid (i) && all->get (i)->TYPE == TYPE && all->get (i)->isrunning && all->get (i) != but ) found = all->get (i);
	delete all;
	return found;

}

static void Biometrics ( char const *step )
{

	Gateway *gateway = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );

	if ( strcmp ( step, "fill" ) == 0 ) {

		// Two samples, one of them printed, a print without its sample, and a recorded voice

		Retina &retina = game->GetWorld ()->plotgenerator.retina;
		std::vector <Person *> people;
		DArray <Person *> *all = game->GetWorld ()->people.ConvertToDArray ();
		for ( size_t i = 0; i < all->size () && people.size () < 3; ++i )
			if ( all->valid (i) && all->get (i)->GetOBJECTID () == OID_PERSON && all->get (i)->istargetable ) people.push_back ( all->get (i) );
		delete all;
		gateway->databank.insert ( Retina::MakeSample ( people [0] ) );
		gateway->databank.insert ( Retina::MakeSample ( people [1] ) );
		retina.KeepPrint ( people [1] );
		retina.KeepPrint ( people [2] );
		Computer *phone = FirstOf ( COMPUTER_TYPE_VOICEPHONESYSTEM );
		Data *voice = new Data ();
		voice->SetTitle ( ( std::string ( phone->ip ) + " " + phone->companyname ).c_str () );
		voice->SetDetails ( DATATYPE_DATA, 1 );
		gateway->databank.insert ( voice );
		printf ( "Driver: check biometrics %s;%s;%s;%s\n", people [0]->name, people [1]->name, people [2]->name, phone->companyname );

	}
	else if ( strcmp ( step, "tools" ) == 0 ) {
		LList <TaskWrapper *> *tasks = SvbGetTaskList ();
		printf ( "Driver: check biometrics runs" );
		for ( size_t i = 0; i < tasks->size (); ++i ) if ( tasks->valid (i) ) printf ( " %s", tasks->get (i)->name );
		printf ( "\n" );
	}

}

static void PcControl ( char const *step )
{

	Backdoors &backdoors = game->GetWorld ()->plotgenerator.backdoors;
	Sniffers &sniffers = game->GetWorld ()->plotgenerator.sniffers;
	Computer *server = FirstOf ( COMPUTER_TYPE_INTERNALSERVICESMACHINE );
	static std::string const firstip = FirstOf ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, server )->ip;	// It can be gone later
	Computer *first = At ( firstip.c_str () );

	if ( strcmp ( step, "fill" ) == 0 ) {
		Me ()->SaveConnection ();
		Route ( first, 2 );
		backdoors.Install ( first, 3.0f );
		Route ( server, 2 );
		sniffers.Install ( server, -1, 3.0f );
		Leave ();
		printf ( "Driver: check pccontrol %s;%s\n", first->name, server->name );
	}
	else if ( strcmp ( step, "route" ) == 0 ) {					// What the player saves on the map
		Route ( first, 4 );
		Me ()->GetConnection ()->Disconnect ();
		Connection *connection = Me ()->GetConnection ();
		connection->Reset ();
		std::vector <VLocation *> others;
		DArray <VLocation *> *all = game->GetWorld ()->locations.ConvertToDArray ();
		for ( size_t i = 0; i < all->size () && others.size () < 3; ++i )
			if ( all->valid (i) && all->get (i)->listed && !strchr ( all->get (i)->ip, '-' ) && all->get (i)->GetComputer () && all->get (i)->GetComputer ()->isrunning &&
				 all->get (i)->GetComputer () != first && all->get (i)->GetComputer () != server ) others.push_back ( all->get (i) );
		delete all;
		for ( size_t i = 0; i < others.size (); ++i ) connection->AddVLocation ( others [i]->ip );
		Me ()->SaveConnection ();
		connection->Reset ();
	}
	else if ( strcmp ( step, "gone" ) == 0 ) first->SetIsRunning ( false );
	else if ( strcmp ( step, "where" ) == 0 )
		printf ( "Driver: check pccontrol %s, %d computers, %s\n", Me ()->IsConnected () ? "connected" : "not connected",
				 (int) Me ()->GetConnection ()->GetSize (), At ( Me ()->remotehost ) ? At ( Me ()->remotehost )->name : "nobody" );

}

void WorldCheck ( char const *what, char const *step )
{

	if ( strcmp ( what, "busy" ) == 0 )				Busy ( atoi ( step ) );
	else if ( strcmp ( what, "pcforce" ) == 0 )		PcForce ( step );
	else if ( strcmp ( what, "music" ) == 0 )		Music ();
	else if ( strcmp ( what, "biometrics" ) == 0 )	Biometrics ( step );
	else if ( strcmp ( what, "pccontrol" ) == 0 )	PcControl ( step );
	else if ( strcmp ( what, "save" ) == 0 )		for ( int i = 0; i < atoi ( step ); ++i ) { game->GetWorld ()->Dirty (); SaveNow (); }
	else											printf ( "Driver: check world %s %s is unknown\n", what, step );

}

#endif
