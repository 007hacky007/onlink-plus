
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
#include "world/generator/missiongenerator.h"
#include "world/generator/newsgenerator.h"
#include "world/generator/numbergenerator.h"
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

void WorldCheck ( char const *what, char const *step )
{

	if ( strcmp ( what, "busy" ) == 0 )				Busy ( atoi ( step ) );
	else if ( strcmp ( what, "save" ) == 0 )		for ( int i = 0; i < atoi ( step ); ++i ) { game->GetWorld ()->Dirty (); SaveNow (); }
	else											printf ( "Driver: check world %s %s is unknown\n", what, step );

}

#endif
