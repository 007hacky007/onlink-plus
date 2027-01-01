
#include "stdafx.h"

#include <stdio.h>
#include <sys/stat.h>

#include <sstream>
#include <string>

#include "eclipse.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"
#include "app/version.h"

#include "game/diary.h"
#include "game/game.h"

#include "world/connection.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/world.h"
#include "world/company/company.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/generator/relations.h"

#include "mmgr.h"


static int const COPY_DAYS = 7;

std::string Diary::folder;
std::string Diary::agent;

static double started = 0, entered = 0;						// Milliseconds of real time
static Date today, nextcopy;


static Player *Me ()
{

	return game->GetWorld ()->GetPlayer ();

}

static std::string Stamp ( Date const *date, bool time )
{

	char text [32];
	if ( time ) UplinkSnprintf ( text, sizeof ( text ), "%04d-%02d-%02d %02d:%02d:%02d", date->GetYear (), date->GetMonth (), date->GetDay (),
								 date->GetHour (), date->GetMinute (), date->GetSecond () );
	else UplinkSnprintf ( text, sizeof ( text ), "%04d-%02d-%02d", date->GetYear (), date->GetMonth (), date->GetDay () );
	return text;

}

static bool IsFile ( std::string const &name )
{

	struct stat about;
	return stat ( name.c_str (), &about ) == 0;

}

// ============================================================================


void Diary::Start ( bool newagent )
{

	folder = std::string ( app->GetApplicationSupportPath () ) + "diary";
	struct stat about;
	if ( stat ( folder.c_str (), &about ) != 0 || !( about.st_mode & S_IFDIR ) ) {
		folder = "";
		return;
	}

	agent = Me ()->handle;
	started = EclGetAccurateTime ();
	today.SetDate ( &(game->GetWorld ()->date) );
	nextcopy.SetDate ( &today );

	std::ostringstream text;
	text << Reconnected::Version::Name () << ( newagent ? ", new agent" : "" ) << ", " << Rating::GetUplinkRatingString ( Me ()->rating.uplinkrating )
		 << ", " << Me ()->GetBalance () << "c, " << Me ()->missions.size () << " jobs open";
	Write ( "start", text.str () );

}

void Diary::Stop ()
{

	if ( On () && game && game->GetWorld () ) Write ( "end", "Left the game" );
	folder = "";

}

void Diary::Write ( char const *kind, std::string const &text )
{

	if ( !On () || !game || !game->GetWorld () ) return;

	FILE *file = fopen ( ( folder + "/" + agent + ".txt" ).c_str (), "a" );
	if ( !file ) return;

	std::string line = text;
	for ( size_t i = 0; i < line.size (); ++i )
		if ( line [i] == '\n' || line [i] == '\r' ) line [i] = ' ';

	fprintf ( file, "%s | %4d min | %-10s | %s\n", Stamp ( &(game->GetWorld ()->date), true ).c_str (),
			  (int) ( ( EclGetAccurateTime () - started ) / 60000 ), kind, line.c_str () );
	fclose ( file );

}

void Diary::Taken ( Mission const *mission )
{

	if ( !On () ) return;

	std::ostringstream text;
	text << mission->description << ": " << mission->payment << "c "
		 << ( mission->paymentmethod == MISSIONPAYMENT_AFTERCOMPLETION ? "after completion" : mission->paymentmethod == MISSIONPAYMENT_HALFATSTART ? "half at start" : "at start" )
		 << ", difficulty " << mission->difficulty << ", for " << mission->employer;
	if ( mission->GetDueDate () ) text << ", due " << Stamp ( mission->GetDueDate (), false );
	if ( mission->bonus ) text << ", bonus " << mission->bonus << "%";
	if ( mission->race == Mission::RACE_RUNNING ) text << ", race";
	Write ( "job taken", text.str () );

}

void Diary::Money ( int amount, char const *reason )
{

	if ( !On () ) return;

	std::ostringstream text;
	text << amount << "c " << ( reason && reason [0] ? reason : "without a reason" ) << ", balance " << Me ()->GetBalance () << "c";
	Write ( "money", text.str () );

}

void Diary::Opinion ( Company const *company, int amount )
{

	if ( !On () ) return;

	std::ostringstream text;
	text << company->name << ( amount > 0 ? " +" : " " ) << amount << " = " << company->opinion;
	Write ( "opinion", text.str () );

}

void Diary::VisitBegins ()
{

	entered = EclGetAccurateTime ();

}

void Diary::VisitEnds ( Connection const *connection )
{

	if ( !On () || !connection->GetTarget () || connection->GetSize () < 2 ) return;

	VLocation *vl = game->GetWorld ()->GetVLocation ( connection->GetTarget () );
	Computer *comp = vl ? vl->GetComputer () : NULL;

	std::ostringstream text;
	text << ( comp ? comp->name : connection->GetTarget () ) << ", " << connection->GetSize () - 2 << " hops, "
		 << (int) ( ( EclGetAccurateTime () - entered ) / 1000 ) << " s, ";
	if ( connection->TraceInProgress () ) text << "trace " << 100 * connection->traceprogress / ( connection->TraceSize () - 1 ) << "%";
	else text << "no trace";
	Write ( "visit", text.str () );

}

void Diary::Day ()
{

	int friends = 0, enemies = 0;
	DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i ) {
		if ( !all->valid (i) || !Relations::Ordinary ( all->get (i) ) ) continue;
		int const level = Relations::Level ( all->get (i) );
		if ( level > Relations::NEUTRAL ) ++friends;
		if ( level < Relations::NEUTRAL ) ++enemies;
	}
	delete all;

	std::ostringstream text;
	text << Me ()->GetBalance () << "c, " << Rating::GetUplinkRatingString ( Me ()->rating.uplinkrating ) << " " << Me ()->rating.uplinkscore
		 << ", " << Rating::GetNeuromancerRatingString ( Me ()->rating.neuromancerrating ) << " " << Me ()->rating.neuromancerscore
		 << ", " << Me ()->missions.size () << " jobs open, " << friends << " friends, " << enemies << " enemies";
	Write ( "day", text.str () );

}

void Diary::Copy ()
{

	Date *now = &(game->GetWorld ()->date);

	// Not when an earlier session has made one in this week

	Date before;
	before.SetDate ( now );
	for ( int i = 0; i < COPY_DAYS; ++i ) {
		if ( IsFile ( folder + "/" + agent + "-" + Stamp ( &before, false ) + ".db" ) ) {
			before.AdvanceDay ( COPY_DAYS );
			nextcopy.SetDate ( &before );
			return;
		}
		before.AdvanceDay ( -1 );
	}

	app->sync.copyFile ( app->savegameid, ( folder + "/" + agent + "-" + Stamp ( now, false ) + ".db" ).c_str () );
	nextcopy.SetDate ( now );
	nextcopy.AdvanceDay ( COPY_DAYS );
	Write ( "copy", agent + "-" + Stamp ( now, false ) + ".db" );

}

void Diary::Update ()
{

	if ( !On () ) return;

	Date *now = &(game->GetWorld ()->date);
	if ( now->GetDay () != today.GetDay () || now->GetMonth () != today.GetMonth () || now->GetYear () != today.GetYear () ) {
		today.SetDate ( now );
		Day ();
	}
	if ( !now->Before ( &nextcopy ) ) Copy ();

}
