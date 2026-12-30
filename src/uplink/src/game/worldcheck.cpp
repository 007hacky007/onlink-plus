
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
#include "world/note.h"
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
#include "world/generator/filetexts.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/newsgenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/retina.h"
#include "world/generator/sniffers.h"
#include "world/generator/worldgenerator.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/taskmanager/filecopier.h"
#include "interface/taskmanager/taskmanager.h"

#include "mmgr.h"


// As if the player ran the viewer and clicked on the file

static void FileViewerOpen ( int index )
{

	TaskManager *tasks = game->GetInterface ()->GetTaskManager ();
	if ( !SvbGetTask ( "File_Viewer" ) ) tasks->RunSoftware ( "File_Viewer", 1.0f );
	tasks->SetTargetProgram ( SvbLookupPID ( SvbGetTask ( "File_Viewer" ) ) );
	tasks->SetProgramTarget ( &(game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank), "hud_memory", index );

}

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

// ============================================================================
// File Viewer

static std::vector <Computer *> Servers ()							// Of ordinary companies, all kinds that keep files
{

	std::vector <Computer *> found;
	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i )
		if ( all->valid (i) && all->get (i)->isrunning && ( all->get (i)->TYPE == COMPUTER_TYPE_INTERNALSERVICESMACHINE || all->get (i)->TYPE == COMPUTER_TYPE_CENTRALMAINFRAME ) &&
			 game->GetWorld ()->GetCompany ( all->get (i)->companyname ) ) found.push_back ( all->get (i) );
	delete all;
	return found;

}

static Data *NewFile ( Computer *comp )
{

	Data *file = new Data ();
	file->SetTitle ( NameGenerator::GenerateDataName ( comp->companyname, DATATYPE_DATA ) );
	file->SetDetails ( DATATYPE_DATA, 1 );
	return file;

}

static std::string OneLine ( std::string text )
{

	for ( size_t i = 0; i < text.size (); ++i ) if ( text [i] == '\n' ) text [i] = '|';
	return text;

}

static void Files ( char const *step )
{

	Gateway *gateway = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
	std::vector <Computer *> const servers = Servers ();
	Company *company = game->GetWorld ()->GetCompany ( servers [0]->companyname );

	if ( strcmp ( step, "texts" ) == 0 ) {						// 48 in a row are all of them
		for ( int i = 0; i < 48; ++i ) {
			company->SetHinted ();
			Data *file = NewFile ( servers [0] );
			FileTexts::Mark ( file, servers [0] );
			printf ( "Driver: check files text %s\n", OneLine ( FileTexts::Read ( file ) ).c_str () );
			file->Deleteme ( true );
		}
		printf ( "Driver: check files names %s;%s;%s\n", company->name, company->boss, company->administrator );
	}
	else if ( strcmp ( step, "job" ) == 0 ) {					// 20 jobs to copy a file
		for ( int i = 0; i < 20; ++i ) {
			Computer *target = servers [i];
			Company *employer = game->GetWorld ()->GetCompany ( servers [i + 20]->companyname );
			Mission *mission = employer == game->GetWorld ()->GetCompany ( target->companyname ) ? NULL : MissionGenerator::Generate_StealSingleFile ( employer, target, 1 );
			if ( !mission ) continue;
			for ( size_t j = 0; j < Uplink ()->missions.size (); ++j )
				if ( Uplink ()->missions.get (j) == mission ) { Uplink ()->RemoveMission ( (int) j ); break; }
			Me ()->GiveMission ( mission );
			Data *file = target->databank.get ( mission->completionB );
			file->SetEncryption ( 0 );
			file->SetCompression ( 0 );
			FileTexts::Mark ( file, target );
			printf ( "Driver: check files job %s;%s;%s\n", employer->name, strstr ( mission->description, "research" ) ? "research" : "data", OneLine ( FileTexts::Read ( file ) ).c_str () );
		}
	}
	else if ( strcmp ( step, "chance" ) == 0 ) {				// Of 800 files, each time as if the last hint was long ago
		int hints = 0, possible = 0;
		for ( int i = 0; i < 800; ++i ) {
			Computer *comp = servers [i % servers.size ()];
			std::string ip, name, code, note;
			if ( Sniffers::FindLogin ( comp, ip, name, code ) ) ++possible;
			game->GetWorld ()->GetCompany ( comp->companyname )->hinted = false;
			Data *file = NewFile ( comp );
			FileTexts::Mark ( file, comp );
			if ( FileTexts::Hint ( file, note ) != FileTexts::NOTHING ) ++hints;
			file->Deleteme ( true );
		}
		printf ( "Driver: check files chance %d of 800, %d possible, %d servers\n", hints, possible, (int) servers.size () );
	}
	else if ( strcmp ( step, "limit" ) == 0 ) {					// 100 files of one company with other computers, now and a month later
		Computer *comp = NULL;
		std::string ip, name, code, note;
		for ( size_t i = 0; i < servers.size () && !comp; ++i ) if ( Sniffers::FindLogin ( servers [i], ip, name, code ) ) comp = servers [i];
		game->GetWorld ()->GetCompany ( comp->companyname )->hinted = false;
		for ( int round = 0; round < 3; ++round ) {
			int hints = 0;
			for ( int i = 0; i < 100; ++i ) {
				Data *file = NewFile ( comp );
				FileTexts::Mark ( file, comp );
				if ( FileTexts::Hint ( file, note ) != FileTexts::NOTHING ) ++hints;
				file->Deleteme ( true );
			}
			printf ( "Driver: check files limit day %d: %d\n", round * 16, hints );
			game->GetWorld ()->date.AdvanceDay ( 16 );
		}
	}
	else if ( strcmp ( step, "logins" ) == 0 ) {				// 50 hints: whose accounts are they?
		int wrong = 0, count = 0;
		for ( size_t i = 0; i < servers.size () && count < 50; ++i ) {
			std::string ip, name, code;
			if ( !Sniffers::FindLogin ( servers [i], ip, name, code ) ) continue;
			++count;
			Computer *other = At ( ip.c_str () );
			LogInRecord *login = (LogInRecord *) other->recordbank.GetRecordFromName ( name.c_str () );
			if ( !login || code != login->getPassword () || login->getSecurity () == 1 || name == RECORDBANK_ADMIN || other == servers [i] ||
				 other->TYPE == COMPUTER_TYPE_PUBLICBANKSERVER || strcmp ( other->companyname, servers [i]->companyname ) != 0 ) ++wrong;
		}
		printf ( "Driver: check files logins %d, %d wrong\n", count, wrong );
	}
	else if ( strcmp ( step, "give" ) == 0 ) {					// A plain file, one with a hint, an encrypted one, one of a sniffer, a sample
		Computer *comp = NULL;
		std::string ip, name, code, note;
		for ( size_t i = 0; i < servers.size () && !comp; ++i ) if ( Sniffers::FindLogin ( servers [i], ip, name, code ) ) comp = servers [i];
		company = game->GetWorld ()->GetCompany ( comp->companyname );
		company->SetHinted ();
		Data *plain = NewFile ( comp );
		plain->SetTitle ( "Plain-data-1" );
		FileTexts::Mark ( plain, comp );
		Data *useful = NULL;
		while ( !useful ) {
			company->hinted = false;
			useful = NewFile ( comp );
			useful->SetTitle ( "Useful-data-1" );
			FileTexts::Mark ( useful, comp );
			if ( FileTexts::Hint ( useful, note ) == FileTexts::NOTHING ) { useful->Deleteme ( true ); useful = NULL; }
		}
		Data *locked = new Data ( useful );
		locked->SetTitle ( "Locked-data-1" );
		locked->SetEncryption ( 1 );
		Data *captured = new Data ();
		captured->SetTitle ( "capture_000001" );
		captured->SetDetails ( DATATYPE_DATA, 1, 0, 0, 0, 1.0f, SOFTWARETYPE_NONE, "1.2.3.4;-1;20260101000000" );
		FileTexts::Mark ( captured, comp );
		Data *all [] = { plain, useful, locked, captured };
		for ( int i = 0; i < 4; ++i ) gateway->databank.insert ( all [i] );
		printf ( "Driver: check files gave %s;%s;%s;%s\n", company->name, company->boss, company->administrator, OneLine ( note ).c_str () );
		printf ( "Driver: check files captured %s\n", captured->contents );
	}
	else if ( strncmp ( step, "at", 2 ) == 0 )					// The block of the memory window that shows this file
		for ( int i = 0; i < gateway->databank.GetSize (); ++i ) {
			Data *data = gateway->databank.get (i);
			if ( data && strncmp ( data->title, step + 3, strlen ( step + 3 ) ) == 0 ) { FileViewerOpen ( i ); break; }
		}
	else if ( strcmp ( step, "decrypt" ) == 0 ) gateway->databank.get ( "Locked-data-1" )->SetEncryption ( 0 );
	else if ( strcmp ( step, "copy" ) == 0 ) {					// By the File Copier's way: the file on the server gets the same text
		size_t place = 0;
		Data *file = NewFile ( servers [0] );
		file->SetTitle ( "Copied-data-1" );
		while ( place < servers.size () && !servers [place]->databank.insert ( file ) ) ++place;	// The first with some room
		UplinkAssert ( place < servers.size () );
		Computer *comp = servers [place];
		Route ( comp, 3 );
		EclRegisterButton ( 10, 10, 10, 10, "", "", "fileserverscreen_check" );
		int const pid = SvbRegisterTask ( "File_Copier", new FileCopier () );
		int index = 0;
		while ( comp->databank.get ( index ) != file ) ++index;
		FileCopier *copier = (FileCopier *) SvbGetTask ( pid );
		copier->SetVersion ( 3.0f );
		copier->SetTarget ( &(comp->databank), "fileserverscreen_check", index );
		for ( int i = 0; i < 40; ++i ) copier->Tick ( 1000 );
		copier->SetTarget ( &(gateway->databank), "hud_memory", -1 );
		Data *copy = gateway->databank.get ( "Copied-data-1" );
		printf ( "Driver: check files copied %s, same %s\n", copy && copy->contents ? "marked" : "empty", copy && copy->contents && file->contents && strcmp ( copy->contents, file->contents ) == 0 ? "yes" : "no" );
		EclRemoveButton ( "fileserverscreen_check" );
		Leave ();
	}
	else if ( strcmp ( step, "shown" ) == 0 ) {					// The lines of the window
		std::string lines;
		int const pid = SvbLookupPID ( SvbGetTask ( "File_Viewer" ) );
		for ( int i = 0; i < FileTexts::LINES; ++i ) {
			char name [64];
			UplinkSnprintf ( name, sizeof ( name ), "fileviewer_line %d %d", pid, i );
			EclButton *line = EclGetButton ( name );
			if ( line && *line->caption ) lines += ( lines.empty () ? "" : "|" ) + std::string ( line->caption );
		}
		printf ( "Driver: check files shown %s\n", lines.c_str () );
	}
	else if ( strcmp ( step, "notes" ) == 0 ) {
		LList <Note *> &notes = Me ()->notes;
		printf ( "Driver: check files notes %d, last %s\n", (int) notes.size (), notes.size () ? OneLine ( notes.get ( notes.size () - 1 )->GetBody () ).c_str () : "none" );
	}

}

void WorldCheck ( char const *what, char const *step )
{

	if ( strcmp ( what, "busy" ) == 0 )				Busy ( atoi ( step ) );
	else if ( strcmp ( what, "pcforce" ) == 0 )		PcForce ( step );
	else if ( strcmp ( what, "music" ) == 0 )		Music ();
	else if ( strcmp ( what, "files" ) == 0 )		Files ( step );
	else if ( strcmp ( what, "biometrics" ) == 0 )	Biometrics ( step );
	else if ( strcmp ( what, "pccontrol" ) == 0 )	PcControl ( step );
	else if ( strcmp ( what, "save" ) == 0 )		for ( int i = 0; i < atoi ( step ); ++i ) { game->GetWorld ()->Dirty (); SaveNow (); }
	else											printf ( "Driver: check world %s %s is unknown\n", what, step );

}

#endif
