
/*

  Job check

	Plays the new jobs and their tools in a test build, and tells about
	the people in the databases.  Builds for players leave it out

  */

#ifndef MOD_PORT

#include <stdio.h>
#include <string.h>

#include <map>
#include <set>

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
#include "interface/taskmanager/tokencloner.h"
#undef protected

#include "world/world.h"
#include "world/connection.h"
#include "world/person.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/computerscreen/tokenscreen.h"
#include "world/computer/recordbank.h"
#include "world/computer/securitysystem.h"
#include "world/generator/freight.h"
#include "world/generator/medical.h"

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


void JobCheck ( char const *what, char const *step )
{

	if ( strcmp ( what, "faces" ) == 0 )			Faces ();
	else if ( strcmp ( what, "token" ) == 0 )		Token ( step );
	else if ( strcmp ( what, "freight" ) == 0 )		FreightCheck ( step );
	else											printf ( "Driver: check new %s %s is unknown\n", what, step );

}

#endif
