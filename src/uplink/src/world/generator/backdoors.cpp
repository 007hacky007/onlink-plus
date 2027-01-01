#include "stdafx.h"

#include <stdio.h>
#include <string.h>

#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"

#include "lib/synchronizer/dataformat.h"

#include "world/world.h"
#include "world/connection.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/logbank.h"
#include "world/computer/recordbank.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/generator/backdoors.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/recordgenerator.h"

#include "mmgr.h"


// Accounts that nobody wonders about, at first

static char const *const ACCOUNTS [] = { "sysmaint", "backup", "printer", "svcupdate", "guest01", "monitoring" };
static int const NUM_ACCOUNTS = sizeof ( ACCOUNTS ) / sizeof ( ACCOUNTS [0] );


static Computer *GetComputer ( char const *ip )
{

	VLocation *vl = game->GetWorld ()->GetVLocation ( ip );
	return vl ? vl->GetComputer () : NULL;

}

static std::string LogText ( std::string const &name )
{

	return "Account [" + name + "] created (level 1)";

}

bool Backdoors::Possible ( Computer *comp )
{

	UplinkAssert ( comp );

	if ( comp->TYPE & ( COMPUTER_TYPE_LOCALMACHINE | COMPUTER_TYPE_LAN ) ) return false;
	if ( strcmp ( comp->companyname, "PLAYER" ) == 0 || strcmp ( comp->companyname, "Uplink" ) == 0 ) return false;

	for ( size_t i = 0; i < comp->screens.size (); ++i )
		if ( comp->screens.valid (i) && comp->screens.get (i)->GetOBJECTID () == OID_USERIDSCREEN ) return true;

	return false;

}

bool Backdoors::Has ( char const *ip ) const
{

	for ( size_t i = 0; i < entries.size (); ++i )
		if ( entries [i].ip == ip ) return true;

	return false;

}

size_t Backdoors::Count () const
{

	return entries.size ();

}

bool Backdoors::Get ( size_t index, std::string &ip, Date &since ) const
{

	if ( index >= entries.size () ) return false;
	ip = entries [index].ip;
	since.SetDate ( &(entries [index].since) );
	return true;

}

void Backdoors::Install ( Computer *comp, float version )
{

	UplinkAssert ( comp );
	if ( Has ( comp->ip ) ) return;

	Player *player = game->GetWorld ()->GetPlayer ();

	// A name that the computer does not have yet

	Entry entry;
	entry.ip = comp->ip;
	int first = NumberGenerator::RandomNumber ( NUM_ACCOUNTS );
	for ( int i = 0; i < NUM_ACCOUNTS; ++i ) {
		entry.name = ACCOUNTS [( first + i ) % NUM_ACCOUNTS];
		if ( !comp->recordbank.GetRecordFromName ( entry.name.c_str () ) ) break;
	}

	LogInRecord *login = new LogInRecord ();
	login->setName ( entry.name.c_str () );
	login->setPassword ( NameGenerator::GeneratePassword () );
	login->setSecurity ( 1 );
	comp->recordbank.AddRecord ( login );
	player->GiveOrRemoveCode ( comp->ip, login->getName (), login->getPassword () );

	AccessLog *log = new AccessLog ();
	log->SetProperties ( &(game->GetWorld ()->date), player->GetConnection ()->GetGhost (), "PLAYER" );
	log->SetData1 ( LogText ( entry.name ).c_str () );

	char route [16];										// As on the logs of the connection, so that it can be followed
	UplinkSnprintf ( route, sizeof ( route ), "%d", player->GetConnection ()->bounceid );
	log->SetData2 ( route );
	comp->logbank.AddLog ( log );

	// 3 to 7 days, 6 to 14, or 12 to 28

	int const shortest = version >= 3.0f ? 12 : version >= 2.0f ? 6 : 3;
	entry.visit = player->GetConnection ()->bounceid;
	entry.since.SetDate ( &(game->GetWorld ()->date) );
	entry.found.SetDate ( &(game->GetWorld ()->date) );
	entry.found.AdvanceHour ( 24 * shortest + NumberGenerator::RandomNumber ( 24 * ( shortest + shortest / 3 ) ) );

	{
		CrissCross::System::MutexHolder lock ( &m );
		entries.push_back ( entry );
	}
	game->GetWorld ()->plotgenerator.Dirty ();

}

void Backdoors::Noticed ( char const *ip, unsigned long visit )
{

	for ( size_t i = 0; i < entries.size (); ++i ) {

		if ( entries [i].ip != ip || visit <= entries [i].visit ) continue;

		// Half of the days that are left

		Date now;
		now.SetDate ( &(game->GetWorld ()->date) );
		int days = 0;
		while ( days < 60 && entries [i].found.After ( &now ) ) {
			now.AdvanceDay ( 1 );
			++days;
		}
		{
			CrissCross::System::MutexHolder lock ( &m );
			entries [i].found.AdvanceDay ( -( days / 2 ) );
		}
		game->GetWorld ()->plotgenerator.Dirty ();

	}

}

void Backdoors::Find ( Entry const &entry )
{

	Computer *comp = GetComputer ( entry.ip.c_str () );
	if ( !comp || !comp->recordbank.GetRecordFromName ( entry.name.c_str () ) ) return;

	comp->recordbank.RemoveRecord ( entry.name.c_str () );

	// Who made it?  Without a log nobody knows

	std::string const text = LogText ( entry.name );

	for ( size_t i = 0; i < comp->logbank.logs.size (); ++i ) {
		if ( comp->logbank.logs.valid (i) ) {
			AccessLog *log = comp->logbank.logs.get (i);
			if ( log && log->data1 && text == log->data1 && log->SUSPICIOUS == LOG_NOTSUSPICIOUS )
				log->SetSuspicious ( LOG_SUSPICIOUS );
		}
	}

}

void Backdoors::Forget ( char const *ip )
{

	CrissCross::System::MutexHolder lock ( &m );
	for ( size_t i = entries.size (); i-- > 0; ) if ( entries [i].ip == ip ) entries.erase ( entries.begin () + i );

}

void Backdoors::Update ()
{

	Player *player = game->GetWorld ()->GetPlayer ();

	for ( size_t i = 0; i < entries.size (); ++i ) {

		if ( !game->GetWorld ()->date.After ( &entries [i].found ) ) continue;

		// Not while the player is inside

		if ( player->IsConnected () && entries [i].ip == player->GetConnection ()->GetTarget () ) continue;

		Entry const entry = entries [i];
		{
			CrissCross::System::MutexHolder lock ( &m );
			entries.erase ( entries.begin () + i );
		}
		--i;
		Find ( entry );
		game->GetWorld ()->plotgenerator.Dirty ();

	}

}

void Backdoors::Hurry ()
{

	for ( size_t i = 0; i < entries.size (); ++i ) {
		entries [i].found.SetDate ( &(game->GetWorld ()->date) );
		entries [i].found.AdvanceMinute ( -1 );
	}

}

// One text for all: address;account;date found;date installed|

void Backdoors::Load ( DataFormat *data )
{

	entries.clear ();

	char const *text = data->getData ( "backdoors" );
	std::string rest = text ? text : "";

	while ( !rest.empty () ) {

		size_t end = rest.find ( '|' );
		std::string part = rest.substr ( 0, end );
		rest = end == std::string::npos ? "" : rest.substr ( end + 1 );

		size_t name = part.find ( ';' );
		size_t date = name == std::string::npos ? name : part.find ( ';', name + 1 );
		if ( date == std::string::npos ) continue;

		Entry entry;
		entry.ip = part.substr ( 0, name );
		entry.name = part.substr ( name + 1, date - name - 1 );
		size_t const since = part.find ( ';', date + 1 );
		entry.found.SetDate ( part.substr ( date + 1, since == std::string::npos ? since : since - date - 1 ).c_str () );
		if ( since == std::string::npos )	entry.since.SetDate ( &(game->GetWorld ()->date) );
		else								entry.since.SetDate ( part.substr ( since + 1 ).c_str () );
		size_t const visit = since == std::string::npos ? since : part.find ( ';', since + 1 );
		entry.visit = visit == std::string::npos ? 0 : strtoul ( part.c_str () + visit + 1, NULL, 10 );
		entries.push_back ( entry );

	}

}

void Backdoors::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );
	std::string text;
	for ( size_t i = 0; i < entries.size (); ++i ) {
		char number [32];
		UplinkSnprintf ( number, sizeof ( number ), ";%lu|", entries [i].visit );
		text += entries [i].ip + ";" + entries [i].name + ";" + entries [i].found.GetSaveString () + ";" + entries [i].since.GetSaveString () + number;
	}

	data->insert ( "backdoors", text.c_str (), DataFormat::TYPE_STRING );

}
