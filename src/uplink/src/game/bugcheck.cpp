
/*

  Bug check

	Puts a test build into the places where it once went wrong.
	Builds for players leave it out

  */

#ifndef MOD_PORT

#include <stdio.h>
#include <string.h>

#include <string>
#include <map>
#include <set>
#include <sstream>

#include "eclipse.h"
#include "vanbakel.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/data/data.h"

// The checks look at what the story remembers
#define protected public
#include "world/generator/plotgenerator.h"
#include "world/world.h"
#undef protected

#include "world/message.h"
#include "world/player.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/company/news.h"
#include "world/company/sale.h"
#include "world/computer/bankaccount.h"
#include "world/computer/bankcomputer.h"
#include "world/computer/logbank.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/generator/namegenerator.h"
#include "world/generator/newsgenerator.h"
#include "world/generator/worldgenerator.h"
#include "world/scheduler/eventscheduler.h"
#include "world/scheduler/runplotsceneevent.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/generator/mailgenerator.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/consequencegenerator.h"
#include "world/scheduler/changegatewayevent.h"
#include "world/scheduler/installhardwareevent.h"
#include "world/scheduler/notificationevent.h"
#include "world/scheduler/seizegatewayevent.h"

#include "interface/interface.h"
#include "interface/scrollbox.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/gateway_interface.h"
#include "interface/localinterface/hud_interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/taskmanager/taskmanager.h"
#include "interface/taskmanager/uplinktask.h"

#include "mmgr.h"


static Data *NewKey ( char const *id )
{

	Data *key = new Data ();
	key->SetTitle ( ( std::string ( "Session Key - " ) + id ).c_str () );
	key->SetDetails ( DATATYPE_SESSIONKEY, 1, 0, 0, 0, 2.0 );
	return key;

}

// A key on another computer, at a place where the own memory holds another key

static void LoadRemoteKey ()
{

	int const place = 20;
	Player *player = game->GetWorld ()->GetPlayer ();
	DataBank *remote = &( game->GetWorld ()->GetVLocation ( IP_UPLINKPUBLICACCESSSERVER )->GetComputer ()->databank );
	remote->setSize ( 32 );
	remote->insert ( NewKey ( "remote" ), place );
	player->GetGateway ( GATEWAYSTATUS_FILES )->databank.insert ( NewKey ( "own" ), place );

	game->GetInterface ()->GetTaskManager ()->RunSoftware ( "LAN_Agent", 1.0 );
	( (UplinkTask *) SvbGetTask ( "LAN_Agent" ) )->SetTarget ( remote, "hud_mainmenu", place );

}

static void ReadSpam ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	size_t const before = player->messages.size ();
	MailGenerator::GenerateSpam ( player, true );
	Message *mail = player->messages.size () > before ? player->messages.get ( before ) : NULL;
	printf ( "Driver: check spam %s, %d letters, file %s\n", mail ? mail->GetSubject () : "none",
			 mail ? (int) strlen ( mail->GetBody () ) : 0, mail && mail->get () ? mail->get ()->title : "none" );

}

// Connects to a computer and shows the first of its screens of this kind

static bool ShowScreen ( Computer *comp, int type, char const *user = "neo" )
{

	Connection *connection = game->GetWorld ()->GetPlayer ()->GetConnection ();
	RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();
	if ( connection->Connected () ) connection->Disconnect ();
	connection->Reset ();
	connection->AddVLocation ( comp->ip );
	connection->Connect ();
	remote->RunNewLocation ();
	remote->SetSecurity ( user, 1 );

	for ( int i = 0; i < comp->screens.size (); ++i ) {
		ComputerScreen *screen = comp->screens.valid (i) ? comp->screens.get (i) : NULL;
		if ( !screen || screen->GetOBJECTID () != OID_GENERICSCREEN || ( (GenericScreen *) screen )->SCREEN_TYPE != type ) continue;
		remote->RunScreen ( i );
		return true;
	}

	printf ( "Driver: check no screen %d on %s\n", type, comp->name );
	return false;

}

static void Press ( char const *name )
{

	EclButton *button = EclGetButton ( name );
	if ( button ) button->MouseUp ();
	else printf ( "Driver: check no button %s\n", name );

}

static Computer *Services ()
{

	return game->GetWorld ()->GetVLocation ( IP_UPLINKINTERNALSERVICES )->GetComputer ();

}

// Buys a program in the shop of Uplink, as a click on its row and on "Next version" does

void BuyCheck ( char const *title, int version )
{

	Player *player = game->GetWorld ()->GetPlayer ();
	if ( !ShowScreen ( Services (), SCREEN_SWSALESSCREEN ) ) return;

	CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	int index = 0;
	while ( uplink->GetSWUpgrade ( index ) && strcmp ( uplink->GetSWUpgrade ( index )->title, title ) != 0 ) ++index;

	ScrollBox::GetScrollBox ( "swsales_scroll" )->callback ( "swsales_scroll", index );
	Press ( "SWsale 0" );
	for ( int i = 1; i < version; ++i ) Press ( "swsales_nextver" );
	int const before = player->GetBalance ();
	Press ( "swsales_accept" );

	Gateway *gateway = player->GetGateway ( GATEWAYSTATUS_SOFTWARE );
	Data *have = gateway->databank.get ( title );
	printf ( "Driver: check buy %s %d paid %d, has %.0f, system %d\n", title, version, before - player->GetBalance (), have ? have->version : 0.0, gateway->oldos );

}

static void AddBlankLog ()
{

	LogBank *bank = &( Services ()->logbank );
	int const place = 2;
	while ( bank->logs.size () <= place ) {
		AccessLog *log = new AccessLog ();
		log->SetProperties ( &(game->GetWorld ()->date), "1.1.1.1", "nobody" );
		log->SetData1 ( "Old" );
		bank->AddLog ( log );
	}
	bank->logs.remove ( place );
	game->GetInterface ()->GetTaskManager ()->RunSoftware ( "Log_Modifier", 2.0 );
	( (UplinkTask *) SvbGetTask ( "Log_Modifier" ) )->SetTarget ( bank, "hud_mainmenu", place );

}

static void TellBlankLog ()
{

	LogBank *bank = &( Services ()->logbank );
	printf ( "Driver: check log %s\n", bank->logs.valid (2) ? bank->logs.get (2)->data1 : "none" );

}

static void CompareReceivers ()
{

	Gateway *gateway = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
	int const line = (int) gateway->curgatewaydef->bandwidth;
	gateway->SetModemType ( "Microwave Modem ( 99 Gbit/s )", 99 );
	int const without = (int) gateway->GetBandwidth ();
	gateway->GiveHardware ( "Microwave Receiver" );
	printf ( "Driver: check line %d, modem %d, with receiver %d\n", line, without, (int) gateway->GetBandwidth () );

}

static void ScrollGateways ()
{

	if ( !ShowScreen ( Services (), SCREEN_GATEWAYSELECT ) ) return;
	ScrollBox *bar = ScrollBox::GetScrollBox ( "changegatewayscroll" );
	printf ( "Driver: check gateways %d, bar %d of %d\n", (int) game->GetWorld ()->gatewaydefs.size (), bar->windowSize, bar->numItems );

}

static void BuyInDebt ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	int const gateways = (int) player->gateways.size ();
	player->ChangeBalance ( -player->GetBalance () - 500, "Test" );
	if ( !ShowScreen ( Services (), SCREEN_GATEWAYSELECT ) ) return;
	Press ( "changegateway_buy" );
	printf ( "Driver: check debt %d, new gateways %d\n", player->GetBalance (), (int) player->gateways.size () - gateways );

}

static void TellLoan ( char const *what, BankAccount *account )
{

	printf ( "Driver: check %s balance %s, loan %s, account %d and %d\n", what, EclGetButton ( "loansscreen_balance" ) ? EclGetButton ( "loansscreen_balance" )->caption : "-",
			 EclGetButton ( "loansscreen_loan" ) ? EclGetButton ( "loansscreen_loan" )->caption : "-", account->balance, account->loan );

}

static void PayLoan ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	char ip [SIZE_VLOCATION_IP], number [16];
	sscanf ( player->accounts.get (0), "%23s %15s", ip, number );
	BankAccount *account = BankAccount::GetAccount ( ip, number );
	player->rating.ChangeCreditRating ( 100 );
	if ( !ShowScreen ( game->GetWorld ()->GetVLocation ( ip )->GetComputer (), SCREEN_LOANSSCREEN, number ) ) return;

	EclGetButton ( "loansscreen_loanset" )->SetCaption ( "3000" );
	Press ( "loansscreen_borrow" );
	TellLoan ( "borrowed", account );
	Press ( "loansscreen_repay" );
	TellLoan ( "repaid", account );
	Press ( "loansscreen_close" );

	player->ChangeBalance ( -2500, "Test" );
	ShowScreen ( game->GetWorld ()->GetVLocation ( ip )->GetComputer (), SCREEN_LOANSSCREEN, number );
	EclGetButton ( "loansscreen_loanset" )->SetCaption ( "2000" );
	Press ( "loansscreen_repay" );
	TellLoan ( "poor", account );
	Press ( "loansscreen_close" );
	TellLoan ( "after", account );

}

// How often the news of a destroyed computer contradicts what happened

static void ReadNews ()
{

	CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	Computer *comp = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE );
	int contradicts = 0, gaps = 0, lost = 0;
	for ( int i = 0; i < 200; ++i ) {
		bool const copy = i % 2 == 0;
		NewsGenerator::ComputerDestroyed ( comp, true, !copy );
		char const *story = uplink->GetNews ( 0 )->GetDetails ();
		if ( copy && strstr ( story, "lost for good" ) ) ++contradicts;
		if ( !copy && strstr ( story, "lost for good" ) ) ++lost;
		if ( strstr ( story, "\n\n\n" ) ) ++gaps;
	}
	printf ( "Driver: check news contradicts %d, gaps %d, %s\n", contradicts, gaps, lost ? "tells of the loss" : "never tells of the loss" );

}

// A loaded game has the hardware that was there before

static void TellHardware ()
{

	Gateway *gateway = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
	std::multiset <std::string> names;
	for ( size_t i = 0; i < gateway->hardware.size (); ++i ) names.insert ( gateway->hardware.get (i)->getName () );
	std::string text;
	for ( std::multiset <std::string>::iterator it = names.begin (); it != names.end (); ++it ) text += *it + "; ";
	printf ( "Driver: check hardware %s\n", text.c_str () );

}

static GatewayDef *DefWithCPUs ( bool several )
{

	for ( size_t i = 0; i < game->GetWorld ()->gatewaydefs.size (); ++i ) {
		GatewayDef *def = game->GetWorld ()->GetGatewayDef (i);
		if ( def && ( def->maxcpus > 1 ) == several ) return def;
	}
	return NULL;

}

// Two ways to lose hardware at the front of the list, then something new is bought

static void LoseHardware ( bool exchange )
{

	Gateway *gateway = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );

	if ( exchange ) {
		gateway->SetGateway ( DefWithCPUs ( true ) );
		gateway->GiveCPU ( "CPU ( 100 GHz )" );
		gateway->newgatewaydef = DefWithCPUs ( false );
		gateway->ExchangeGatewayComplete ();
	}
	else {
		std::string const first = gateway->hardware.get (0)->getName ();
		gateway->RemoveHardware ( first.c_str () );
		gateway->GiveHardware ( first.c_str () );
	}

	gateway->GiveHardware ( "Gateway Motion Sensor" );
	TellHardware ();

}

static bool Mails ( char const *subject )
{

	Player *player = game->GetWorld ()->GetPlayer ();
	for ( size_t i = 0; i < player->messages.size (); ++i )
		if ( strstr ( player->messages.get (i)->GetSubject (), subject ) ) return true;
	return false;

}

static void ReportLeader ()
{

	Computer *target = game->GetWorld ()->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( "Arunmor" ) );
	PlotGenerator *plot = &game->GetWorld ()->plotgenerator;
	bool done [2];

	// Somebody else used the virus long before the mission

	target->InfectWithRevelation ( 1.0 );
	target->DisinfectRevelation ();
	target->infectiondate.SetDate ( 0, 0, 0, 1, 4, 2010 );
	plot->playerloyalty = 1;
	plot->Run_Scene ( 4, 1 );
	plot->Run_Scene ( 4, 2 );

	for ( int i = 0; i < 2; ++i ) {
		if ( i ) {
			target->InfectWithRevelation ( 1.0 );
			target->DisinfectRevelation ();			// It runs again before the player reports
		}
		Message *report = new Message ();
		report->SetTo ( "internal@arunmor.net" );
		report->SetFrom ( "PLAYER" );
		report->SetSubject ( "Report" );
		report->SetBody ( "Help bring the CEO of a major company into custody" );
		game->GetWorld ()->plotgenerator.PlayerContactsARUNMOR ( report );
		done [i] = Mails ( "Congratulations" );
	}
	printf ( "Driver: check leader done %s before, %s after\n", done [0] ? "yes" : "no", done [1] ? "yes" : "no" );

}

Gateway *generateAuxiliaryGateway ( int TYPE, Agent *agent );

// A log that says the player came from this address

static AccessLog *SuspiciousLog ( Computer *comp, char const *fromip )
{

	AccessLog *log = new AccessLog ();
	log->SetProperties ( &game->GetWorld ()->date, fromip, "PLAYER", LOG_SUSPICIOUSANDNOTICED, LOG_TYPE_CONNECTIONOPENED );
	log->SetData2 ( "1" );
	comp->logbank.AddLog ( log );
	return log;

}

// The second gateway is destroyed while hardware and a new model for it are on their way

static void LoseGateway ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	generateAuxiliaryGateway ( 1, player );
	Gateway *second = player->gateways.get ( 1 );
	std::string ip = second->ip;

	Sale sale;
	sale.SetTitle ( "Water Cooling System" );
	InstallHardwareEvent hardware;
	int status = player->gateways.get ( 0 )->status;
	player->gateways.get ( 0 )->status = 0;
	second->status = status;
	hardware.SetHWSale ( &sale );
	second->status = 0;
	player->gateways.get ( 0 )->status = status;

	InstallHardwareEvent *delivery = new InstallHardwareEvent ( hardware );
	ChangeGatewayEvent *change = new ChangeGatewayEvent ();
	change->SetNewGateway ( game->GetWorld ()->GetGatewayDef ( (size_t) 2 ), 1 );
	Date later;
	later.SetDate ( &game->GetWorld ()->date );
	later.AdvanceDay ( 300 );
	delivery->SetRunDate ( &later );
	change->SetRunDate ( &later );
	game->GetWorld ()->scheduler.ScheduleEvent ( delivery );
	game->GetWorld ()->scheduler.ScheduleEvent ( change );

	Computer *target = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_PUBLICACCESSSERVER );
	SuspiciousLog ( target, second->ip );

	second->Nuke ( false );
	printf ( "Driver: check lost gateways %d, address %s\n", (int) player->gateways.size (),
			 game->GetWorld ()->locations.find ( ip.c_str (), NULL ) ? "left" : "gone" );
	fflush ( stdout );

	int balance = player->GetBalance ();
	delivery->Run ();
	change->Run ();
	printf ( "Driver: check delivery cancelled %s, refund %s\n", Mails ( "Gateway order cancelled" ) ? "yes" : "no", player->GetBalance () > balance ? "yes" : "no" );
	fflush ( stdout );

	LList <Computer *> *traced = target->logbank.TraceLog ( target->ip, NULL, 10, NULL, NULL );
	printf ( "Driver: check trail leads to %d\n", (int) traced->size () );
	delete traced;

}

// The computer of a person

static Computer *Home ( Computer *other = NULL, char *owner = NULL )
{

	DArray <Person *> *people = game->GetWorld ()->people.ConvertToDArray ();
	Computer *home = NULL;
	for ( size_t i = 0; i < people->size () && !home; ++i ) {
		if ( !people->valid (i) ) continue;
		VLocation *vl = game->GetWorld ()->GetVLocation ( people->get (i)->localhost );
		if ( !vl || !vl->GetComputer () || vl->GetComputer () == other ) continue;
		if ( strcmp ( NameGenerator::GeneratePersonalComputerName ( people->get (i)->name ), vl->GetComputer ()->name ) != 0 ) continue;
		home = vl->GetComputer ();
		if ( owner ) strcpy ( owner, people->get (i)->name );
	}
	delete people;
	return home;

}

static int Hunts ()
{

	CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	int count = 0;
	for ( size_t i = 0; i < uplink->missions.size (); ++i )
		if ( uplink->missions.get (i)->TYPE == MISSION_TRACEUSER ) ++count;
	return count;

}

// The same computer finds two logs of the player

static void HuntPlayer ()
{

	Computer *target = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE );
	target->SetTraceAction ( COMPUTER_TRACEACTION_LEGAL );
	int count = Hunts ();
	for ( int i = 0; i < 2; ++i ) {
		AccessLog *log = SuspiciousLog ( target, Home ()->ip );
		log->date.AdvanceHour ( 5 * i );
		ConsequenceGenerator::ComputerHacked ( target, log );
	}
	printf ( "Driver: check hunts %d more\n", Hunts () - count );

}

// ARC asks about the evidence twice

static void AskJury ()
{

	PlotGenerator *plot = &game->GetWorld ()->plotgenerator;
	Computer *bank = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_PUBLICBANKSERVER );
	Computer *other = Home ( Home ( NULL, plot->saveitforthejury_guytobeframed ) );
	strcpy ( plot->saveitforthejury_targetbankip, bank->ip );
	SuspiciousLog ( bank, other->ip );

	Player *player = game->GetWorld ()->GetPlayer ();
	for ( int i = 0; i < 2; ++i ) {
		plot->IsMissionComplete_SaveItForTheJury ();
		printf ( "Driver: check jury %s\n", player->messages.get ( player->messages.size () - 1 )->GetSubject () );
	}

}

static void TellTech ()
{

	World *world = game->GetWorld ();
	for ( int i = 0; i < 2; ++i ) {
		world->tech [0].techlevel = 6;
		world->tech [0].disabler = world->tech [0].bypasser = false;
		world->UpgradeSoftware ( 1, 6, i == 1, false );
		world->UpgradeSoftware ( 1, 6, i == 0, false );
		printf ( "Driver: check tech disabler %d, bypasser %d\n", world->tech [0].disabler, world->tech [0].bypasser );
	}

}

static void ChooseSide ()
{

	PlotGenerator *plot = &game->GetWorld ()->plotgenerator;
	plot->playerloyalty = 1;
	plot->act = 3;
	plot->scene = 2;
	plot->Run_Scene ( 2, 2 );
	printf ( "Driver: check act %d %d\n", plot->act, plot->scene );
	plot->Run_Scene ( 5, 6 );
	printf ( "Driver: check victory %s\n", Mails ( "Revelation has been destroyed" ) ? "yes" : "no" );

}

// Where the first side story is: the last mail, the money and what is planned

static void TellAside ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	EventScheduler *scheduler = &( game->GetWorld ()->scheduler );
	printf ( "Driver: check aside %s | %d |", player->messages.get ( player->messages.size () - 1 )->GetSubject (), player->GetBalance () );
	for ( int i = 0; i < scheduler->events.size (); ++i ) {
		if ( scheduler->events.get (i)->GetOBJECTID () != OID_RUNPLOTSCENEEVENT ) continue;
		RunPlotSceneEvent *event = (RunPlotSceneEvent *) scheduler->events.get (i);
		if ( event->plot == 1 && event->act == 1 && event->scene != 1 ) printf ( " %d", event->scene );
	}
	printf ( "\n" );

}

static void WriteToUplink ( char const *file )
{

	Message *mail = new Message ();
	mail->SetTo ( "internal@uplinkcorp.net" );
	mail->SetFrom ( "PLAYER" );
	mail->SetSubject ( "Hello" );
	mail->SetBody ( "Hello" );
	if ( strcmp ( file, "write" ) != 0 ) {
		Data *data = new Data ();
		data->SetTitle ( file );
		data->SetDetails ( 4, 1 );
		mail->AttachData ( data );
	}
	game->GetWorld ()->plotgenerator.PlayerContactsUPLINK ( mail );

}

static void RunDefrags ()
{

	for ( int i = 0; i < 2; ++i ) {
		game->GetInterface ()->GetTaskManager ()->RunSoftware ( "Defrag", 1.0 );
		char title [64];
		sprintf ( title, "defrag_title %d", SvbGetTaskWrapperAtIndex ( SvbNumTasks () - 1 )->pid );
		EclGetButton ( title )->MouseUp ();
	}

}

static char place [SIZE_VLOCATION_IP];

void BugCheck ( char const *bug )
{

	Player *player = game->GetWorld ()->GetPlayer ();

	if ( strcmp ( bug, "key" ) == 0 )				LoadRemoteKey ();
	else if ( strcmp ( bug, "keyloaded" ) == 0 )	printf ( "Driver: check key %s\n", player->agentid );
	else if ( strcmp ( bug, "spam" ) == 0 )			ReadSpam ();
	else if ( strcmp ( bug, "place" ) == 0 ) {

		// A place of the connection that goes away while its list is open

		strcpy ( place, WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_PUBLICACCESSSERVER )->ip );
		player->GetConnection ()->AddVLocation ( place );

	}
	else if ( strcmp ( bug, "raid" ) == 0 ) {

		// The gateway is gone two minutes before the raid

		SeizeGatewayEvent *raid = new SeizeGatewayEvent ();
		raid->SetGatewayID ( -77 );
		Date date;
		date.SetDate ( &game->GetWorld ()->date );
		date.AdvanceDay ( 300 );
		raid->SetRunDate ( &date );
		game->GetWorld ()->scheduler.ScheduleWarning ( raid, &date );
		raid->RunWarning ();
		printf ( "Driver: check raid nobody\n" );

	}
	else if ( strcmp ( bug, "losegateway" ) == 0 )	LoseGateway ();
	else if ( strcmp ( bug, "hunt" ) == 0 )			HuntPlayer ();
	else if ( strcmp ( bug, "jury" ) == 0 )			AskJury ();
	else if ( strcmp ( bug, "tech" ) == 0 )			TellTech ();
	else if ( strcmp ( bug, "side" ) == 0 )			ChooseSide ();
	else if ( strcmp ( bug, "exchange" ) == 0 )		LoseHardware ( true );
	else if ( strcmp ( bug, "remove" ) == 0 )		LoseHardware ( false );
	else if ( strcmp ( bug, "hardware" ) == 0 )		TellHardware ();
	else if ( strcmp ( bug, "files" ) == 0 )
		printf ( "Driver: check files %d\n", (int) player->gateways.get (0)->databank.NumDataFiles () );
	else if ( strcmp ( bug, "progress" ) == 0 ) {

		// How far the best trace of another agent is

		int best = 0;
		DArray <Person *> *people = game->GetWorld ()->people.ConvertToDArray ();
		for ( size_t i = 0; i < people->size (); ++i )
			if ( people->valid (i) && people->get (i) != player && people->get (i)->GetConnection ()->traceprogress > best )
				best = people->get (i)->GetConnection ()->traceprogress;
		delete people;
		printf ( "Driver: check progress %d\n", best );

	}
	else if ( strcmp ( bug, "mail" ) == 0 )			printf ( "Driver: check mail %d\n", (int) player->messages.size () );
	else if ( strcmp ( bug, "route" ) == 0 )		player->GetConnection ()->AddVLocation ( IP_INTERNIC );
	else if ( strcmp ( bug, "placegone" ) == 0 ) {

		// What the loss of a gateway does

		player->GetConnection ()->RemoveVLocation ( place );
		if ( player->HasLink ( place ) ) player->RemoveLink ( place );
		game->GetWorld ()->locations.erase ( place );

	}
	else if ( strcmp ( bug, "tasks" ) == 0 )		printf ( "Driver: check tasks %d, files %d\n", SvbNumTasks (), player->GetGateway ( GATEWAYSTATUS_FILES )->databank.NumDataFiles () );
	else if ( strcmp ( bug, "memory" ) == 0 )		player->GetGateway ( GATEWAYSTATUS_FILES )->databank.setSize ( 100 );
	else if ( strcmp ( bug, "defrags" ) == 0 )		RunDefrags ();
	else if ( strcmp ( bug, "closelast" ) == 0 ) {
		char close [64];
		sprintf ( close, "defrag_close %d", SvbGetTaskWrapperAtIndex ( SvbNumTasks () - 1 )->pid );
		EclGetButton ( close )->MouseUp ();
	}
	else if ( strcmp ( bug, "oldroute" ) == 0 ) {
		player->GetConnection ()->Reset ();
		player->GetConnection ()->AddVLocation ( place );
		player->SaveConnection ();
		player->GetConnection ()->RemoveVLocation ( place );
		if ( player->HasLink ( place ) ) player->RemoveLink ( place );
		game->GetWorld ()->locations.erase ( place );
		player->LoadConnection ();
	}
	else if ( strcmp ( bug, "connection" ) == 0 )	printf ( "Driver: check connection %d\n", (int) player->GetConnection ()->GetSize () );
	else if ( strcmp ( bug, "newlog" ) == 0 )		AddBlankLog ();
	else if ( strcmp ( bug, "logs" ) == 0 )			TellBlankLog ();
	else if ( strcmp ( bug, "receiver" ) == 0 )		CompareReceivers ();
	else if ( strcmp ( bug, "parts" ) == 0 ) {
		static char const *const PARTS [] = { "Microwave Receiver", "Tracking Dish", "q-Bit Receiver", "Phased Array", "Liquid Nitrogen Manager", "Ice Kami" };
		Gateway *gateway = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
		GatewayDef *roomy = NULL;
		for ( size_t i = 0; i < game->GetWorld ()->gatewaydefs.size (); ++i )
			if ( !roomy || game->GetWorld ()->gatewaydefs.get (i)->maxupgrades > roomy->maxupgrades ) roomy = game->GetWorld ()->gatewaydefs.get (i);
		gateway->ExchangeGateway ( roomy );
		gateway->ExchangeGatewayComplete ();
		for ( int i = 0; i < 6; ++i ) {
			if ( i < 3 ) gateway->GiveHardware ( PARTS [i] );
			printf ( "Driver: check part %s: %s\n", PARTS [i], GatewayInterface::PartPicture ( PARTS [i] ) );
		}
		game->GetInterface ()->GetLocalInterface ()->GetHUD ()->gw.Create ();
	}
	else if ( strcmp ( bug, "modem" ) == 0 ) {
		Gateway const *gateway = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
		printf ( "Driver: check modem %s, %d of %d\n", gateway->modemtype, (int) gateway->GetBandwidth (), (int) gateway->curgatewaydef->bandwidth );
	}
	else if ( strcmp ( bug, "gateways" ) == 0 )		ScrollGateways ();
	else if ( strcmp ( bug, "debt" ) == 0 )			BuyInDebt ();
	else if ( strcmp ( bug, "loan" ) == 0 )			PayLoan ();
	else if ( strcmp ( bug, "rich" ) == 0 )			player->ChangeBalance ( 500000, "Test" );
	else if ( strcmp ( bug, "news" ) == 0 )			ReadNews ();
	else if ( strcmp ( bug, "leader" ) == 0 )		ReportLeader ();
	else if ( strcmp ( bug, "aside" ) == 0 )		TellAside ();
	else if ( strcmp ( bug, "write" ) == 0 )		WriteToUplink ( bug );
	else if ( strncmp ( bug, "nagi", 4 ) == 0 )		WriteToUplink ( bug );
	else if ( strcmp ( bug, "defeat" ) == 0 ) {
		game->GetWorld ()->plotgenerator.revelation_releasefailed = true;
		game->GameOver ( "Test" );
	}
	else											printf ( "Driver: check bug %s is unknown\n", bug );

}

#endif
