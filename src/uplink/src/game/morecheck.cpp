/*

  More check

	Plays the second part of the improved version in a test build: names, spam,
	compilers, the second act of the side story, backdoors and surprises.
	Builds for players leave it out

  */

#ifndef MOD_PORT

#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <algorithm>
#include <map>
#include <set>
#include <sstream>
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
#include "world/computer/databank.h"
#include "world/generator/plotgenerator.h"
#include "world/generator/mailgenerator.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/namegenerator.h"
#include "world/world.h"
#include "interface/taskmanager/compiler.h"
#include "interface/taskmanager/compressor.h"
#include "interface/taskmanager/decompressor.h"
#include "interface/taskmanager/encrypter.h"
#include "interface/taskmanager/filecatalogue.h"
#include "interface/remoteinterface/criminalscreen_interface.h"
#include "mainmenu/audiooptions_interface.h"
#undef protected

#include "world/generator/puzzle.h"
#include "world/message.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/company/news.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/computer/gatewaydef.h"
#include "world/computer/computerhardware.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/computer/logbank.h"
#include "world/computer/recordbank.h"
#include "world/computer/securitysystem.h"
#include "world/generator/worldgenerator.h"
#include "world/generator/medical.h"
#include "world/generator/computergenerator.h"

#include "interface/interface.h"
#include "options/options.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/taskmanager/taskmanager.h"
#include "interface/taskmanager/uplinktask.h"

#include "mmgr.h"


static Player *Me ()
{

	return game->GetWorld ()->GetPlayer ();

}

static DataBank *Memory ()
{

	return &Me ()->GetGateway ( GATEWAYSTATUS_FILES )->databank;

}

static int Mails ( char const *subject )
{

	int found = 0;
	for ( size_t i = 0; i < Me ()->messages.size (); ++i )
		found += strstr ( Me ()->messages.get (i)->GetSubject (), subject ) != NULL;
	return found;

}

static bool News ( char const *headline )
{

	CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	for ( size_t i = 0; i < uplink->news.size (); ++i )
		if ( strcmp ( uplink->news.get (i)->headline, headline ) == 0 ) return true;
	return false;

}

static Computer *At ( char const *ip )
{

	return game->GetWorld ()->GetVLocation ( ip )->GetComputer ();

}

static void Go ( char const *ip, char const *through = IP_INTERNIC )
{

	Connection *connection = Me ()->GetConnection ();
	RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();
	if ( connection->Connected () ) connection->Disconnect ();
	connection->Reset ();
	connection->AddVLocation ( Me ()->localhost );
	connection->AddVLocation ( through );
	connection->AddVLocation ( ip );
	connection->Connect ();
	remote->RunNewLocation ();

}

static void Leave ()
{

	Me ()->GetConnection ()->Disconnect ();
	Me ()->GetConnection ()->Reset ();
	game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();

}


// ============================================================================
// Names


static void Names ()
{

	NameGenerator::LoadNames ( true );
	int const surnames = NameGenerator::surnames.size (), aliases = NameGenerator::agentaliases.size ();
	int const first = NameGenerator::companynamesA.size (), second = NameGenerator::companynamesB.size ();

	size_t longest = 0;
	std::set <std::string> companies, people;
	for ( int i = 0; i < 200; ++i ) {
		std::string const company = NameGenerator::GenerateCompanyName ();
		companies.insert ( company );
		longest = std::max ( longest, company.size () );
	}
	for ( int i = 0; i < surnames; ++i ) people.insert ( NameGenerator::surnames.get (i) );

	printf ( "Driver: check names surnames %d of %d, aliases %d, companies %d and %d, made %d, longest %d\n",
			 (int) people.size (), surnames, aliases, first, second, (int) companies.size (), (int) longest );

}


// ============================================================================
// Spam and viruses


static void Spam ()
{

	size_t const start = Me ()->messages.size ();
	Me ()->rating.uplinkrating = 2;
	for ( int i = 0; i < 1000; ++i ) MailGenerator::SpamForPlayer ();
	int const early = (int) ( Me ()->messages.size () - start );

	Me ()->rating.uplinkrating = 3;
	for ( int i = 0; i < 2700; ++i ) MailGenerator::SpamForPlayer ();

	int files = 0;
	for ( size_t i = start; i < Me ()->messages.size (); ++i ) files += Me ()->messages.get (i)->get () != NULL;
	printf ( "Driver: check spam early %d, mails %d, files %d, first %s, warnings %d\n", early, (int) ( Me ()->messages.size () - start ), files,
			 Me ()->messages.get ( start )->GetSubject (), Mails ( "Files from unknown senders" ) );

}

static void Put ( char const *title, int TYPE, int size = 1, int encrypted = 0, float version = 1.0f )
{

	Data *data = new Data ();
	data->SetTitle ( title );
	data->SetDetails ( TYPE, size, encrypted, 0, 0, version );
	if ( Memory ()->FindValidPlacement ( data ) == (size_t) -1 ) Memory ()->setSize ( Memory ()->GetSize () + 40 );
	Memory ()->insert ( data );

}

static void TellMemory ( char const *what )
{

	std::string text;
	for ( size_t i = 0; i < Memory ()->GetDataSize (); ++i )
		if ( Memory ()->GetDataFile (i) ) text += std::string ( text.empty () ? "" : ", " ) + Memory ()->GetDataFile (i)->title;
	printf ( "Driver: check %s %s\n", what, text.c_str () );

}

static void Catch ()
{

	Memory ()->Format ();
	Put ( "File_Copier", DATATYPE_PROGRAM );
	Put ( "Log_Deleter", DATATYPE_PROGRAM );
	Put ( "Faith", DATATYPE_PROGRAM );
	Put ( "nagicore.cpp", DATATYPE_SOURCE );
	Put ( "musana.log", DATATYPE_DATA );
	Put ( "Notes", DATATYPE_DATA );
	Put ( "File_de1eter", DATATYPE_PROGRAM );
	game->GetInterface ()->GetTaskManager ()->RunSoftware ( "File_Copier", 1.0 );
	game->GetInterface ()->GetTaskManager ()->RunSoftware ( "File_de1eter", 1.0 );

}


// ============================================================================
// Compilers


static Compiler *RunCompiler ( char const *name )
{

	Put ( name, DATATYPE_PROGRAM );
	game->GetInterface ()->GetTaskManager ()->RunSoftware ( name, 1.0 );
	return (Compiler *) SvbGetTask ( name );

}

static std::string Work ( Compiler *compiler, char const *file )
{

	float ticks = 0.0f;
	Data *data = Memory ()->get ( file );
	if ( !data ) return "no file";
	char const *problem = compiler->Prepare ( data, ticks );
	return problem ? problem : ticks > 0.0f ? compiler->Finish ( data ) : "no work";

}

static void Compile ()
{

	Compiler *compiler = RunCompiler ( "C++_Compiler" ), *linker = RunCompiler ( "C++_Linker" ), *patcher = RunCompiler ( "C++_PatchUtil" );
	std::set <std::string> places;

	for ( int i = 0; i < Sources::NumPrograms (); ++i ) {

		ProgramSource const *program = Sources::GetProgram (i);
		std::string const file = std::string ( program->title ) + ( program->patch ? ".patch" : ".cpp" );

		// It lies on one server of a software company

		Data *found = NULL;
		int copies = 0;
		DArray <VLocation *> *places_ = game->GetWorld ()->locations.ConvertToDArray ();
		for ( size_t v = 0; v < places_->size (); ++v ) {
			Computer *comp = places_->valid (v) ? places_->get (v)->GetComputer () : NULL;
			if ( comp && comp->databank.get ( file.c_str () ) ) {
				found = comp->databank.get ( file.c_str () );
				if ( comp->TYPE == COMPUTER_TYPE_INTERNALSERVICESMACHINE ) places.insert ( comp->name );
				++copies;
			}
		}
		delete places_;
		if ( !found ) {
			printf ( "Driver: check source %s is nowhere\n", file.c_str () );
			continue;
		}

		Put ( file.c_str (), found->TYPE, found->size, found->encrypted, found->version );
		Compiler *first = program->patch ? patcher : compiler;
		std::string const locked = Work ( first, file.c_str () );
		Memory ()->get ( file.c_str () )->SetEncryption ( 0 );
		std::string const other = program->patch ? Work ( first, file.c_str () ) : Work ( linker, file.c_str () );
		std::string done;

		if ( program->patch ) {
			Put ( program->title, DATATYPE_PROGRAM, program->size, 0, program->version - 1.0f );
			done = Work ( patcher, file.c_str () );
		}
		else {
			Memory ()->setSize ( Memory ()->GetSize () + 40 );
			done = Work ( compiler, file.c_str () ) + ", ";
			done += Work ( linker, ( std::string ( program->title ) + ".o" ).c_str () );
		}

		Data *best = Memory ()->bestVersion ( program->title );
		ComputerUpgrade const *shop = GetSoftwareUpgrade ( program->title );
		float dearest = 0.0f;
		for ( int s = 0; s < NUM_STARTINGSOFTWAREUPGRADES; ++s )
			if ( strcmp ( SOFTWARE_UPGRADES [s].name, program->title ) == 0 ) dearest = std::max ( dearest, (float) SOFTWARE_UPGRADES [s].data );

		game->GetInterface ()->GetTaskManager ()->RunSoftware ( program->title, best ? best->version : 0.0f );
		bool const runs = SvbGetTask ( program->title ) != NULL;
		if ( runs ) SvbRemoveTask ( SvbGetTask ( program->title ) );
		if ( !runs ) {
			Me ()->gateways.get (0)->AdjustRAM ();
			printf ( "Driver: check room %d\n", (int) Me ()->gateways.get (0)->freeram );
		}
		printf ( "Driver: check source %s | %d | %s | %s | %s | %.0f over %.0f | %s %s\n", file.c_str (), copies, locked.c_str (), other.c_str (),
				 done.c_str (), best ? best->version : 0.0f, dearest, runs ? "runs" : "does not run",
				 shop && best && best->softwareTYPE != shop->TYPE && !program->patch ? "of a wrong kind" : "" );
		fflush ( stdout );

	}

	SvbRemoveTask ( SvbGetTask ( "C++_PatchUtil" ) );
	Put ( "Notes", DATATYPE_DATA );
	Put ( "core.cpp", DATATYPE_SOURCE );
	printf ( "Driver: check refused %s, %s, %s, %s\n", Work ( compiler, "Notes" ).c_str (), Work ( linker, "Notes" ).c_str (), Work ( linker, "File_Copier.cpp" ).c_str (),
			 Work ( RunCompiler ( "Library_Compiler" ), "core.cpp" ).c_str () );

}


// ============================================================================
// Second act


static int Copies ( char const *title )
{

	int copies = 0;
	DArray <VLocation *> *places = game->GetWorld ()->locations.ConvertToDArray ();
	for ( size_t i = 0; i < places->size (); ++i ) {
		Computer *comp = places->valid (i) ? places->get (i)->GetComputer () : NULL;
		if ( comp && comp->databank.get ( title ) ) ++copies;
	}
	delete places;
	return copies;									// The gateway of the player is one of the places

}

static void Lose ( char const *title )
{

	DArray <VLocation *> *places = game->GetWorld ()->locations.ConvertToDArray ();
	for ( size_t i = 0; i <= places->size (); ++i ) {
		Computer *comp = i < places->size () && places->valid (i) ? places->get (i)->GetComputer () : NULL;
		DataBank *files = i == places->size () ? Memory () : comp ? &comp->databank : NULL;
		for ( size_t d = 0; files && d < files->GetDataSize (); ++d )
			if ( files->GetDataFile (d) && strcmp ( files->GetDataFile (d)->title, title ) == 0 ) files->RemoveDataFile (d);
	}
	delete places;

}

static void Story ( char const *step )
{

	PlotGenerator *plot = &game->GetWorld ()->plotgenerator;
	NagiStory *nagi = &plot->nagi;

	if ( strcmp ( step, "files" ) == 0 ) {
		plot->asideonespecreceived = true;
		nagi->Update ( true );
	}
	else if ( strcmp ( step, "wait" ) == 0 ) {
		nagi->Hurry ();
		nagi->Update ( true );
	}
	else if ( strcmp ( step, "build" ) == 0 ) {
		Message *mail = Me ()->messages.get ( Me ()->messages.size () - 1 );
		printf ( "Driver: check attached %s\n", mail->get () ? mail->get ()->title : "nothing" );
		Put ( "nagicore.cpp", DATATYPE_SOURCE );
		Put ( "nagispec.cpp", DATATYPE_SOURCE );
		Put ( "nagidata.cpp", DATATYPE_SOURCE );
		std::string const built = Work ( RunCompiler ( "Library_Compiler" ), "nagispec.cpp" );
		printf ( "Driver: check built %s, copies %d\n", built.c_str (), Copies ( "nagicore.cpp" ) + Copies ( "nagispec.cpp" ) + Copies ( "nagidata.cpp" ) );
	}
	else if ( strcmp ( step, "lose" ) == 0 ) {
		while ( Me ()->messages.size () > 0 ) Me ()->RemoveMessage (0);
		Lose ( "Library_Compiler" );
		Lose ( "nagicore.cpp" );
		nagi->Hurry ();
		nagi->Update ( true );
		std::string sent;
		for ( size_t i = 0; i < Me ()->messages.size (); ++i )
			if ( Me ()->messages.get (i)->get () ) sent += std::string ( " " ) + Me ()->messages.get (i)->get ()->title;
		size_t const mails = Me ()->messages.size ();
		nagi->Hurry ();
		nagi->Update ( true );
		printf ( "Driver: check sent%s, again %d\n", sent.c_str (), (int) ( Me ()->messages.size () - mails ) );
		return;
	}
	else if ( strcmp ( step, "trace" ) == 0 ) {

		// How much longer a trace takes with its help, on routes without an account

		std::vector <Computer *> hops;
		while ( hops.size () < 200 ) hops.push_back ( WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE ) );
		Computer *target = hops [0];
		target->SetTraceAction ( COMPUTER_TRACEACTION_LEGAL );
		int const SPEEDS [] = { 5, 35, 300 };
		int sums [2][3] = { { 0, 0, 0 }, { 0, 0, 0 } };
		for ( int helps = 0; helps < 2; ++helps ) {
			if ( helps ) {
				Me ()->gateways.get (0)->GiveKEXTUpgrade ( 2 );
				nagi->GiveToMarie ();
			}
			for ( int s = 0; s < 3; ++s ) {
				target->SetTraceSpeed ( SPEEDS [s] );
				for ( size_t i = 0; i < hops.size (); ++i ) sums [helps][s] += Me ()->TimeToTrace ( target->ip, hops [i]->ip );
			}
		}
		printf ( "Driver: check slower %d, %d, %d\n", sums [1][0] * 100 / sums [0][0], sums [1][1] * 100 / sums [0][1], sums [1][2] * 100 / sums [0][2] );
		return;

	}
	else if ( strcmp ( step, "take" ) == 0 ) {
		Computer *home = At ( game->GetWorld ()->GetPerson ( "Marie Gunsolus" )->localhost );
		Data *log = home->databank.get ( "musana.log" );
		if ( log ) Memory ()->insert ( new Data ( log ) );
		printf ( "Driver: check log %s, link %s\n", log ? log->encrypted ? "encrypted" : "open" : "nowhere", Me ()->HasLink ( home->ip ) ? "yes" : "no" );
	}
	else if ( strcmp ( step, "uplink" ) == 0 || strcmp ( step, "marie" ) == 0 || strcmp ( step, "locked" ) == 0 ) {
		Data *log = new Data ( Memory ()->get ( "musana.log" ) );
		if ( strcmp ( step, "locked" ) != 0 ) log->SetEncryption ( 0 );
		Message *mail = new Message ();
		mail->SetFrom ( "PLAYER" );
		mail->SetTo ( strcmp ( step, "marie" ) == 0 ? "usagi@ironmeridian.net" : "internal@uplinkcorp.net" );
		mail->SetSubject ( "musana.log" );
		mail->SetBody ( "Here it is" );
		mail->AttachData ( log );
		mail->Send ();
		game->GetWorld ()->GetMailTarget ( mail->to )->Update ();
	}

	else if ( strcmp ( step, "reset" ) == 0 ) {
		*nagi = NagiStory ();
		Memory ()->RemoveDataFile ( Memory ()->GetDataIndex ( Memory ()->get ( "musana.log" )->position ) );
		CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
		while ( uplink->news.size () > 0 ) uplink->news.remove (0);
	}

	Message *last = Me ()->messages.get ( Me ()->messages.size () - 1 );
	printf ( "Driver: check nagi %s | %d | %s | kernel %d, help %d | %d | %s%s\n", step, nagi->GetScene (), last->GetSubject (),
			 Me ()->gateways.get (0)->HasKEXTUpgrade ( 2 ), nagi->HelpsPlayer (), Me ()->GetBalance (),
			 News ( "Uplink presents Safe Gateway" ) ? "safe " : "", News ( "Death of Jesse Wilson investigated again" ) ? "wilson" : "" );

}


// ============================================================================
// Backdoors


static Computer *door = NULL;

static void Door ( char const *step )
{

	Backdoors *doors = &game->GetWorld ()->plotgenerator.backdoors;
	RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();

	if ( strcmp ( step, "guest" ) == 0 || strcmp ( step, "admin" ) == 0 ) {
		while ( !door || PlotGenerator::IsPlotCompany ( door->companyname ) )
			door = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, "Uplink", 60 );
		door->security.RemoveAllSystems ();									// Not every world has one without a monitor
		Go ( door->ip );
		remote->SetSecurity ( step, strcmp ( step, "admin" ) == 0 ? 1 : 3 );
		if ( !SvbGetTask ( "Backdoor" ) ) game->GetInterface ()->GetTaskManager ()->RunSoftware ( "Backdoor", 1.0 );
	}
	else if ( strcmp ( step, "leave" ) == 0 ) Leave ();
	else if ( strcmp ( step, "clean" ) == 0 ) door->logbank.empty ();
	else if ( strcmp ( step, "find" ) == 0 ) {
		doors->Hurry ();
		doors->Update ();
		door->SetTraceAction ( COMPUTER_TRACEACTION_LEGAL );
		for ( int i = 0; i < 2; ++i ) door->CheckForSecurityBreaches ();
	}
	else if ( strcmp ( step, "again" ) == 0 ) {
		Go ( door->ip );
		doors->Install ( door, 1.0 );
		Leave ();
	}

	// The computer after loading is another object

	if ( strcmp ( step, "loaded" ) == 0 ) {
		DArray <VLocation *> *places = game->GetWorld ()->locations.ConvertToDArray ();
		for ( size_t i = 0; i < places->size (); ++i )
			if ( places->valid (i) && doors->Has ( places->get (i)->ip ) ) door = places->get (i)->GetComputer ();
		delete places;
	}

	std::string account = "none";
	for ( size_t i = 0; i < door->recordbank.records.size (); ++i ) {
		LogInRecord *record = (LogInRecord *) door->recordbank.GetRecord (i);
		std::string const name = record->getName ();
		if ( name != "admin" && record->getSecurity () == 1 ) account = "level 1";
	}

	int suspicious = 0;
	for ( size_t i = 0; i < door->logbank.logs.size (); ++i )
		suspicious += door->logbank.logs.valid (i) && door->logbank.logs.get (i)->data1 && strstr ( door->logbank.logs.get (i)->data1, "created (level 1)" ) &&
					  door->logbank.logs.get (i)->SUSPICIOUS != LOG_NOTSUSPICIOUS;

	int hunts = 0;
	CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	for ( size_t i = 0; i < uplink->missions.size (); ++i ) {
		Mission *m = uplink->missions.get (i);
		hunts += m->TYPE == MISSION_TRACEUSER && strcmp ( m->completionA, door->ip ) == 0 && m->completionC && strcmp ( m->completionC, "PLAYER" ) == 0;
	}

	BTree <char *> *codes = Me ()->codes.find ( door->ip );
	printf ( "Driver: check door %s | %s | known %d | %s | suspicious %d | hunts %d\n", step, account.c_str (), codes ? (int) codes->size () : 0,
			 doors->Has ( door->ip ) ? "active" : "not active", suspicious, hunts );

}

// How many days each version lasts

static void Days ()
{

	Backdoors *doors = &game->GetWorld ()->plotgenerator.backdoors;
	Computer *comp = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, "Uplink", 30 );
	Go ( comp->ip );
	Date now;
	now.SetDate ( &(game->GetWorld ()->date) );

	for ( int version = 1; version <= 3; ++version ) {

		int shortest = 99, longest = 0, halved = 0;

		for ( int i = 0; i < 60; ++i ) {
			doors->entries.clear ();
			doors->Install ( comp, (float) version );
			int hours [2];
			for ( int n = 0; n < 2; ++n ) {
				Date date;
				date.SetDate ( &now );
				hours [n] = 0;
				while ( doors->entries [0].found.After ( &date ) ) { date.AdvanceHour ( 1 ); ++hours [n]; }
				doors->Noticed ( comp->ip );
			}
			shortest = std::min ( shortest, hours [0] / 24 );
			longest = std::max ( longest, hours [0] / 24 );
			halved += hours [1] <= hours [0] / 2 + 24 && hours [1] < hours [0];
		}

		printf ( "Driver: check days %d lasts %d to %d, halved %d\n", version, shortest, longest, halved );

	}

	doors->entries.clear ();
	Leave ();

}


// ============================================================================
// Surprises


static Mission *surprised = NULL;
static int balance = 0;									// Before the player got the mission

static void Surprise ( char const *what )
{

	int const kind = strcmp ( what, "admin" ) == 0 ? SURPRISE_ADMIN : strcmp ( what, "lied" ) == 0 ? SURPRISE_LIED : SURPRISE_MOVED;

	if ( strcmp ( what, "often" ) == 0 ) {

		// How often something happens to an ordinary mission

		int decided [5] = { 0, 0, 0, 0, 0 }, early = 0;
		for ( int i = 0; i < 600; ++i ) {
			Mission *made = new Mission ();
			Mission &mission = *made;
			mission.SetTYPE ( MISSION_STEALFILE );
			Computer *comp = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, "Uplink", 60 );
			mission.SetCompletion ( comp->ip, "Nothing", NULL, NULL, NULL );
			Me ()->rating.uplinkrating = i < 300 ? 2 : 5;
			Surprises::Decide ( &mission );
			++decided [i < 300 ? 0 : mission.surprise];
			if ( i < 300 && mission.surprise != SURPRISE_NONE ) ++early;
			made->Deleteme ( true );
		}
		printf ( "Driver: check often early %d, none %d, admin %d\n", early, decided [1], decided [2] );
		return;

	}

	if ( strcmp ( what, "hurry" ) == 0 ) {
		game->GetWorld ()->plotgenerator.surprises.Hurry ();
		return;
	}

	if ( strcmp ( what, "finish" ) != 0 && strcmp ( what, "state" ) != 0 && strcmp ( what, "slow" ) != 0 ) {

		Me ()->rating.uplinkrating = 5;
		Computer *target;
		Company *employer;
		do {
			target = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_CENTRALMAINFRAME, "Uplink", 60 );
			employer = WorldGenerator::GetRandomCompany ();
		} while ( target->tracespeed <= 0 || strcmp ( target->companyname, employer->name ) == 0 || PlotGenerator::IsPlotCompany ( target->companyname ) ||
				  PlotGenerator::IsPlotCompany ( employer->name ) || strcmp ( employer->name, "Uplink" ) == 0 );
		surprised = MissionGenerator::Generate_StealSingleFile ( employer, target, 3 );
		LList <Mission *> *offered = &( (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" ) )->missions;
		offered->remove ( offered->find ( surprised ) );
		UpdateLListIndexes ( (LList <UplinkObject *> *) offered, game->GetWorld ()->GetCompany ( "Uplink" ), 0 );
		surprised->paymentmethod = strcmp ( what, "half" ) == 0 ? MISSIONPAYMENT_HALFATSTART :
								   strcmp ( what, "all" ) == 0 ? MISSIONPAYMENT_ALLATSTART : MISSIONPAYMENT_AFTERCOMPLETION;
		balance = Me ()->GetBalance ();
		Me ()->GiveMission ( surprised );

		std::string const before = surprised->completionA;
		int const payment = surprised->payment;
		SecuritySystem *proxy = target->security.GetSystemType ( SECURITY_TYPE_PROXY );
		float const level = proxy ? proxy->level : 0.0f;
		Surprises::Force ( kind );
		// A mainframe takes connections from its own company only

		Go ( target->ip, game->GetWorld ()->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( target->companyname ) )->ip );
		proxy = target->security.GetSystemType ( SECURITY_TYPE_PROXY );

		Computer *now = At ( surprised->completionA );
		printf ( "Driver: check surprise %s | %s | %d%% | file there %d, still here %d | %s | mail %d | proxy %+.0f\n", what,
				 before == surprised->completionA ? "same place" : strcmp ( now->companyname, target->companyname ) == 0 ? "same company" : "elsewhere",
				 surprised->payment * 100 / payment, now->databank.get ( surprised->completionB ) != NULL,
				 target->databank.get ( surprised->completionB ) != NULL, Me ()->HasLink ( now->ip ) ? "link" : "no link",
				 Mails ( "The file has moved" ), ( proxy ? proxy->level : 0.0f ) - level );

	}

	if ( strcmp ( what, "finish" ) == 0 ) {

		Data *file = new Data ( At ( surprised->completionA )->databank.get ( surprised->completionB ) );
		file->SetEncryption ( 0 );
		Message *mail = new Message ();
		mail->SetFrom ( "PLAYER" );
		mail->SetTo ( surprised->contact );
		mail->SetSubject ( surprised->description );
		mail->SetBody ( surprised->description );
		mail->AttachData ( file );
		int const before = Me ()->GetBalance (), payment = surprised->payment;
		mail->Send ();
		game->GetWorld ()->GetMailTarget ( mail->to )->Update ();
		printf ( "Driver: check finish paid %d of %d, completed %d, sorry %d\n", Me ()->GetBalance () - before, payment, Mails ( "Mission completed" ),
				 Mails ( "Compensation for your last mission" ) );
		printf ( "Driver: check total %d of %d\n", Me ()->GetBalance () - balance, payment );

	}

	if ( strcmp ( what, "state" ) == 0 )
		printf ( "Driver: check state surprise %d, trace %d\n", surprised->surprise, Me ()->GetConnection ()->TraceInProgress () );

	if ( strcmp ( what, "slow" ) == 0 )					// So that the trace is still there when the check looks
		Me ()->GetRemoteHost ()->GetComputer ()->SetTraceSpeed ( 300 );

}


// ============================================================================
// Tools


static void Tools ( char const *what )
{

	if ( strcmp ( what, "gone" ) == 0 ) {

		// Something else removes the file they work on

		Memory ()->Format ();
		Put ( "Packed", DATATYPE_DATA, 2 );
		int const index = Memory ()->GetDataIndex ( Memory ()->get ( "Packed" )->position );
		int const position = Memory ()->get ( "Packed" )->position;

		game->GetInterface ()->GetTaskManager ()->RunSoftware ( "Decompressor", 1.0 );
		game->GetInterface ()->GetTaskManager ()->RunSoftware ( "Compressor", 1.0 );
		Decompressor *first = (Decompressor *) SvbGetTask ( "Decompressor" );
		Compressor *second = (Compressor *) SvbGetTask ( "Compressor" );
		game->GetInterface ()->GetTaskManager ()->RunSoftware ( "Encrypter", 1.0 );
		Encrypter *third = (Encrypter *) SvbGetTask ( "Encrypter" );
		third->source = Memory ();
		third->sourceindex = position;
		third->numticksrequired = 1000;
		third->remotefile = false;
		third->status = ENCRYPTER_WORKING;
		first->source = second->source = Memory ();
		first->sourceindex = second->sourceindex = position;
		first->numticksrequired = second->numticksrequired = 1000;
		first->remotefile = second->remotefile = false;
		first->status = DECOMPRESSOR_WORKING;
		second->status = COMPRESSOR_WORKING;

		Memory ()->RemoveDataFile ( index );
		first->Tick (1);
		second->Tick (1);
		third->Tick (1);
		printf ( "Driver: check gone %d %d %d\n", first->status == DECOMPRESSOR_DONE, second->status == COMPRESSOR_DONE, third->status == ENCRYPTER_DONE );

	}
	else if ( strcmp ( what, "allowed" ) == 0 ) {

		// A patched tool on a computer that lets only the programs of its server run

		Computer *target = NULL;
		DArray <VLocation *> *places = game->GetWorld ()->locations.ConvertToDArray ();
		for ( size_t i = 0; i < places->size () && !target; ++i ) {
			Computer *comp = places->valid (i) ? places->get (i)->GetComputer () : NULL;
			if ( comp && comp->isrunning && comp->isexternallyopen && !( comp->TYPE & COMPUTER_TYPE_LAN ) &&
				 !comp->security.IsRunning_SessionKey () && comp->security.IsRunning_AccessControl () ) target = comp;
		}
		delete places;
		game->GetInterface ()->GetTaskManager ()->RunSoftware ( "Decrypter", 8.0f );
		if ( target ) Go ( target->ip );
		bool const kept = SvbGetTask ( "Decrypter" ) != NULL;

		std::string ran;
		char const *const TITLES [] = { "Decrypter", "Decompressor", "Decrypter", "Password_Breaker" };
		float const VERSIONS [] = { 8.0f, 5.0f, 9.0f, 4.0f };
		for ( int i = 0; i < 4; ++i ) {
			while ( SvbGetTask ( TITLES [i] ) ) SvbRemoveTask ( SvbGetTask ( TITLES [i] ) );
			game->GetInterface ()->GetTaskManager ()->RunSoftware ( TITLES [i], VERSIONS [i] );
			ran += SvbGetTask ( TITLES [i] ) ? " yes" : " no";
		}
		printf ( "Driver: check allowed on %s, connected %d, kept %d:%s\n", target ? target->name : "nothing", Me ()->IsConnected (), kept, ran.c_str () );

	}
	else if ( strcmp ( what, "room" ) == 0 ) {

		// Does a server know how much room it has?

		int wrong = 0;
		for ( int i = 0; i < 50; ++i ) {
			DataBank *files = &WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE )->databank;
			if ( files->GetDataSize () == 0 ) continue;
			files->RandomizeDataPlacement ();
			size_t room = 0;
			for ( size_t m = 0; m < files->memory.size (); ++m ) room += !files->memory.valid (m);
			if ( files->freespace != room ) ++wrong;
		}
		printf ( "Driver: check room wrong %d\n", wrong );

	}
	else if ( strcmp ( what, "lost" ) == 0 ) {

		int const before = Copies ( "File_Copier.cpp" );
		Lose ( "File_Copier.cpp" );
		int const lost = Copies ( "File_Copier.cpp" );
		game->GetWorld ()->date.AdvanceDay ( 5 );
		for ( int i = 0; i < 2; ++i ) game->GetWorld ()->plotgenerator.sources.Update ();
		printf ( "Driver: check lost %d, %d, %d, patches %d\n", before, lost, Copies ( "File_Copier.cpp" ), Copies ( "Decrypter.patch" ) );

	}

}


// ============================================================================
// Repairs


static std::string HardwareOf ( Gateway *gateway, int type )
{

	std::string text;
	for ( size_t i = 0; i < gateway->hardware.size (); ++i )
		if ( gateway->hardware.get (i)->TYPE == type ) text += std::string ( text.empty () ? "" : ", " ) + gateway->hardware.get (i)->getName ();
	return text;

}

// The songs of the options without the screen, some of them without a button

static void Presets ()
{

	AudioOptionsInterface screen;
	LList <char *> *before = AudioOptionsInterface::coreSongs;
	AudioOptionsInterface::coreSongs = new LList <char *> ();
	char const *const SONGS [] = { "odd.uni", "music/serenity.uni", "music/symphonic.uni" };
	for ( int i = 0; i < 3; ++i ) {
		char *name = new char [64];
		strcpy ( name, SONGS [i] );
		AudioOptionsInterface::coreSongs->insert_back ( name );
	}
	if ( !AudioOptionsInterface::userSongs ) AudioOptionsInterface::userSongs = new DArray <char *> ();

	screen.CreatePlaylistButtons ();
	AudioOptionsInterface::SongPresetClick ( EclGetButton ( "preset_classic" ) );
	EclButton *odd = EclGetButton ( "odd toggle" );
	printf ( "Driver: check presets odd %s, serenity %s, songs %d\n", odd ? odd->caption : "missing",
			 EclGetButton ( "serenity toggle" )->caption, AudioOptionsInterface::songcount );

	AudioOptionsInterface::coreSongs = before;

}

static Computer *WithScreen ( int kind, int &index )
{

	Computer *found = NULL;
	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < all->size () && !found; ++i )
		if ( all->valid (i) )
			for ( int s = 0; s < all->get (i)->screens.size () && !found; ++s )
				if ( all->get (i)->screens.valid (s) && all->get (i)->screens.get (s)->GetOBJECTID () == kind ) {
					found = all->get (i);
					index = s;
				}
	delete all;
	return found;

}

static bool GoodCode ( char const *code )
{

	int length = 0;
	for ( ; code [length]; ++length )
		if ( code [length] < 1 || code [length] > 25 ) return false;
	return length == 8;

}

// Codes as somebody could write them into a saved game
static void Codes ()
{

	char const *const BROKEN [] = { "", "\x01", "ABCDEFGH", "\x1a\x1a\x1a\x1a\x1a\x1a\x1a\x1a",
									"\x7f\x7f\x7f\x7f\x7f\x7f\x7f\x7f", "\x80\x80\xff\xff\xe0\xf0\xfb\xfc" };
	int const DIFFICULTIES [] = { 100, 300, 600 };
	int outside = 0, wrong = 0;

	for ( size_t c = 0; c < sizeof ( BROKEN ) / sizeof ( BROKEN [0] ); ++c )
		for ( int d = 0; d < 3; ++d ) {
			unsigned char around [600], code [16];
			memset ( around, 2, sizeof ( around ) );
			memset ( around + 300, 0, 25 );
			memset ( code, 0x1b, sizeof ( code ) );				// What stands behind the end of a short one
			strcpy ( (char *) code, BROKEN [c] );
			VDPIN::setGrid ( around + 300, (char *) code, DIFFICULTIES [d] );
			for ( int i = 0; i < 600; ++i ) {
				if ( i >= 300 && i < 325 ) wrong += around [i] > 3;
				else outside += around [i] != 2;
			}
		}

	printf ( "Driver: check codes outside %d, wrong %d\n", outside, wrong );

}

// A lock whose code is broken or gone gets a new one
static void LostCode ( char const *name, int kind, bool gone )
{

	int index = 0;
	Computer *comp = WithScreen ( kind, index );
	if ( !comp ) { printf ( "Driver: check no %s\n", name ); return; }

	comp->Generate ();
	LogInRecord *record = (LogInRecord *) comp->recordbank.GetRecordFromName ( name );
	if ( gone ) record->setName ( "lost" );
	else record->setPassword ( "nonsense" );

	Go ( comp->ip );
	comp->traceaction = 0;
	game->GetInterface ()->GetRemoteInterface ()->RunScreen ( index );

	record = (LogInRecord *) comp->recordbank.GetRecordFromName ( name );
	bool good = record && ( kind == OID_VDPINSCREEN ? GoodCode ( record->getPassword () ) : atoi ( record->getPassword () ) > 0 );
	printf ( "Driver: check %s %s, %s\n", name, gone ? "gone" : "broken", good ? "new code" : "no code" );

}

// The mail about the codes of a company, when they are gone from its computers
static void MailOfLostCodes ()
{

	DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
	int written = 0, codes = 0, empty = 0;
	for ( size_t i = 0; i < all->size (); ++i ) {
		if ( !all->valid (i) || all->get (i)->size < 83 ) continue;
		DArray <Computer *> *computers = game->GetWorld ()->computers.ConvertToDArray ();
		for ( size_t c = 0; c < computers->size (); ++c )
			if ( computers->valid (c) && strcmp ( computers->get (c)->companyname, all->get (i)->name ) == 0 ) {
				computers->get (c)->Generate ();
				char const *const NAMES [] = { "vdpin", "vsec" };
				for ( int n = 0; n < 2; ++n ) {
					Record *record = computers->get (c)->recordbank.GetRecordFromName ( NAMES [n] );
					if ( record ) record->setName ( "lost" );
				}
			}
		delete computers;
		Person *boss = game->GetWorld ()->GetPerson ( all->get (i)->boss );
		size_t before = boss->messages.size ();
		MailGenerator::GenerateSecurityMail ( all->get (i), boss );
		if ( boss->messages.size () == before ) continue;
		++written;
		std::string body = boss->messages.get ( before )->GetBody ();
		for ( size_t at = 0; ( at = body.find ( "your VDPIN:", at ) ) != std::string::npos; ) {
			at += strlen ( "your VDPIN:" );
			empty += body.substr ( at, body.find ( '\n', at ) - at ).size () != 16;		// Eight letters
			++codes;
		}
	}
	delete all;
	printf ( "Driver: check mails %s, codes %s, empty %d\n", written ? "written" : "none", codes ? "in them" : "none", empty );

}

static void Repair ( char const *what )
{

	if ( strcmp ( what, "gateway" ) == 0 ) {

		// Three of each, and room for two

		Gateway *gateway = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
		int const TYPES [] = { GATEWAYUPGRADETYPE_SECURITY, GATEWAYUPGRADETYPE_UPGRADE };
		std::string had [2];
		for ( int t = 0; t < 2; ++t ) {
			for ( int i = 0; i < NUM_STARTINGHARDWAREUPGRADES; ++i )
				if ( HARDWARE_UPGRADES [i].TYPE == TYPES [t] && ( t ? gateway->GetNumUpgrades () : gateway->GetNumSecurity () ) < 3 )
					gateway->GiveHardware ( HARDWARE_UPGRADES [i].name );
			while ( ( t ? gateway->GetNumUpgrades () : gateway->GetNumSecurity () ) < 3 )
				gateway->GiveHardware ( gateway->hardware.get ( gateway->hardware.size () - 1 )->getName () );
			had [t] = HardwareOf ( gateway, TYPES [t] );
		}
		GatewayDef *smaller = new GatewayDef ( *gateway->curgatewaydef );
		smaller->maxsecurity = smaller->maxupgrades = 2;
		gateway->newgatewaydef = smaller;
		gateway->ExchangeGatewayComplete ();
		for ( int t = 0; t < 2; ++t )
			printf ( "Driver: check exchanged %s | %s\n", had [t].c_str (), HardwareOf ( gateway, TYPES [t] ).c_str () );

	}
	else if ( strcmp ( what, "music" ) == 0 ) {

		SgSetModVolume ( 50, true );
		SgPlaylist_Create ( "other" );
		SgPlaylist_AddSong ( "other", "music/serenity.uni", false );
		SgPlaylist_Play ( "main" );
		SgPlaylist_Play ( "other" );
		int const end = (int) EclGetAccurateTime () + 4500;
		while ( (int) EclGetAccurateTime () < end ) {
			SgUpdate ();
			usleep ( 20000 );
		}
		int const after = SgGetModVolume ();

		// The player turns it down in the middle of the next fade

		SgSetModVolume ( 50, true );
		SgPlaylist_Play ( "main" );
		int const second = (int) EclGetAccurateTime () + 4500;
		bool turned = false;
		while ( (int) EclGetAccurateTime () < second ) {
			if ( !turned && (int) EclGetAccurateTime () > second - 2500 ) {
				SgSetModVolume ( 20, true );
				turned = true;
			}
			SgUpdate ();
			usleep ( 20000 );
		}
		printf ( "Driver: check volume 50, after %d, turned %d\n", after, SgGetModVolume () );

	}
	else if ( strcmp ( what, "newest" ) == 0 ) {

		Memory ()->Format ();
		Put ( "Twin", DATATYPE_DATA, 1, 0, 3.0f );
		Put ( "Twin", DATATYPE_DATA, 1, 0, 1.0f );
		Put ( "Twin", DATATYPE_DATA, 1, 0, 2.0f );
		printf ( "Driver: check newest %.1f\n", Memory ()->bestVersion ( "Twin" )->version );

	}
	else if ( strcmp ( what, "catalogue" ) == 0 ) {

		// The files on the list are gone when it is copied, one of them or all

		Memory ()->Format ();
		Put ( "File_Copier", DATATYPE_PROGRAM, 1 );
		Put ( "First", DATATYPE_DATA, 1 );
		Put ( "Last", DATATYPE_DATA, 1 );
		Go ( game->GetWorld ()->GetComputer ( COMPUTERNAME_MEDICALDATABASE )->ip );
		for ( int all = 0; all < 2; ++all ) {
			game->GetInterface ()->GetTaskManager ()->RunSoftware ( "File_Catalogue", 1.0 );
			FileCatalogue *task = (FileCatalogue *) SvbGetTask ( "File_Catalogue" );
			if ( !task ) { printf ( "Driver: check no catalogue\n" ); return; }
			if ( !all ) task->AddItem ( "First" );
			task->AddItem ( "Gone" );
			task->AddItem ( all ? "Lost" : "Last" );
			task->source = Memory ();
			task->remote = false;
			int const ram = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->freeram;
			DataBank *target = &Me ()->GetRemoteHost ()->GetComputer ()->databank;
			task->SetTarget ( target, "hud_software", target->GetSize () - 1 );
			printf ( "Driver: check catalogue %d left, %s, memory %d\n", (int) task->files.size (),
					 task->status == FILECATALOGUE_COPYING ? "copying" : "finished", ram - (int) Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->freeram );
			SvbRemoveTask ( (Task *) task );
		}

	}
	else if ( strcmp ( what, "person" ) == 0 ) {

		// Somebody nobody knows, first looked at and then arrested

		Computer *comp = game->GetWorld ()->GetComputer ( "Global Criminal Database" );
		CriminalRecord *record = new CriminalRecord ();
		record->setName ( "Nobody Atall" );
		record->setConviction ( "None\n" );
		comp->recordbank.AddRecord ( record );
		Go ( comp->ip );
		comp->security.RemoveAllSystems ();
		RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();
		for ( int s = 0; s < comp->screens.size (); ++s )
			if ( comp->screens.valid (s) && comp->screens.get (s)->GetOBJECTID () == OID_GENERICSCREEN &&
				 ( (GenericScreen *) comp->screens.get (s) )->SCREEN_TYPE == SCREEN_CRIMINALSCREEN ) remote->RunScreen (s);
		CriminalScreenInterface *screen = (CriminalScreenInterface *) remote->GetInterfaceScreen ();
		for ( int i = 0; i < comp->recordbank.records.size (); ++i )
			if ( comp->recordbank.records.valid (i) && comp->recordbank.GetRecord (i) == record ) screen->recordindex = i;
		screen->UpdateScreen ();
		CriminalScreenInterface::ArrestClick ( NULL );
		printf ( "Driver: check unknown %s, profile '%s', %s\n", EclGetButton ( "criminal_name" )->caption,
				 EclGetButton ( "criminal_profile" )->caption, EclGetButton ( "msgbox_title" ) ? EclGetButton ( "msgbox_title" )->caption : "nothing" );

	}
	else if ( strcmp ( what, "songs" ) == 0 )

		Presets ();

	else if ( strcmp ( what, "leave" ) == 0 ) {

		// An old log of somebody else with the same number, and the player's own arrival ten minutes ago

		Computer *comp = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE );
		comp->traceaction = 1;
		Date old;
		old.SetDate ( &( game->GetWorld ()->date ) );
		old.AdvanceDay ( -1 );
		if ( Me ()->IsConnected () ) Leave ();
		char route [16];
		UplinkSnprintf ( route, sizeof ( route ), "%d", (int) Me ()->GetConnection ()->bounceid );
		AccessLog *other = new AccessLog ();
		other->SetProperties ( &old, IP_INTERNIC, "Somebody", LOG_NOTSUSPICIOUS, LOG_TYPE_CONNECTIONOPENED );
		other->SetData2 ( route );
		comp->logbank.empty ();
		comp->logbank.AddLog ( other );
		Go ( comp->ip );
		Me ()->GetConnection ()->BeginTrace ();
		game->GetWorld ()->date.AdvanceMinute ( 10 );
		Me ()->GetConnection ()->Disconnect ();
		std::string marked;
		for ( size_t i = 0; i < comp->logbank.logs.size (); ++i )
			if ( comp->logbank.logs.valid (i) && comp->logbank.logs.get (i)->SUSPICIOUS == LOG_SUSPICIOUS )
				marked += std::string ( " " ) + comp->logbank.logs.get (i)->fromname +
						  ( comp->logbank.logs.get (i)->TYPE == LOG_TYPE_CONNECTIONOPENED ? " arrives" : " leaves" );
		printf ( "Driver: check marked%s\n", marked.c_str () );

	}
	else if ( strcmp ( what, "codes" ) == 0 ) Codes ();
	else if ( strcmp ( what, "broken" ) == 0 || strcmp ( what, "gone" ) == 0 ) {

		LostCode ( "vdpin", OID_VDPINSCREEN, *what == 'g' );
		LostCode ( "vsec", OID_VSECSCREEN, *what == 'g' );

	}
	else if ( strcmp ( what, "mails" ) == 0 ) MailOfLostCodes ();
	else if ( strcmp ( what, "lights" ) == 0 ) {

		// A lock that nothing shows, so the cracker cannot see it

		int index = 0;
		Computer *comp = WithScreen ( OID_VDPINSCREEN, index );
		if ( !comp ) { printf ( "Driver: check no lights\n" ); return; }
		Go ( comp->ip );
		comp->traceaction = 0;
		game->GetInterface ()->GetRemoteInterface ()->RunScreen ( index );
		printf ( "Driver: check lights of %s\n", comp->name );

	}

}


void MoreCheck ( char const *what, char const *step )
{

	if ( strcmp ( what, "slash" ) == 0 ) {

		// Is there room for the letter after a slash?

		int const STYLES [] = { HELVETICA_10, HELVETICA_12, HELVETICA_18 };
		for ( int i = 0; i < 3; ++i )
			printf ( "Driver: check slash %d, S %d, both %d\n", GciTextWidth ( "/", STYLES [i] ), GciTextWidth ( "S", STYLES [i] ), GciTextWidth ( "/S", STYLES [i] ) );

	}
	else if ( strcmp ( what, "names" ) == 0 )		Names ();
	else if ( strcmp ( what, "spam" ) == 0 )		Spam ();
	else if ( strcmp ( what, "virus" ) == 0 )		Catch ();
	else if ( strcmp ( what, "memory" ) == 0 )		TellMemory ( "memory" );
	else if ( strcmp ( what, "put" ) == 0 ) {
		Memory ()->Format ();
		Put ( step, DATATYPE_SOURCE, 2, 0, 3.0f );
	}
	else if ( strcmp ( what, "compile" ) == 0 )		Compile ();
	else if ( strcmp ( what, "nagi" ) == 0 )		Story ( step );
	else if ( strcmp ( what, "door" ) == 0 )		Door ( step );
	else if ( strcmp ( what, "days" ) == 0 )		Days ();
	else if ( strcmp ( what, "surprise" ) == 0 )	Surprise ( step );
	else if ( strcmp ( what, "tools" ) == 0 )		Tools ( step );
	else if ( strcmp ( what, "repair" ) == 0 )		Repair ( step );
	else											printf ( "Driver: check more %s is unknown\n", what );

}

#endif
