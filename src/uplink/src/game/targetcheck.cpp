/*

  Target check

	Lets companies and their agents act against the player in a test build,
	and tells what comes of it.  Builds for players leave it out

  */

#ifndef MOD_PORT

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <crisscross/mutex.h>

#include "app/uplinkobject.h"
#include "world/person.h"

#define protected public
#include "world/world.h"
#include "world/generator/affairs.h"
#include "world/generator/trail.h"
#include "world/generator/outside.h"
#include "world/generator/framing.h"
#include "world/generator/breakin.h"
#include "world/generator/doubles.h"
#include "world/generator/traps.h"
#include "world/generator/alerts.h"
#include "world/computer/computerscreen/bbsscreen.h"
#include "world/generator/rival.h"
#include "world/scheduler/notificationevent.h"
#include "interface/remoteinterface/contactscreen_interface.h"
#include "interface/remoteinterface/fileserverscreen_interface.h"
#include "world/generator/surprises.h"
#include "interface/taskmanager/traceroute.h"
#include "interface/taskmanager/tracetracker.h"
#include "world/generator/recordgenerator.h"
#include "world/generator/consequencegenerator.h"
#include "interface/taskmanager/mimic.h"
#include "interface/taskmanager/recordmonitor.h"
#include "interface/taskmanager/decoymaker.h"
#include "interface/localinterface/pccontrol_interface.h"
#include "interface/localinterface/terminal_interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/hud_interface.h"
#include "world/company/sale.h"
#include "interface/remoteinterface/swsalesscreen_interface.h"
#include "world/generator/plotgenerator.h"
#undef protected

#include "app/opengl_interface.h"
#include "game/checktools.h"


static Affairs &TheAffairs ()
{

	return game->GetWorld ()->plotgenerator.affairs;

}

static char const *PhaseName ()
{

	static char const *const names [] = { "nothing", "warned", "running", "quiet" };
	return names [TheAffairs ().Phase ()];

}

static void Dismiss ()												// All jobs of the player, and what runs against them
{

	while ( Me ()->missions.size () > 0 ) Drop ();
	TheAffairs ().CallOff ();
	TheAffairs ().Clear ();

}

static void NewDay ()												// Only what companies, the rival, the affairs and the thieves do
{

	World *world = game->GetWorld ();
	world->date.AdvanceDay ( 1 );
	world->plotgenerator.relations.Update ();
	world->plotgenerator.rival.Update ();
	world->plotgenerator.affairs.Update ();
	world->plotgenerator.framing.Update ();
	world->plotgenerator.breakin.Update ();							// Else a thief stays for ever, or a trap in the list
	world->plotgenerator.traps.Update ();
	world->plotgenerator.doubles.Update ();

}

static void Ready ( int rating )									// Nobody thinks anything, the rival is there, and the last time is long ago
{

	Dismiss ();
	if ( game->GetWorld ()->plotgenerator.act >= 4 ) game->GetWorld ()->plotgenerator.act = 0;	// The checks jump over years, and the main story goes on by the calendar
	Me ()->rating.SetUplinkRating ( rating );
	TheAffairs ().Explain ();
	game->GetWorld ()->date.AdvanceDay ( 20 );
	Forget ();
	if ( TheRival ().State () == Rival::NONE ) TheRival ().Update ();
	TheRival ().Change ( -TheRival ().Points () );

}

static int LastSubject ( char const *subject )						// Index of the newest mail with it, or -1
{

	for ( size_t i = Me ()->messages.size (); i-- > 0; )
		if ( strcmp ( Me ()->messages.get (i)->GetSubject (), subject ) == 0 ) return (int) i;
	return -1;

}

static int CountSubject ( char const *subject )
{

	int count = 0;
	for ( size_t i = 0; i < Me ()->messages.size (); ++i ) if ( strcmp ( Me ()->messages.get (i)->GetSubject (), subject ) == 0 ) ++count;
	return count;

}

static Mission *StoryMission ()
{

	Mission *mission = TestMission ( Companies () [0], MISSION_STEALFILE );
	mission->SetEmployer ( "ARC" );
	Me ()->GiveMission ( mission, 60 );
	return mission;

}

// ============================================================================
// The guard

struct Lives { int affairs, overlap, quiet, gaps, days, twice, wrong, kinds [Affairs::NUM_KINDS]; };

static Lives Rehearse ( bool enemies, int careers )					// So many agents for 200 days each, nothing really happens
{

	World *world = game->GetWorld ();
	Affairs &affairs = TheAffairs ();
	Ready ( 8 );
	std::vector <Company *> const companies = Companies ();
	if ( enemies ) {
		for ( int i = 0; i < 3; ++i ) companies [i * 5]->SetOpinion ( -80 );
		TheRival ().Change ( -200 );
	}
	else for ( int i = 0; i < 2; ++i ) companies [i * 5]->SetOpinion ( 40 );

	Lives lives;
	memset ( &lives, 0, sizeof ( lives ) );
	lives.quiet = 1000;
	affairs.rehearsal = true;
	Date start;
	start.SetDate ( &(world->date) );

	for ( int career = 0; career < careers; ++career ) {

		world->date.SetDate ( &start );
		affairs.Clear ();
		int warned = -1, ended = -1, kind = -1;
		bool active = false;
		for ( int day = 0; day < 200; ++day ) {

			world->date.AdvanceDay ( 1 );
			affairs.Update ();
			if ( affairs.Active () && !active ) {
				++lives.affairs;
				++lives.kinds [affairs.Kind ()];
				if ( affairs.Kind () == kind ) ++lives.twice;
				if ( !affairs.By ().empty () && !Relations::Ordinary ( Named ( affairs.By () ) ) ) ++lives.wrong;
				if ( ended != -1 ) lives.quiet = std::min ( lives.quiet, day - ended );
				if ( warned != -1 ) {
					++lives.gaps;
					lives.days += day - warned;
				}
				warned = day;
				kind = affairs.Kind ();
			}
			if ( !affairs.Active () && active ) ended = day;
			active = affairs.Active ();
			if ( active && affairs.Begin ( day % Affairs::NUM_KINDS, companies [0]->name ) ) ++lives.overlap;

		}

	}

	world->date.SetDate ( &start );
	affairs.Clear ();
	affairs.rehearsal = false;
	return lives;

}

static std::string Kinds ( Lives const &lives )
{

	std::ostringstream text;
	for ( int i = 0; i < Affairs::NUM_KINDS; ++i ) text << ( i ? " " : "" ) << lives.kinds [i];
	return text.str ();

}

static void Give ( char const *title, int TYPE )
{

	Data *file = Program ( title, 1 );
	file->SetDetails ( DATATYPE_PROGRAM, 1, 0, 0, 0, 1.0f, TYPE );
	Me ()->GetGateway ( GATEWAYSTATUS_FILES )->databank.insert ( file );

}

static char const *const TOOLS [] = { "Password_Breaker", "Proxy_Bypass", "VDPIN_Cracker", "Log_Deleter" };

static void Equip ()
{

	for ( int i = 0; i < 4; ++i ) if ( !Prototypes::Owned ( TOOLS [i] ) ) Give ( TOOLS [i], SOFTWARETYPE_CRACKERS );
	Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->GiveSYSUpgrade ( SYSUPGRADE_VDPINVIEW );

}

static void AffairsWait ( std::string const &why )
{

	World *world = game->GetWorld ();
	Company *company = Companies () [0];
	Ready ( 8 );
	company->SetOpinion ( -80 );
	if ( why == "tools" ) Equip ();
	TheAffairs ().Begin ( why == "tools" ? Affairs::FRAMING : Affairs::BLACKLIST, company->name );
	if ( why == "tools" ) DeleteFile ( Me ()->GetGateway ( GATEWAYSTATUS_FILES ), "VDPIN_Cracker" );

	bool warned = true;
	Mission *mission = Accept ();
	for ( int day = 0; day < 10; ++day ) {
		if ( why == "race" ) mission->SetRace ( Mission::RACE_RUNNING );
		if ( why == "due" ) {
			Date soon;
			soon.SetDate ( &(world->date) );
			soon.AdvanceHour ( 70 );
			mission->SetDueDate ( &soon );
		}
		world->date.AdvanceDay ( 1 );
		TheAffairs ().Update ();
		warned = warned && TheAffairs ().Phase () == Affairs::WARNED;
	}
	Drop ();
	if ( why == "tools" ) Equip ();
	world->date.AdvanceDay ( 1 );
	TheAffairs ().Update ();
	printf ( "Driver: check affairs wait-%s %s, then %s\n", why.c_str (), warned ? "warned" : "not warned", PhaseName () );

}

static void AffairsStory ( std::string const &when )
{

	World *world = game->GetWorld ();
	PlotGenerator &plot = world->plotgenerator;
	std::vector <Company *> const companies = Companies ();
	Company *company = companies [0];
	Ready ( 8 );

	if ( when == "none" || when == "act4" ) {						// 200 days with it, 200 without
		int const act = plot.act;
		if ( when == "none" ) StoryMission ();
		else plot.act = 4;
		int begun [2] = { 0, 0 };
		for ( int day = 0; day < 400; ++day ) {
			if ( day == 200 ) {
				if ( when == "none" ) Drop ();
				else plot.act = act;
			}
			for ( int i = 0; i < 3; ++i ) companies [i]->SetOpinion ( -80 );
			bool const before = TheAffairs ().Active ();
			NewDay ();
			if ( TheAffairs ().Active () && !before ) ++begun [day / 200];
		}
		printf ( "Driver: check affairs story-%s %d then %d\n", when.c_str (), begun [0], begun [1] );
		return;
	}

	company->SetOpinion ( -80 );
	Mission *other = Accept ( MISSION_CHANGEDATA );
	std::string const opinions = Opinions ( company );
	int const balance = Me ()->GetBalance ();
	size_t const messages = Me ()->missions.size ();
	TheAffairs ().Begin ( when == "bounty" ? Affairs::BOUNTY : Affairs::BLACKLIST, company->name );
	if ( when != "warned" ) {
		world->date.AdvanceDay ( 1 );
		TheAffairs ().Update ();
	}
	Mission *raced = when == "bounty" ? Accept () : NULL;
	bool const race = !raced || raced->race == Mission::RACE_RUNNING;
	bool const lists = when != "running" || plot.relations.Blacklists ().size () == 1;
	StoryMission ();
	TheAffairs ().Update ();
	Drop ();
	bool same = race && lists && opinions == Opinions ( company ) && balance == Me ()->GetBalance ();
	if ( raced ) same = same && HoursLeft ( raced ) - HoursLeft ( other ) == ( when == "warned" ? 0 : 24 );
	if ( raced ) Drop ();
	same = same && Me ()->missions.size () == messages;
	printf ( "Driver: check affairs story-%s %s, %s, %d lists, %d races\n", when.c_str (), PhaseName (), same ? "all as before" : "something has changed",
			 (int) plot.relations.Blacklists ().size (), (int) TheRival ().Racing () + TheRival ().Forcing () );

}

static void AffairsCheck ( char const *step )
{

	World *world = game->GetWorld ();
	Affairs &affairs = TheAffairs ();
	Relations &relations = world->plotgenerator.relations;
	std::vector <Company *> const companies = Companies ();
	Company *company = companies [0];

	if ( strncmp ( step, "careers:", 8 ) == 0 ) {
		Lives const lives = Rehearse ( atoi ( step + 8 ) != 0, 1000 );
		printf ( "Driver: check affairs careers %d;%d;%d;%.1f;%d;%d;%s\n", lives.affairs, lives.overlap, lives.quiet, (double) lives.days / std::max ( lives.gaps, 1 ), lives.twice, lives.wrong, Kinds ( lives ).c_str () );
	}
	else if ( strncmp ( step, "wait-", 5 ) == 0 )	AffairsWait ( step + 5 );
	else if ( strncmp ( step, "story-", 6 ) == 0 )	AffairsStory ( step + 6 );
	else if ( strcmp ( step, "jobs" ) == 0 ) {
		for ( int during = 1; during >= 0; --during ) {
			Ready ( 8 );
			company->SetOpinion ( -80 );
			if ( during ) affairs.Begin ( Affairs::BLACKLIST, company->name );
			int none = 0, races = 0;
			for ( int i = 0; i < ( during ? 60 : 200 ); ++i ) {
				Mission const *mission = Accept ();
				if ( mission->surprise == SURPRISE_NONE ) ++none;
				if ( mission->race != Mission::RACE_NONE ) ++races;
				Drop ();
			}
			printf ( "Driver: check affairs jobs %d without a surprise, %d races\n", none, races );
		}
	}
	else if ( strcmp ( step, "open" ) == 0 ) {						// The rival has offered a bet, and nobody has answered
		Ready ( 8 );
		company->SetOpinion ( -80 );
		Mission *mission = Accept ();
		TheRival ().Offer ( mission );
		affairs.Begin ( Affairs::BLACKLIST, company->name );
		printf ( "Driver: check affairs open %s\n", mission->race == Mission::RACE_NEVER ? "never" : "still open" );
	}
	else if ( strcmp ( step, "speed" ) == 0 ) {
		int after [2];
		for ( int i = 0; i < 2; ++i ) {
			Ready ( 8 );
			company->SetOpinion ( -80 );
			game->SetGameSpeed ( i ? GAMESPEED_PAUSED : GAMESPEED_MEGAFAST );
			affairs.Begin ( Affairs::BLACKLIST, company->name );
			after [i] = game->GameSpeed ();
		}
		game->SetGameSpeed ( GAMESPEED_NORMAL );
		printf ( "Driver: check affairs speed %d then %d, paused stays %d\n", GAMESPEED_MEGAFAST, after [0], after [1] );
	}
	else if ( strcmp ( step, "gone" ) == 0 ) {
		for ( int i = 0; i < 2; ++i ) {
			Company *one = companies [i * 7 + 20];
			Ready ( 8 );
			one->SetOpinion ( -80 );
			affairs.Begin ( Affairs::BLACKLIST, one->name );
			if ( i ) NewDay ();
			std::string const before = PhaseName ();
			world->companies.erase ( one->name );
			affairs.Update ();
			relations.Update ();
			printf ( "Driver: check affairs gone %s: %s\n", before.c_str (), PhaseName () );
			world->companies.insert ( one->name, one );				// The game itself never removes one, and draws from their computers
		}
	}
	else if ( strcmp ( step, "bounty" ) == 0 ) {
		Ready ( 8 );
		company->SetOpinion ( -80 );
		world->date.AdvanceDay ( 20 );								// Since the last race that nobody could refuse
		affairs.Begin ( Affairs::BOUNTY, company->name );
		world->date.AdvanceDay ( 1 );
		affairs.Update ();
		for ( int i = 0; i < 19; ++i ) { world->date.AdvanceDay ( 1 ); affairs.Update (); }
		std::string const early = PhaseName ();
		for ( int i = 0; i < 2; ++i ) { world->date.AdvanceDay ( 1 ); affairs.Update (); }
		printf ( "Driver: check affairs bounty 19 days: %s, 21 days: %s, %s\n", early.c_str (), PhaseName (), TheRival ().Forcing () ? "still forced" : "not forced any more" );
	}
	else if ( strcmp ( step, "letters" ) == 0 ) {
		for ( int i = 0; i < 2; ++i ) {
			Ready ( 8 );
			world->date.AdvanceDay ( 20 );
			company->SetOpinion ( -80 );
			int const before = CountSubject ( "We know who you are" );
			affairs.Begin ( i ? Affairs::BOUNTY : Affairs::BLACKLIST, company->name );
			int const last = LastSubject ( "We know who you are" );
			printf ( "Driver: check affairs letter %s;%d;%s;%s\n", PhaseName (), CountSubject ( "We know who you are" ) - before, last < 0 ? "none" : Me ()->messages.get ( last )->GetSubject (),
					 last < 0 ? "" : OneLine ( Me ()->messages.get ( last )->GetBody () ).c_str () );
		}
	}
	else if ( strcmp ( step, "strikes" ) == 0 ) {					// 240 days with four hostile companies
		Ready ( 8 );
		std::map <std::string, Date> last;
		Date latest;
		int count = 0, together = 0, nearest = 1000, own = 1000;
		for ( int day = 0; day < 240; ++day ) {
			for ( int i = 0; i < 4; ++i ) companies [i]->SetOpinion ( -80 );
			NewDay ();
			if ( relations.Blacklists ().size () + TheRival ().Forcing () + TheRival ().Racing () > 1 ) ++together;
			std::map <std::string, Date> const &struck = relations.Strikes ();
			for ( std::map <std::string, Date>::const_iterator i = struck.begin (); i != struck.end (); ++i ) {
				Date when = i->second;
				if ( last.count ( i->first ) && !when.After ( &last [i->first] ) ) continue;
				if ( last.count ( i->first ) ) own = std::min ( own, when.DaysSince ( last [i->first] ) );
				if ( count ) nearest = std::min ( nearest, when.DaysSince ( latest ) );
				last [i->first] = when;
				latest = when;
				++count;
			}
		}
		printf ( "Driver: check affairs strikes %d strikes, %d together, %d days for the same, %d days for all\n", count, together, own, nearest );
	}
	else if ( strcmp ( step, "enemy" ) == 0 ) {						// 300 days with a rival who is an enemy, and a job on each
		Ready ( 8 );
		TheRival ().Change ( -200 );
		int deeds = 0, outside = 0, nearest = 1000, last = -1000;
		for ( int day = 0; day < 300; ++day ) {
			Forget ();
			NewDay ();
			bool deed = false;
			for ( size_t i = 0; i < companies.size (); ++i ) if ( companies [i]->opinion == -10 ) {
				deed = true;
				if ( affairs.Kind () != Affairs::TALK ) ++outside;
			}
			if ( Accept ()->race == Mission::RACE_RUNNING ) {
				deed = true;
				if ( affairs.Kind () != Affairs::RACE || !affairs.Active () ) ++outside;
			}
			Drop ();
			if ( !deed ) continue;
			++deeds;
			nearest = std::min ( nearest, day - last );
			last = day;
		}
		printf ( "Driver: check affairs enemy %d deeds, %d outside, %d days\n", deeds, outside, nearest );
	}
	else if ( strcmp ( step, "switch" ) == 0 ) {
		static char const *const names [] = { "normal", "rare", "off" };
		for ( int i = 0; i < 3; ++i ) {
			app->GetOptions ()->SetOptionValue ( "game_attacks", i );
			Lives const lives = Rehearse ( true, 200 );
			printf ( "Driver: check affairs switch %s;%d;%.1f;%s\n", names [i], lives.quiet, (double) lives.days / std::max ( lives.gaps, 1 ), Kinds ( lives ).c_str () );
		}
		app->GetOptions ()->SetOptionValue ( "game_attacks", 0 );
	}
	else if ( strcmp ( step, "prepare" ) == 0 ) {
		Ready ( 8 );
		company->SetOpinion ( -80 );
		affairs.LeaveAlone ( companies [1]->name, 30 );
		affairs.Begin ( Affairs::BOUNTY, company->name );
	}
	else if ( strcmp ( step, "show" ) == 0 ) {
		DataFormat data;
		affairs.Save ( &data );
		printf ( "Driver: check affairs show %s\n", OneLine ( data.getData ( "affairs" ) ).c_str () );
	}
	else printf ( "Driver: check target affairs %s is unknown\n", step );

}

// ============================================================================
// The trail and the proof

static Trail &TheTrail ()
{

	return game->GetWorld ()->plotgenerator.trail;

}

static Company *Culprit ()											// Hostile, with partners and rivals
{

	Company *company = Companies () [0];
	company->SetOpinion ( -80 );
	return company;

}

static AccessLog *LogOf ( Computer *comp, char const *name, int TYPE )	// The newest one
{

	for ( size_t i = comp->logbank.logs.size (); i-- > 0; ) {
		AccessLog *log = comp->logbank.logs.valid (i) ? comp->logbank.logs.get (i) : NULL;
		while ( log && log->TYPE == LOG_TYPE_DELETED && log->originallog ) log = log->originallog;
		if ( log && log->TYPE == TYPE && strcmp ( log->fromname, name ) == 0 ) return log;
	}
	return NULL;

}

static int Covered ( Computer *comp )								// Logs that can be restored
{

	int count = 0;
	for ( size_t i = 0; i < comp->logbank.logs.size (); ++i )
		if ( comp->logbank.logs.valid (i) && comp->logbank.logs.get (i)->TYPE == LOG_TYPE_DELETED && comp->logbank.logs.get (i)->originallog && comp->logbank.logs.get (i)->originallog->TYPE == LOG_TYPE_BOUNCE ) ++count;
	return count;

}

static Data *TheProof ()											// At its place
{

	Computer *home = At ( TheTrail ().Home ().c_str () );
	return home ? home->databank.get ( TheTrail ().Title ().c_str () ) : NULL;

}

static Data *Decrypted ( Data const *file )							// A copy, as the player makes it
{

	Data *copy = new Data ( file );
	copy->SetEncryption ( 0 );
	return copy;

}

static void Open ( Data *file )										// Copied, decrypted, and shown by the File Viewer
{

	Data *copy = Decrypted ( file );
	FileTexts::Opened ( copy );
	copy->Deleteme ( true );

}

static void Tell ( char const *sentence )							// To the archive
{

	Message *answer = new Message ();
	answer->SetTo ( "archive@uplinkcorp.net" );
	answer->SetFrom ( "PLAYER" );
	answer->SetSubject ( "RE your email" );
	answer->SetBody ( ( std::string ( "RE your email\n'The order of " ) + Companies () [0]->name + "'\n\n" + sentence ).c_str () );
	TheTrail ().PlayerWrites ( answer );
	answer->Deleteme ( true );

}

static std::string Paid ( int before )								// Compared with the usual job
{

	char text [32];
	UplinkSnprintf ( text, sizeof ( text ), "%d percent", ( Me ()->GetBalance () - before ) * 100 / std::max ( Trail::WorthOfAJob (), 1 ) );
	return text;

}

static void TrailCheck ( char const *step )
{

	World *world = game->GetWorld ();
	Trail &trail = TheTrail ();
	Computer *place = OpenServer ();
	Ready ( 7 );
	Company *company = Culprit ();
	for ( int i = 0; Uplink ()->missions.size () < 10 && i < 200; ++i ) MissionGenerator::GenerateTierMission ( 3 );

	if ( strcmp ( step, "ways" ) == 0 ) {							// 100 of them, followed by somebody who can read everything
		int wrong = 0, shortest = 100, longest = 0, most = 0, covered = 0, notthere = 0, first = 0;
		for ( int i = 0; i < 100; ++i ) {
			Agent *who = Trail::DrawAgent ();
			trail.Lay ( who, place, company->name );
			LList <Computer *> *found = NULL;
			AccessLog *log = LogOf ( place, who->name, LOG_TYPE_CONNECTIONOPENED );
			int servers = 0, hidden = 0;
			for ( AccessLog *next = log; next && servers < 20; ) {
				Computer *comp = At ( next->fromip );
				if ( !comp || comp->TYPE == COMPUTER_TYPE_PERSONALCOMPUTER ) break;
				++servers;
				hidden += Covered ( comp );
				if ( comp->TYPE != COMPUTER_TYPE_PUBLICBANKSERVER && !Relations::Ordinary ( Named ( comp->companyname ) ) ) ++wrong;
				next = LogOf ( comp, who->name, LOG_TYPE_BOUNCE );
			}
			if ( log ) {
				if ( trail.First () != log->fromip ) ++first;
				log->SetSuspicious ( LOG_SUSPICIOUS );
				found = place->logbank.TraceLog ( place->ip, NULL, 9, NULL, NULL );
			}
			if ( !found || found->size () != 1 || trail.Home () != found->get (0)->ip || trail.Home () != who->localhost ) ++wrong;
			delete found;
			if ( !TheProof () ) ++notthere;
			shortest = std::min ( shortest, servers );
			longest = std::max ( longest, servers );
			most = std::max ( most, hidden );
			if ( hidden ) ++covered;
			place->logbank.empty ();
			world->date.AdvanceDay ( 1 );
		}
		printf ( "Driver: check trail ways %d wrong, %d to %d servers, %d without a proof, %d other first\n", wrong, shortest, longest, notthere, first );
		printf ( "Driver: check trail covered %d at most, %d of 100\n", most, covered );
	}
	else if ( strcmp ( step, "read" ) == 0 ) {						// By ratings
		int const ratings [] = { 6, 7, 9, 12 };
		for ( int i = 0; i < 4; ++i ) {
			Me ()->rating.SetUplinkRating ( ratings [i] );
			trail.Lay ( Trail::DrawAgent (), place, company->name );
			Data *file = TheProof ();
			std::string const locked = FileTexts::Read ( file );
			Data *copy = Decrypted ( file );
			std::string const text = FileTexts::Read ( copy );
			copy->Deleteme ( true );
			printf ( "Driver: check trail read %d;%d;%s;%s;%s\n", ratings [i], file->encrypted, Speaks ( locked.c_str (), company->name ) ? "named" : "not named",
					 Speaks ( text.c_str (), company->name ) && Speaks ( text.c_str (), Me ()->handle ) ? "names both" : "names nobody", OneLine ( text ).c_str () );
		}
	}
	else if ( strncmp ( step, "answer-", 7 ) == 0 ) {				// What it is good for, and that it counts once
		std::string const answer = step + 7;
		std::vector <std::string> const rivals = Relations::Rivals ( company );
		trail.Lay ( Trail::DrawAgent (), place, company->name );
		int const mails = (int) Me ()->messages.size ();
		Open ( TheProof () );
		Open ( TheProof () );
		std::string const mail = LastMail ()->GetBody ();
		int const told = (int) Me ()->messages.size () - mails;
		int const balance = Me ()->GetBalance (), stories = (int) Uplink ()->news.size ();
		std::string const others = Opinions ( company ).substr ( 4 );
		for ( int i = 0; i < 3; ++i ) {
			Tell ( i == 2 ? "I SELL IT" : answer == "publish" ? "I publish it." : answer == "sell" ? "I sell it." : "I want peace." );
			int days = 0;
			Date start;
			start.SetDate ( &(world->date) );
			while ( TheAffairs ().IsLeftAlone ( company->name ) && days < 400 ) { world->date.AdvanceDay ( 1 ); ++days; }
			world->date.SetDate ( &start );
			int most = 0;
			for ( size_t j = 0; j < rivals.size (); ++j ) most += Named ( rivals [j] )->opinion;
			printf ( "Driver: check trail answer-%s %d mail, %s;%d news;%s;%d and %d;%d days;%s;%s\n", answer.c_str (), told, Speaks ( mail.c_str (), "I want peace." ) ? "three answers" : "no answers",
					 (int) Uplink ()->news.size () - stories, Paid ( balance ).c_str (), company->opinion, most, days, others == Opinions ( company ).substr ( 4 ) ? "others same" : "others changed", LastMail ()->GetSubject () );
		}
	}
	else if ( strcmp ( step, "unclear" ) == 0 ) {
		trail.Lay ( Trail::DrawAgent (), place, company->name );
		Open ( TheProof () );
		Tell ( "I publish it. Or I sell it." );
		std::string const first = LastMail ()->GetSubject ();
		Tell ( "What do you mean?" );
		int const stories = (int) Uplink ()->news.size ();
		Tell ( "please PUBLISH it" );
		printf ( "Driver: check trail unclear %s, then %d news\n", first.c_str (), (int) Uplink ()->news.size () - stories );
	}
	else if ( strcmp ( step, "old" ) == 0 ) {						// Opened after 31 days, and answered after 31 days
		for ( int i = 0; i < 2; ++i ) {
			trail.Lay ( Trail::DrawAgent (), place, company->name );
			Data *copy = Decrypted ( TheProof () );
			if ( i ) FileTexts::Opened ( copy );
			world->date.AdvanceDay ( PROOF_DAYS + 1 );
			int const stories = (int) Uplink ()->news.size ();
			if ( i ) Tell ( "I publish it." );
			else FileTexts::Opened ( copy );
			copy->Deleteme ( true );
			printf ( "Driver: check trail old %s, %d news\n", LastMail ()->GetSubject (), (int) Uplink ()->news.size () - stories );
		}
	}
	else if ( strcmp ( step, "cold" ) == 0 ) {						// The copy of the player stays
		trail.Lay ( Trail::DrawAgent (), place, company->name );
		std::string const home = trail.Home (), title = trail.Title ();
		Data *copy = new Data ( TheProof () );
		copy->position = -1;
		Me ()->GetGateway ( GATEWAYSTATUS_FILES )->databank.insert ( copy );
		world->date.AdvanceDay ( TRAIL_DAYS );
		world->date.AdvanceHour ( -1 );
		trail.Update ();
		bool const open = trail.Open () && At ( home.c_str () )->databank.ContainsData ( title.c_str () );
		world->date.AdvanceHour ( 2 );
		trail.Update ();
		printf ( "Driver: check trail cold %s, then %s, file %s, copy %s\n", open ? "open" : "closed", trail.Open () ? "open" : "closed", At ( home.c_str () )->databank.ContainsData ( title.c_str () ) ? "there" : "gone",
				 Me ()->GetGateway ( GATEWAYSTATUS_FILES )->databank.ContainsData ( title.c_str () ) ? "stays" : "gone" );
		DeleteFile ( Me ()->GetGateway ( GATEWAYSTATUS_FILES ), title.c_str () );
	}
	else if ( strcmp ( step, "gone" ) == 0 ) {						// Agent arrested, company gone, company gone before the answer
		for ( int i = 0; i < 3; ++i ) {
			Agent *who = Trail::DrawAgent ();
			trail.Lay ( who, place, company->name );
			std::string const home = trail.Home (), title = trail.Title ();
			if ( i == 0 ) who->SetStatus ( PERSON_STATUS_INJAIL );
			if ( i == 2 ) Open ( TheProof () );
			if ( i > 0 ) world->companies.erase ( company->name );
			int const mails = (int) Me ()->messages.size ();
			trail.Update ();
			if ( i == 2 ) Tell ( "I want peace." );
			printf ( "Driver: check trail gone %s, file %s, %d mails\n", trail.Open () ? "open" : "closed", At ( home.c_str () )->databank.ContainsData ( title.c_str () ) ? "there" : "gone", (int) Me ()->messages.size () - mails );
			if ( i > 0 ) world->companies.insert ( company->name, company );
			else who->SetStatus ( PERSON_STATUS_NONE );
		}
	}
	else if ( strcmp ( step, "ally" ) == 0 ) {
		int allies = 0, enemies = 0, players = 0, stories = 0;
		Me ()->rating.SetUplinkRating ( 12 );						// Everybody can be drawn
		TheRival ().Update ();										// They appear
		Agent *hidden = WorldGenerator::GetRandomAgent ();
		hidden->SetIsTargetable ( false );
		for ( int i = 0; i < 2; ++i ) {
			TheRival ().Change ( i ? -200 : 100 );
			for ( int j = 0; j < 500; ++j ) {
				Agent const *who = Trail::DrawAgent ();
				if ( who == TheRival ().Get () ) ++( i ? enemies : allies );
				if ( who == hidden ) ++stories;
				if ( strcmp ( who->name, "PLAYER" ) == 0 ) ++players;
			}
		}
		printf ( "Driver: check trail ally %d as an ally, %s as an enemy, %d the player, %d of a story\n", allies, enemies ? "some" : "none", players, stories );
	}
	else if ( strcmp ( step, "home" ) == 0 ) {						// Whoever connects learns the name and the telephone
		Agent const *who = Trail::DrawAgent ();
		trail.Lay ( const_cast <Agent *> ( who ), place, company->name );
		int const before = CountSubject ( "Somebody you should know" );
		for ( int i = 0; i < 2; ++i ) { Go ( trail.Home ().c_str () ); Leave (); }
		std::string const text = Me ()->messages.get ( LastSubject ( "Somebody you should know" ) )->GetBody ();
		printf ( "Driver: check trail home %d mail, %s, %s\n", CountSubject ( "Somebody you should know" ) - before, Speaks ( text.c_str (), who->name ) && Speaks ( text.c_str (), who->phonenumber ) ? "name and telephone" : "nobody",
				 Me ()->HasLink ( who->phonenumber ) ? "link" : "no link" );
	}
	else if ( strcmp ( step, "prepare" ) == 0 ) {
		trail.ProofOn ( place, company->name );
		trail.Lay ( Trail::DrawAgent (), place, company->name );
		Open ( TheProof () );
	}
	else printf ( "Driver: check target trail %s is unknown\n", step );

}

static void TrailShow ()
{

	DataFormat data;
	TheTrail ().Save ( &data );
	printf ( "Driver: check trail show %s;%s\n", TheProof () ? OneLine ( FileTexts::Read ( TheProof () ).substr ( 0, 20 ) ).c_str () : "no file", OneLine ( data.getData ( "trail" ) ).c_str () );

}

// ============================================================================
// Framing

static Framing &TheFraming ()
{

	return game->GetWorld ()->plotgenerator.framing;

}

static CriminalRecord *MyRecord ()
{

	return (CriminalRecord *) RecordGenerator::GetCriminal ( "PLAYER" );

}

static void Pass ( int hours )										// As the game does it: affairs, then framing
{

	World *world = game->GetWorld ();
	for ( int i = 0; i < hours; ++i ) {
		world->date.AdvanceHour ( 1 );
		world->plotgenerator.affairs.Update ();
		world->plotgenerator.framing.Update ();
	}

}

static Company *Frame ( int form )									// Until it runs.  Whoever is behind it
{

	std::vector <Company *> const companies = Companies ();
	for ( int i = 0; i < 100; ++i ) {
		Ready ( 7 );
		Equip ();
		if ( TheFraming ().Active () ) TheFraming ().TakeBack ();
		MyRecord ()->setConviction ( "None" );
		Company *company = companies [0];
		company->SetOpinion ( -80 );
		if ( form == Framing::LOG ) for ( size_t j = 1; j < companies.size (); ++j ) companies [j]->SetOpinion ( 1 );
		if ( !TheAffairs ().Begin ( Affairs::FRAMING, company->name ) ) continue;
		for ( int hour = 0; hour < 200 && TheAffairs ().Phase () == Affairs::WARNED; ++hour ) Pass ( 1 );
		if ( TheFraming ().Form () == form ) return company;
		TheAffairs ().CallOff ();
	}
	printf ( "Driver: check framing did not begin\n" );
	return companies [0];

}

static size_t FalseLog ( Computer *comp )
{

	for ( size_t i = comp->logbank.logs.size (); i-- > 0; ) {
		AccessLog const *log = comp->logbank.logs.valid (i) ? comp->logbank.logs.get (i) : NULL;
		if ( log && log->TYPE == LOG_TYPE_CONNECTIONOPENED && Outside::Mine ( log->fromip ) ) return i;
	}
	return 0;

}

static int Investigated ( Computer *comp )							// Logs that somebody looks into
{

	int count = 0;
	for ( size_t i = 0; i < comp->logbank.logs.size (); ++i ) if ( comp->logbank.logs.valid (i) && comp->logbank.logs.get (i)->SUSPICIOUS != LOG_NOTSUSPICIOUS ) ++count;
	return count;

}

static int Fines ()													// Jobs that have to be paid
{

	int count = 0;
	for ( size_t i = 0; i < Me ()->missions.size (); ++i ) if ( Me ()->missions.get (i)->TYPE == MISSION_PAYFINE ) ++count;
	return count;

}

static int Seizures ()
{

	int count = 0;
	LList <UplinkEvent *> const &events = game->GetWorld ()->scheduler.events;
	for ( size_t i = 0; i < events.size (); ++i ) if ( events.get (i)->GetOBJECTID () == OID_SEIZEGATEWAYEVENT ) ++count;
	return count;

}

static void SetMoney ( int balance )								// Not with ChangeBalance, which makes a fine of an overdraft
{

	char ip [SIZE_VLOCATION_IP], number [16];
	sscanf ( Me ()->accounts.get ( Me ()->currentaccount ), "%23s %15s", ip, number );
	BankAccount *account = BankAccount::GetAccount ( ip, number );
	account->SetBalance ( balance, account->loan );

}

static void FramingEntry ( char const *step )
{

	Framing &framing = TheFraming ();
	if ( strcmp ( step, "tools" ) == 0 ) {
		Ready ( 7 );
		Equip ();
		Company *company = Companies () [0];
		company->SetOpinion ( -80 );
		for ( int i = 0; i < 5; ++i ) {
			if ( i < 4 ) DeleteFile ( Me ()->GetGateway ( GATEWAYSTATUS_FILES ), TOOLS [i] );
			bool const possible = Affairs::Possible ( Affairs::FRAMING, company->name );
			printf ( "Driver: check framing tools %s %s %s\n", i < 4 ? "without" : "with", i < 4 ? TOOLS [i] : "all", possible ? "possible" : "impossible" );
			Equip ();
		}
	}
	else if ( strcmp ( step, "words" ) == 0 ) {
		std::vector <std::string> kinds;
		int parole = 0, own = 0, twice = 0;
		Date start;													// Else the game has to catch up with twenty years
		start.SetDate ( &(game->GetWorld ()->date) );
		for ( int i = 0; i < 200; ++i ) {
			game->GetWorld ()->date.SetDate ( &start );
			TheAffairs ().Clear ();
			Frame ( Framing::ENTRY );
			std::string const entry = framing.Entry ();
			std::vector <std::string> const lines = Framing::Lines ( MyRecord ()->getConviction () );
			if ( std::count ( lines.begin (), lines.end (), entry ) != 1 ) ++twice;
			if ( strstr ( entry.c_str (), "arole" ) ) ++parole;
			if ( entry == "Unauthorised systems access" ) ++own;
			if ( !Has ( kinds, entry.c_str () ) ) kinds.push_back ( entry );
			TheAffairs ().CallOff ();
		}
		game->GetWorld ()->date.SetDate ( &start );
		TheAffairs ().Clear ();
		printf ( "Driver: check framing words 200 entries, %d kinds, %d with parole, %d of the game, %d twice\n", (int) kinds.size (), parole, own, twice );
	}
	else if ( strncmp ( step, "told-", 5 ) == 0 ) {
		if ( step [5] == '1' ) framing.Watch ();
		char const *subject = step [5] == '1' ? "Your record has changed" : "Read your own record";
		int const before = CountSubject ( subject );
		Frame ( Framing::ENTRY );
		Date start;
		start.SetDate ( &(game->GetWorld ()->date) );
		for ( int hour = 0; hour < 200 && CountSubject ( subject ) == before; ++hour ) Pass ( 1 );
		int const days = game->GetWorld ()->date.DaysSince ( start );
		Date until;
		until.SetDate ( &(framing.Until ()) );
		std::string const text = LastSubject ( subject ) == -1 ? "" : Me ()->messages.get ( LastSubject ( subject ) )->GetBody ();
		printf ( "Driver: check framing %s told after %d days, %d days left, entry %s, %s\n", step, days, until.DaysSince ( game->GetWorld ()->date ), Speaks ( text.c_str (), framing.Entry () ) ? "named" : "missing",
				 Speaks ( text.c_str (), TheTrail ().First () ) ? "first address" : "no address" );
		TheAffairs ().CallOff ();
		if ( step [5] == '1' ) framing.Noticed ();
	}
	else if ( strcmp ( step, "solved" ) == 0 ) {					// With the button of the database, which writes None
		Frame ( Framing::ENTRY );
		Pass ( 60 );
		int const balance = Me ()->GetBalance ();
		MyRecord ()->setConviction ( "None" );
		Pass ( 24 * 7 );
		printf ( "Driver: check framing solved %d credits, %s, trail %s\n", balance - Me ()->GetBalance (), PhaseName (), TheTrail ().Open () ? "open" : "closed" );
	}
	else if ( strcmp ( step, "early" ) == 0 ) {
		Frame ( Framing::ENTRY );
		int const mails = (int) Me ()->messages.size ();
		MyRecord ()->setConviction ( "None" );
		Pass ( 24 * 7 );
		printf ( "Driver: check framing early %d mails, %s\n", (int) Me ()->messages.size () - mails, PhaseName () );
	}
	else if ( strncmp ( step, "late:", 5 ) == 0 || strcmp ( step, "split" ) == 0 ) {
		bool const split = strcmp ( step, "split" ) == 0;			// Much money, but not in the account that pays
		int const wanted = split ? 100 : atoi ( step + 5 );
		Frame ( Framing::ENTRY );
		SetMoney ( wanted );
		if ( split ) {
			DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
			BankComputer *bank = NULL;
			for ( size_t i = 0; i < all->size () && !bank; ++i ) if ( all->valid (i) && all->get (i)->GetOBJECTID () == OID_BANKCOMPUTER ) bank = (BankComputer *) all->get (i);
			delete all;
			Me ()->CreateNewAccount ( bank, "Test", "test", 30000, 0 );
		}
		int const balance = Me ()->GetBalance (), fines = Fines (), seizures = Seizures ();
		std::string const entry = framing.Entry ();
		Pass ( 24 * 7 );
		printf ( "Driver: check framing %s %d credits, %d jobs, %d seizures, entry %s, %s\n", step, balance - Me ()->GetBalance (), Fines () - fines, Seizures () - seizures,
				 Has ( Framing::Lines ( MyRecord ()->getConviction () ), entry.c_str () ) ? "stays" : "gone", PhaseName () );
		SetMoney ( 9000 );
	}
	else printf ( "Driver: check target framing %s is unknown\n", step );

}

static void FramingLog ( char const *step )
{

	Framing &framing = TheFraming ();
	Frame ( Framing::LOG );
	Company *victim = Named ( framing.Victim () );
	victim->SetOpinion ( 0 );
	Computer *comp = At ( framing.ServerIP ().c_str () );
	bool const told = strcmp ( LastMail ()->GetSubject (), "Your name in our logs" ) == 0;
	int const mails = (int) Me ()->messages.size ();

	if ( strcmp ( step, "log-late" ) == 0 ) {
		std::vector <std::string> const partners = Relations::Partners ( victim );
		for ( size_t i = 0; i < partners.size (); ++i ) Named ( partners [i] )->SetOpinion ( 0 );
		Pass ( 24 * 5 );
		std::ostringstream text;
		text << victim->opinion;
		for ( size_t i = 0; i < partners.size (); ++i ) text << " " << Named ( partners [i] )->opinion;
		printf ( "Driver: check framing log-late %s\n", text.str ().c_str () );
	}
	else if ( strcmp ( step, "log-police" ) == 0 ) {				// The search of the computers runs four times a day
		int const hacks = Investigated ( comp ), stories = (int) Uplink ()->news.size ();
		int jobs = 0;
		for ( int i = 0; i < 15; ++i ) {
			comp->CheckForSecurityBreaches ();
			Pass ( 6 );
		}
		for ( size_t i = 0; i < Uplink ()->missions.size (); ++i )
			if ( Uplink ()->missions.get (i)->TYPE == MISSION_TRACEUSER && strcmp ( Uplink ()->missions.get (i)->employer, victim->name ) == 0 ) ++jobs;
		printf ( "Driver: check framing log-police %d jobs, %d news, %d hacks, opinion %d\n", jobs, (int) Uplink ()->news.size () - stories, Investigated ( comp ) - hacks, victim->opinion );
		TheAffairs ().CallOff ();
	}
	else {
		size_t const index = FalseLog ( comp );
		AccessLog *log = comp->logbank.logs.get ( index );
		if ( strcmp ( step, "log-modify" ) == 0 ) log->SetFromIP ( IP_INTERNIC );
		else if ( strcmp ( step, "log-mimic" ) == 0 ) log->SetData3 ( ( std::string ( "MIMIC " ) + Companies () [2]->name ).c_str () );
		else {
			AccessLog *blank = new AccessLog ();
			blank->SetProperties ( &(log->date), "Unknown", " ", LOG_NOTSUSPICIOUS, LOG_TYPE_DELETED );
			comp->logbank.AddLog ( blank, index );
		}
		Pass ( 24 * 5 );
		printf ( "Driver: check framing %s told %s, then %s, opinion %d, %d mails\n", step, told ? "at once" : "later", PhaseName (), victim->opinion, (int) Me ()->messages.size () - mails );
	}
}

static void FramingStory ()											// A story begins in the middle of it
{

	for ( int form = Framing::ENTRY; form <= Framing::LOG; ++form ) {
		Frame ( form );
		std::string const entry = TheFraming ().Entry ();
		Company *victim = form == Framing::LOG ? Named ( TheFraming ().Victim () ) : NULL;
		Computer *comp = victim ? At ( TheFraming ().ServerIP ().c_str () ) : NULL;
		if ( victim ) victim->SetOpinion ( 0 );
		int const balance = Me ()->GetBalance ();
		StoryMission ();
		Pass ( 24 * 7 );
		Drop ();
		if ( victim ) {
			AccessLog const *log = comp->logbank.logs.valid ( FalseLog ( comp ) ) ? comp->logbank.logs.get ( FalseLog ( comp ) ) : NULL;
			printf ( "Driver: check framing story log %s, opinion %d\n", log && Outside::Mine ( log->fromip ) ? "stays" : "gone", victim->opinion );
		}
		else printf ( "Driver: check framing story entry %s, %d credits\n", Has ( Framing::Lines ( MyRecord ()->getConviction () ), entry.c_str () ) ? "stays" : "gone", balance - Me ()->GetBalance () );
	}

}

class Panel : public PcControlInterface { public: int Count () { Read (); return (int) rows.size (); } };

static std::string RunMonitor ()									// What its window says in the end
{

	game->GetInterface ()->GetTaskManager ()->RunSoftware ( "Record_Monitor", 1.0f );
	UplinkTask *task = Task ( "Record_Monitor" );
	if ( !task ) return "no program";
	int const pid = SvbLookupPID ( task );
	char name [64];
	UplinkSnprintf ( name, sizeof ( name ), "recordmonitor_title %d", pid );
	if ( EclGetButton ( name ) ) EclGetButton ( name )->MouseUp ();
	for ( int i = 0; i < 100; ++i ) task->Tick ( 20 );
	SvbRemoveTask ( pid );
	return TheFraming ().Watching () ? "watching" : "refused";

}

static void MonitorCheck ( char const *step )
{

	Framing &framing = TheFraming ();
	World *world = game->GetWorld ();
	Computer *database = world->GetComputer ( "Global Criminal Database" );

	if ( strcmp ( step, "rights" ) == 0 ) {
		Ready ( 7 );
		Give ( "Record_Monitor", SOFTWARETYPE_OTHER );
		for ( int i = 0; i < 3; ++i ) {
			Go ( i ? database->ip : OpenServer ()->ip );
			game->GetInterface ()->GetRemoteInterface ()->SetSecurity ( "test", i == 1 ? 3 : i == 2 ? 2 : 1 );
			std::string const result = RunMonitor ();
			Leave ();
			printf ( "Driver: check framing rights %s %s", i == 0 ? "elsewhere" : i == 1 ? "readonly" : "readwrite", result.c_str () );
			if ( i == 2 ) {
				Panel panel;
				printf ( ", program %s, %d row in PC Control", Prototypes::Owned ( "Record_Monitor" ) ? "stays" : "gone", panel.Count () );
			}
			printf ( "\n" );
		}
		database->logbank.empty ();									// The line was not covered
		OpenServer ()->logbank.empty ();
	}
	else if ( strcmp ( step, "own" ) == 0 ) {
		framing.Watch ();
		int const mails = CountSubject ( "Your record has changed" ) + CountSubject ( "No answer" );
		MyRecord ()->setConviction ( "Unauthorised systems access" );
		Pass ( 48 );
		MyRecord ()->setConviction ( "None" );
		Pass ( 48 );
		printf ( "Driver: check framing own %d mails, %s\n", CountSubject ( "Your record has changed" ) + CountSubject ( "No answer" ) - mails, framing.Watching () ? "watching" : "stopped" );
	}
	else if ( strcmp ( step, "days" ) == 0 || strcmp ( step, "hack" ) == 0 ) {
		framing.Watch ();
		int const mails = CountSubject ( "No answer" );
		bool before = false;
		if ( strcmp ( step, "days" ) == 0 ) {
			world->date.AdvanceDay ( MONITOR_DAYS - 3 );			// Jumps count by months
			framing.Update ();
			before = framing.Watching ();
			world->date.AdvanceDay ( 6 );
		}
		else {
			before = framing.Watching ();
			AccessLog *log = new AccessLog ();
			log->SetProperties ( &(world->date), Me ()->localhost, "PLAYER", LOG_SUSPICIOUS, LOG_TYPE_CONNECTIONOPENED );
			database->logbank.AddLog ( log );
			database->CheckForSecurityBreaches ();
			log->SetSuspicious ( LOG_NOTSUSPICIOUS );
		}
		for ( int i = 0; i < 3; ++i ) framing.Update ();
		printf ( "Driver: check framing %s before %s, then %s, %d mail\n", step, before ? "watching" : "stopped", framing.Watching () ? "watching" : "stopped", CountSubject ( "No answer" ) - mails );
	}
	else if ( strcmp ( step, "unlock" ) == 0 ) {
		Affairs &affairs = TheAffairs ();
		affairs.Clear ();
		Me ()->rating.SetUplinkRating ( 6 );
		int const mails = CountSubject ( "People know your name now" );
		for ( int i = 0; i < 3; ++i ) affairs.Explain ();
		char price [32];
		UplinkSnprintf ( price, sizeof ( price ), "%d", Affairs::Price ( "Record_Monitor" ) );
		std::string const text = Me ()->messages.get ( LastSubject ( "People know your name now" ) )->GetBody ();
		printf ( "Driver: check framing unlock %d mail, %s %s", CountSubject ( "People know your name now" ) - mails, Speaks ( text.c_str (), "Record_Monitor" ) ? "Record_Monitor" : "no name", Speaks ( text.c_str (), price ) ? price : "no price" );
		for ( int day = 1; day <= 10; ++day ) {
			world->date.AdvanceDay ( 1 );
			if ( day >= 9 ) printf ( ", day %d %s", day, Affairs::Unlocked ( Affairs::FRAMING ) ? "open" : "locked" );
		}
		printf ( "\n" );
	}

}

static void FramingCheck ( char const *step )
{

	if ( strncmp ( step, "log-", 4 ) == 0 )			FramingLog ( step );
	else if ( strcmp ( step, "story" ) == 0 )		FramingStory ();
	else if ( strcmp ( step, "prepare" ) == 0 ) {
		TheFraming ().Watch ();
		Frame ( Framing::ENTRY );
	}
	else if ( strcmp ( step, "show" ) == 0 ) {
		DataFormat data, affairs;
		TheFraming ().Save ( &data );
		TheAffairs ().Save ( &affairs );
		std::string const text = OneLine ( affairs.getData ( "affairs" ) );
		printf ( "Driver: check framing show %s;%s;%s;%s\n", PhaseName (), TheAffairs ().Agent ().c_str (), OneLine ( data.getData ( "framing" ) ).c_str (), text.substr ( text.find ( "opens;" ) ).c_str () );
	}
	else if ( strcmp ( step, "rights" ) == 0 || strcmp ( step, "own" ) == 0 || strcmp ( step, "days" ) == 0 || strcmp ( step, "hack" ) == 0 || strcmp ( step, "unlock" ) == 0 ) MonitorCheck ( step );
	else FramingEntry ( step );

}

// ============================================================================

// ============================================================================
// Thieves in the gateway

static BreakIn &TheBreakIn ()
{

	return game->GetWorld ()->plotgenerator.breakin;

}

static DataBank &Files ()
{

	return Me ()->GetGateway ( GATEWAYSTATUS_FILES )->databank;

}

static void Stolen ( char const *title, char const *company )		// A file as it lies on a server
{

	Data *file = new Data ();
	file->SetTitle ( title );
	file->SetDetails ( DATATYPE_DATA, 1, 0 );
	file->SetContents ( ( std::string ( "TEXT;" ) + company + ";5;0;" ).c_str () );
	Files ().insert ( file );

}

static int CountFiles ( int TYPE )
{

	int count = 0;
	for ( size_t i = 0; i < Files ().GetDataSize (); ++i ) if ( Files ().GetDataFile (i) && Files ().GetDataFile (i)->TYPE == TYPE ) ++count;
	return count;

}

static char const *const SPARES [] = { "Compressor", "Defrag", "Encrypter", "File_Viewer", "IP_Lookup", "IP_Probe", "Ping", "Traceroute" };

static void Bare ()													// No data files, none of the eight programs
{

	for ( size_t i = 0; i < Files ().GetDataSize (); ++i ) {
		Data const *file = Files ().GetDataFile (i);
		bool gone = file && file->TYPE == DATATYPE_DATA;
		for ( int j = 0; j < 8; ++j ) gone = gone || ( file && strcmp ( file->title, SPARES [j] ) == 0 );
		if ( gone ) Files ().RemoveDataFile (i);
	}

}

static bool Knock ()												// Warned, the day has come, and they are in
{

	World *world = game->GetWorld ();
	Ready ( 8 );
	TheTrail ().Update ();
	Company *company = Companies () [0];
	company->SetOpinion ( -80 );
	if ( !TheAffairs ().Begin ( Affairs::BREAKIN, company->name ) ) return false;
	for ( int i = 0; i < 10 && TheAffairs ().Phase () == Affairs::WARNED; ++i ) {
		world->date.AdvanceDay ( 1 );
		TheAffairs ().Update ();
	}
	return TheBreakIn ().Running ();

}

static void Wait ( int seconds )
{

	for ( int i = 0; i < seconds; ++i ) {
		game->GetWorld ()->date.AdvanceSecond ( 1 );
		TheBreakIn ().Update ();
	}

}

static bool Dial ()													// As the player does it
{

	Computer *comp = OpenServer ();
	Me ()->GetConnection ()->Reset ();
	Me ()->GetConnection ()->AddVLocation ( Me ()->localhost );
	Me ()->SaveConnection ();
	bool const open = Routes::OpenTo ( comp->ip );
	Leave ();
	return open;

}

static char const *LineName ()
{

	Date until;
	return TheBreakIn ().Blocked ( until ) ? "line cut" : "line open";

}

static bool HasWindow ()
{

	return Task ( "Intruder" ) != NULL;

}

static void BreakInCourse ( char const *step )
{

	World *world = game->GetWorld ();
	BreakIn &breakin = TheBreakIn ();
	std::vector <Company *> const companies = Companies ();
	char const *const SCANNED = "Your gateway was scanned";

	if ( strcmp ( step, "warning" ) == 0 ) {
		int mails = 0, wrong = 0, ally = 0, friendly = 0;
		bool distances [3] = { false, false, false };
		for ( int i = 0; i < 100; ++i ) {
			Date start;
			start.SetDate ( &(world->date) );
			Ready ( 8 );
			companies [0]->SetOpinion ( -80 );
			if ( i == 1 ) TheRival ().Change ( 100 );
			if ( i == 2 ) companies [3]->SetOpinion ( 60 );
			int const before = CountSubject ( SCANNED );
			TheAffairs ().Begin ( Affairs::BREAKIN, companies [0]->name );
			mails += CountSubject ( SCANNED ) - before;
			Message const *mail = Me ()->messages.get ( LastSubject ( SCANNED ) );
			std::string const text = mail->GetBody ();
			size_t const at = text.find ( "it will be on " ) + 14;
			std::string const named = text.substr ( at, text.find ( ',', at ) - at );
			bool found = false;
			for ( int j = 0; j < 3; ++j ) {
				Date day;
				day.SetDate ( &(TheAffairs ().Due ()) );
				day.AdvanceDay ( j - 1 );
				std::string const when = day.GetShortString ();
				if ( when.substr ( when.rfind ( ' ' ) + 1 ) == named ) found = distances [j] = true;
			}
			if ( !found ) ++wrong;
			if ( i == 1 && TheRival ().Address () == mail->from ) ++ally;
			if ( i == 2 && Speaks ( text.c_str (), companies [3]->name ) ) ++friendly;
			TheAffairs ().CallOff ();
			world->date.SetDate ( &start );
		}
		printf ( "Driver: check breakin warning %d mails, %d wrong days, %d distances, from an ally %d, from a friend %d\n", mails, wrong, distances [0] + distances [1] + distances [2], ally, friendly );
	}
	else if ( strcmp ( step, "online" ) == 0 ) {
		Ready ( 8 );
		companies [0]->SetOpinion ( -80 );
		TheAffairs ().Begin ( Affairs::BREAKIN, companies [0]->name );
		Go ( OpenServer ()->ip );
		for ( int i = 0; i < 10; ++i ) {
			world->date.AdvanceDay ( 1 );
			TheAffairs ().Update ();
		}
		std::string const during = PhaseName ();
		Leave ();
		TheAffairs ().Update ();
		printf ( "Driver: check breakin online connected %s, then %s\n", during.c_str (), PhaseName () );
		TheAffairs ().CallOff ();
	}
	else if ( strcmp ( step, "time" ) == 0 ) {
		Ready ( 8 );
		Date start;
		start.SetDate ( &(world->date) );
		int least = 10000, most = 0;
		for ( int i = 0; i < 1000; ++i ) {
			world->date.SetDate ( &start );
			breakin.Begin ( Trail::DrawAgent (), companies [0]->name );
			int all = 0;
			for ( int j = 0; j < 3; ++j ) {
				int const left = breakin.SecondsLeft ();
				all += left;
				world->date.AdvanceSecond ( left );
				if ( j < 2 ) breakin.Update ();
			}
			least = std::min ( least, all );
			most = std::max ( most, all );
			breakin.Leave ();
		}
		printf ( "Driver: check breakin time %d to %d seconds\n", least, most );
	}
	else if ( strcmp ( step, "steps" ) == 0 ) {
		Knock ();
		Bare ();
		companies [1]->SetOpinion ( 0 );
		Stolen ( "Records 17", companies [1]->name );
		int const mails = CountSubject ( "You had a visitor" );
		std::ostringstream course;
		int last = -1, taken = 0;
		for ( int i = 0; i < 200; ++i ) {
			if ( !taken && companies [1]->opinion < 0 ) taken = last;
			if ( breakin.Step () != last ) course << ( last == -1 ? "" : " " ) << ( last = breakin.Step () );
			if ( last == BreakIn::NOBODY ) break;
			Wait ( 1 );
		}
		bool const address = Speaks ( Me ()->messages.get ( LastSubject ( "You had a visitor" ) )->GetBody (), TheTrail ().First () );
		printf ( "Driver: check breakin steps %s, taken in %d, trail %s, %d mail %s, %s\n", course.str ().c_str (), taken, TheTrail ().Open () ? "open" : "closed",
				 CountSubject ( "You had a visitor" ) - mails, address ? "with the address" : "without an address", PhaseName () );
	}
	else if ( strcmp ( step, "cut" ) == 0 ) {
		printf ( "Driver: check breakin cut nobody there: %s\n", breakin.CutLine () ? "cut" : "refused" );
		Knock ();
		int const files = CountFiles ( DATATYPE_DATA ), programs = CountFiles ( DATATYPE_PROGRAM );
		Wait ( 5 );
		breakin.CutLine ();
		bool const nothing = files == CountFiles ( DATATYPE_DATA ) && programs == CountFiles ( DATATYPE_PROGRAM );
		world->date.AdvanceMinute ( 12 * 60 - 1 );
		bool const early = Dial ();
		int const mails = (int) Me ()->messages.size ();
		Affairs::Write ( "internal@uplinkcorp.net", "Test", "Test" );
		game->GetInterface ()->GetTaskManager ()->RunSoftware ( "Defrag", 1.0f );
		bool const works = (int) Me ()->messages.size () == mails + 1 && Task ( "Defrag" );
		if ( Task ( "Defrag" ) ) SvbRemoveTask ( SvbLookupPID ( Task ( "Defrag" ) ) );
		world->date.AdvanceMinute ( 2 );
		bool const late = Dial ();
		printf ( "Driver: check breakin cut %s taken, trail %s, %s, connected %s %s, %s\n", nothing ? "nothing" : "something", TheTrail ().Open () ? "open" : "closed", PhaseName (), early ? "yes" : "no", late ? "yes" : "no",
				 works ? "mail and programs work" : "nothing works" );
	}
	else if ( strncmp ( step, "lost-", 5 ) == 0 ) {
		Knock ();
		if ( strcmp ( step, "lost-seized" ) == 0 ) {				// The second one, which has the files
			breakin.Leave ();
			Gateway *second = new Gateway ();
			second->SetName ( "Second" );
			second->SetCompanyName ( "PLAYER" );
			second->SetIP ( Me ()->localhost );
			second->SetGateway ( Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->curgatewaydef );
			second->SetStatus ( 0 );
			Me ()->GiveGateway ( second );
			Me ()->ChangeGatewayStatusMask ( GATEWAYSTATUS_FILES, 1 );
			breakin.Begin ( Trail::DrawAgent (), companies [0]->name );
			Wait ( 3 );
			breakin.Lost ( second );								// As RemoveGateway does it
			Me ()->ChangeGatewayStatusMask ( GATEWAYSTATUS_FILES, 0 );
			Me ()->RemoveGateway ( second );
		}
		else {
			Me ()->GetGateway ( GATEWAYSTATUS_FILES )->Nuke ( false );
			Me ()->GetGateway ( GATEWAYSTATUS_FILES )->setNuked ( false );	// Else the game is over here
		}
		TheAffairs ().Update ();
		printf ( "Driver: check breakin %s %s, %s, trail %s, %s\n", step, breakin.Running () ? "somebody" : "nobody", PhaseName (), TheTrail ().Open () ? "open" : "closed", LineName () );
	}
	else if ( strcmp ( step, "story" ) == 0 ) {
		Knock ();
		int const files = (int) Files ().NumDataFiles ();
		StoryMission ();
		TheAffairs ().Update ();
		Drop ();
		printf ( "Driver: check breakin story %s, %s, %s, %s\n", breakin.Running () ? "somebody" : "nobody", PhaseName (), files == (int) Files ().NumDataFiles () ? "nothing taken" : "something taken", LineName () );
	}
	else if ( strcmp ( step, "again" ) == 0 ) {
		world->date.AdvanceDay ( 40 );
		for ( int i = 0; i < 20; ++i ) breakin.Update ();
		Knock ();
		breakin.CutLine ();
		Knock ();
		Bare ();
		Stolen ( "Records 18", companies [1]->name );
		Wait ( 130 );
		std::ostringstream text;
		text << breakin.Visits ().size () << " visits:";
		for ( size_t i = 0; i < breakin.Visits ().size (); ++i ) text << " " << breakin.Visits () [i].result << ",";
		world->date.AdvanceDay ( 33 );
		for ( int i = 0; i < 20; ++i ) breakin.Update ();
		printf ( "Driver: check breakin again %s after 31 days %d\n", text.str ().c_str (), (int) breakin.Visits ().size () );
	}
	else printf ( "Driver: check target breakin %s is unknown\n", step );

}

static void Robbed ()												// From the beginning to the end
{

	TheBreakIn ().Begin ( Trail::DrawAgent (), Companies () [0]->name );
	while ( TheBreakIn ().Running () ) Wait ( 1 );

}

static void BreakInTakes ( char const *step )
{

	BreakIn &breakin = TheBreakIn ();
	std::vector <Company *> const companies = Companies ();
	Bare ();
	SetMoney ( 200000 );

	if ( strncmp ( step, "take-", 5 ) == 0 ) {
		std::string const has = step + 5;
		if ( has == "decoy" ) {
			Stolen ( "Bank codes", companies [1]->name );
			Files ().get ( "Bank codes" )->SetContents ( "DECOY" );
		}
		if ( has == "decoy" || has == "files" ) for ( int i = 0; i < 3; ++i ) Stolen ( i == 0 ? "Records 1" : i == 1 ? "Records 2" : "Records 3", companies [i + 1]->name );
		if ( has != "poor" ) Give ( "Compressor", SOFTWARETYPE_FILEUTIL );
		if ( has == "poor" ) {
			Give ( "Compressor", SOFTWARETYPE_FILEUTIL );
			SetMoney ( 100 );
		}
		int const before = (int) Files ().NumDataFiles ();
		std::string const what = BreakIn::Takes ();
		int const count = (int) std::count ( what.begin (), what.end (), ';' );
		int const mails = CountSubject ( "You had a visitor" );
		Robbed ();
		Wait ( 60 );
		int const gone = before - (int) Files ().NumDataFiles ();
		bool const note = CountSubject ( "You had a visitor" ) == mails + 1 && Speaks ( Me ()->messages.get ( LastSubject ( "You had a visitor" ) )->GetBody (), "note" );
		std::string const kind = what.substr ( 0, what.find ( ';' ) );
		if ( kind.empty () )			printf ( "Driver: check breakin %s nothing, %s\n", step, note && !gone ? "a note" : "no note" );
		else if ( kind == "decoy" )		printf ( "Driver: check breakin %s decoy, %s\n", step, gone ? "something is gone" : "all stays" );
		else							printf ( "Driver: check breakin %s %s %d, %s\n", step, kind.c_str (), count, gone == 0 ? "all stays" : gone == 1 ? "one is gone" : "more are gone" );
	}
	else if ( strcmp ( step, "open" ) == 0 ) {
		Give ( "Compressor", SOFTWARETYPE_FILEUTIL );
		Stolen ( "Records 5", companies [1]->name );
		Mission *mission = TestMission ( companies [2], MISSION_STEALFILE );
		mission->SetCompletion ( IP_INTERNIC, "Records 5", NULL, NULL, NULL );
		Me ()->GiveMission ( mission, 14 );
		std::string const with = BreakIn::Takes ();
		Drop ();
		std::string const without = BreakIn::Takes ();
		printf ( "Driver: check breakin open with the job %s, without it %s\n", with.substr ( 0, with.find ( ';' ) ).c_str (), without.substr ( 0, without.find ( ';' ) ).c_str () );
	}
	else if ( strcmp ( step, "free" ) == 0 ) {						// They go home, and somebody can hire them again
		int stuck = 0;
		for ( int i = 0; i < 20; ++i ) {
			Agent *agent = Trail::DrawAgent ();
			breakin.Begin ( agent, companies [0]->name );
			while ( breakin.Running () ) Wait ( 1 );
			if ( agent->IsConnected () ) ++stuck;
		}
		printf ( "Driver: check breakin free %d of 20 are still connected\n", stuck );
	}
	else if ( strcmp ( step, "owner" ) == 0 ) {
		companies [1]->SetOpinion ( 0 );
		Stolen ( "Records 6", companies [1]->name );
		Stolen ( "Records 7", companies [1]->name );
		Robbed ();
		breakin.Leave ();
		Data *proof = new Data ();
		FileTexts::MarkProof ( proof, companies [2]->name, 1, "somebody" );
		printf ( "Driver: check breakin owner %d, proof %s\n", companies [1]->opinion, FileTexts::Owner ( proof ).empty () ? "ignored" : "counts" );
		proof->Deleteme ( true );
	}
	else if ( strcmp ( step, "list" ) == 0 ) {
		Files ().setSize ( 2000 );
		for ( int i = 0; i < NUM_STARTINGSOFTWAREUPGRADES; ++i ) {
			for ( int version = 0; version < 2; ++version ) {		// And one that nobody sells
				Data *file = Program ( SOFTWARE_UPGRADES [i].name, 1 );
				file->version = version ? 77.0f : (float) SOFTWARE_UPGRADES [i].data;
				Files ().insert ( file );
			}
		}
		int const money [] = { 5000, 20000, 60000, 200000 };
		int wrong = 0, expensive = 0, unsold = 0;
		for ( int i = 0; i < 1000; ++i ) {
			SetMoney ( money [i % 4] );
			std::string const what = BreakIn::Takes ();
			if ( what.empty () ) continue;
			std::string const title = what.substr ( what.find ( ';' ) + 1 );
			bool known = false;
			for ( int j = 0; j < 8; ++j ) known = known || title == SPARES [j];
			if ( !known || what.compare ( 0, 8, "program;" ) != 0 ) ++wrong;
			int cheapest = 1000000;
			for ( int j = 0; j < NUM_STARTINGSOFTWAREUPGRADES; ++j ) if ( title == SOFTWARE_UPGRADES [j].name ) cheapest = std::min ( cheapest, SOFTWARE_UPGRADES [j].cost );
			if ( cheapest > 10000 || cheapest > money [i % 4] / 10 ) ++expensive;
		}
		for ( int i = 0; i < 40; ++i ) {							// What is really deleted
			SetMoney ( 200000 );
			int left [2] = { 0, 0 };
			for ( int round = 0; round < 2; ++round ) {
				for ( size_t j = 0; j < Files ().GetDataSize (); ++j ) if ( Files ().GetDataFile (j) && Files ().GetDataFile (j)->version == 77.0f ) ++left [round];
				if ( round == 0 ) { Robbed (); breakin.Leave (); }
			}
			if ( left [0] != left [1] ) ++unsold;
		}
		printf ( "Driver: check breakin list %d wrong, %d too expensive, %d not in the shop\n", wrong, expensive, unsold );
	}
	else if ( strcmp ( step, "running" ) == 0 ) {
		Give ( "Defrag", SOFTWARETYPE_FILEUTIL );
		game->GetInterface ()->GetTaskManager ()->RunSoftware ( "Defrag", 1.0f );
		std::string const during = BreakIn::Takes ();
		if ( Task ( "Defrag" ) ) SvbRemoveTask ( SvbLookupPID ( Task ( "Defrag" ) ) );
		std::string const after = BreakIn::Takes ();
		printf ( "Driver: check breakin running running %s, closed %s\n", during.empty () ? "nothing" : during.c_str (), after.substr ( 0, after.find ( ';' ) ).c_str () );
	}
	else if ( strcmp ( step, "jobs" ) == 0 ) {
		Files ().setSize ( 1000 );
		for ( int i = 0; i < NUM_STARTINGSOFTWAREUPGRADES; ++i ) if ( !Files ().ContainsData ( SOFTWARE_UPGRADES [i].name ) ) Give ( SOFTWARE_UPGRADES [i].name, SOFTWARE_UPGRADES [i].TYPE );
		std::vector <std::string> before;
		for ( size_t i = 0; i < Files ().GetDataSize (); ++i ) if ( Files ().GetDataFile (i) ) before.push_back ( Files ().GetDataFile (i)->title );
		for ( int i = 0; i < 50; ++i ) { Robbed (); breakin.Leave (); }
		int missing = 0, tools = 0;
		for ( size_t i = 0; i < before.size (); ++i ) {
			bool spare = false;
			for ( int j = 0; j < 8; ++j ) spare = spare || before [i] == SPARES [j];
			if ( !spare ) ++tools;
			if ( !spare && !Files ().ContainsData ( before [i].c_str () ) ) ++missing;
		}
		printf ( "Driver: check breakin jobs %d tools missing of %s\n", missing, tools >= 40 ? "40 or more" : "too few" );
	}

}

static void BreakInCheck ( char const *step )
{

	BreakIn &breakin = TheBreakIn ();
	if ( strcmp ( step, "window" ) == 0 ) {
		Ready ( 8 );
		game->SetGameSpeed ( GAMESPEED_FAST );
		breakin.Begin ( Trail::DrawAgent (), Companies () [0]->name );
	}
	else if ( strcmp ( step, "windowed" ) == 0 )
		printf ( "Driver: check breakin windowed %s, %s\n", HasWindow () ? "window" : "no window", breakin.Running () ? ( game->GameSpeed () == GAMESPEED_NORMAL ? "normal speed" : "too fast" ) : LineName () );
	else if ( strcmp ( step, "close" ) == 0 ) SvbRemoveTask ( SvbLookupPID ( Task ( "Intruder" ) ) );
	else if ( strcmp ( step, "press" ) == 0 ) {
		char name [64];
		UplinkSnprintf ( name, sizeof ( name ), "intruder_cut %d 0", SvbLookupPID ( Task ( "Intruder" ) ) );
		if ( EclGetButton ( name ) ) EclGetButton ( name )->MouseUp ();
	}
	else if ( strncmp ( step, "prepare:", 8 ) == 0 ) {
		Knock ();
		while ( breakin.Running () && breakin.Step () < atoi ( step + 8 ) ) Wait ( 1 );
		printf ( "Driver: check breakin prepare %d\n", breakin.Step () );
	}
	else if ( strcmp ( step, "show" ) == 0 )
		printf ( "Driver: check breakin show %s, %s, %d visits, trail %s\n", breakin.Running () ? "somebody" : "nobody", LineName (), (int) breakin.Visits ().size (), TheTrail ().Open () ? "open" : "closed" );
	else if ( strncmp ( step, "take-", 5 ) == 0 || strcmp ( step, "open" ) == 0 || strcmp ( step, "free" ) == 0 || strcmp ( step, "owner" ) == 0 || strcmp ( step, "list" ) == 0 || strcmp ( step, "running" ) == 0 || strcmp ( step, "jobs" ) == 0 ) BreakInTakes ( step );
	else BreakInCourse ( step );

}

// ============================================================================
// PC Secure and the decoy

static char const *const SECURE [] = { "PC_Firewall", "PC_Vault", "PC_TraceBack" };

static void Without ()												// The three programs, the panel and what the player has switched
{

	for ( size_t i = 0; i < Files ().GetDataSize (); ++i ) {
		Data const *file = Files ().GetDataFile (i);
		if ( file && ( strcmp ( file->title, SECURE [0] ) == 0 || strcmp ( file->title, SECURE [1] ) == 0 || strcmp ( file->title, SECURE [2] ) == 0 || BreakIn::IsDecoy ( file ) ) ) Files ().RemoveDataFile (i);
	}
	TheBreakIn ().firewall = TheBreakIn ().traceback = true;
	TheBreakIn ().fooled.clear ();

}

static void Panel ( bool on )
{

	Gateway *gateway = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
	if ( on ) {
		if ( !gateway->HasHUDUpgrade ( HUDUPGRADE_PCSECURE ) ) gateway->GiveHUDUpgrade ( HUDUPGRADE_PCSECURE );
		gateway->HUDActivate ( HUDUPGRADE_PCSECURE );
	}
	else gateway->HUDDeactivate ( HUDUPGRADE_PCSECURE );

}

static void Install ( int wall, int vault, int trace )
{

	Files ().setSize ( 200 );
	Without ();
	int const versions [] = { wall, vault, trace };
	for ( int i = 0; i < 3; ++i ) if ( versions [i] ) {
		Data *file = Program ( SECURE [i], 1 );
		file->version = (float) versions [i];
		Files ().insert ( file );
	}

}

static bool Buy ( char const *title )								// In the shop, with its own button
{

	Computer *comp = game->GetWorld ()->GetComputer ( NAME_UPLINKINTERNALSERVICES );
	CompanyUplink *shop = (CompanyUplink *) game->GetWorld ()->GetCompany ( comp->companyname );
	RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();
	Go ( comp->ip );
	for ( size_t i = 0; i < comp->screens.size (); ++i )
		if ( comp->screens.valid (i) && comp->screens.get (i)->GetOBJECTID () == OID_GENERICSCREEN && ( (GenericScreen *) comp->screens.get (i) )->SCREEN_TYPE == SCREEN_SWSALESSCREEN ) { remote->RunScreen ( (int) i, comp ); break; }
	int const before = Me ()->GetBalance ();
	for ( int i = 0; shop->GetSWUpgrade (i); ++i ) if ( strcmp ( shop->GetSWUpgrade (i)->title, title ) == 0 ) {
		SWSalesScreenInterface::currentselect = i;
		SWSalesScreenInterface::currentversion = 1;
		SWSalesScreenInterface::AcceptClick ( NULL );
		break;
	}
	bool const paid = Me ()->GetBalance () < before;
	Leave ();
	return paid;

}

static Agent *OfRating ( int rating )
{

	static Agent *last = NULL;										// Gets its own rating back, or nobody is left to draw in the end
	static int own = 0;
	if ( last ) last->rating.uplinkrating = own;
	last = Trail::DrawAgent ();
	UplinkAssert ( last );
	own = last->rating.uplinkrating;
	last->rating.uplinkrating = rating;
	return last;

}

static int Course ( Agent *agent )									// Percent of 1 if the name was known: 0 = never, 1 = too late, 2 = before anything was taken
{

	BreakIn &breakin = TheBreakIn ();
	breakin.Begin ( agent, Companies () [0]->name );
	bool early = false;
	while ( breakin.Running () ) {
		if ( breakin.Step () != BreakIn::TAKES && breakin.Traced () ) early = true;
		Wait ( 1 );
	}
	return early ? 2 : breakin.traced ? 1 : 0;

}

static void SecureParts ( char const *step )
{

	BreakIn &breakin = TheBreakIn ();

	if ( strcmp ( step, "shop" ) == 0 ) {
		for ( int i = 0; i < NUM_STARTINGSOFTWAREUPGRADES; ++i ) {
			ComputerUpgrade const &sold = SOFTWARE_UPGRADES [i];
			if ( strcmp ( sold.name, "HUD_PcSecure" ) == 0 || strcmp ( sold.name, "Decoy_Maker" ) == 0 || Has ( std::vector <std::string> ( SECURE, SECURE + 3 ), sold.name ) )
				printf ( "Driver: check secure row %s %d;%d credits, %d GB\n", sold.name, sold.data, sold.cost, sold.size );
		}
		SetMoney ( 200000 );
		Files ().setSize ( 200 );
		int without = 0, with = 0;
		for ( int i = 0; i < 3; ++i ) if ( Buy ( SECURE [i] ) ) ++without;
		Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->AdjustRAM ();
		Buy ( "HUD_PcSecure" );
		Panel ( true );												// A small gateway may have no RAM for it
		for ( int i = 0; i < 3; ++i ) if ( Buy ( SECURE [i] ) && Files ().get ( SECURE [i] ) ) ++with;
		printf ( "Driver: check secure shop without the panel %s, with it %s\n", without ? "sold" : "refused", with == 3 ? "sold" : "refused" );
	}
	else if ( strcmp ( step, "memory" ) == 0 ) {
		static char const *const names [] = { "without programs", "with programs", "without the panel" };
		for ( int i = 0; i < 3; ++i ) {
			Install ( i ? 1 : 0, i ? 1 : 0, i ? 1 : 0 );
			Panel ( i != 2 );
			breakin.Begin ( OfRating ( 7 ), Companies () [0]->name );
			Wait ( 1 );
			printf ( "Driver: check secure memory %s: lock %d, firewall %d, vault %d, trace %s\n", names [i], BreakIn::Lock (), breakin.Firewall (), BreakIn::VaultSize (), breakin.TraceDone () >= 0.0f ? "yes" : "no" );
			breakin.Leave ();
		}
		Panel ( true );
	}
	else if ( strcmp ( step, "seconds" ) == 0 ) {
		printf ( "Driver: check secure seconds" );
		for ( int i = 0; i < 5; ++i ) {
			Install ( i > 1 ? i - 1 : 0, 0, 0 );
			Panel ( i > 0 );
			int least = 1000;
			for ( int j = 0; j < 300; ++j ) {
				breakin.Begin ( OfRating ( 7 ), Companies () [0]->name );
				least = std::min ( least, breakin.seconds [2] );
				breakin.Leave ();
			}
			printf ( " %d", least );
		}
		printf ( "\n" );
		Panel ( true );
	}
	else if ( strcmp ( step, "odds" ) == 0 || strcmp ( step, "good" ) == 0 ) {
		bool const good = strcmp ( step, "good" ) == 0;
		for ( int i = 0; i < 3; ++i ) {
			Install ( good ? 2 : 0, 0, i + 1 );
			int known = 0, early = 0;
			for ( int j = 0; j < ( good ? 300 : 1000 ); ++j ) {
				int const result = Course ( OfRating ( 7 + i * 3 ) );
				if ( result ) ++known;
				if ( result == 2 ) ++early;
			}
			if ( good )	printf ( "Driver: check secure good %d%% at %d\n", early * 100 / 300, 7 + i * 3 );
			else		printf ( "Driver: check secure odds %d: %d%%\n", 7 + i * 3, known / 10 );
		}
	}
	else if ( strcmp ( step, "cut" ) == 0 ) {
		Install ( 3, 0, 1 );
		for ( int i = 0; i < 2; ++i ) {
			TheTrail ().Forget ();
			Agent *agent = OfRating ( 7 );
			int const before = (int) Files ().NumDataFiles ();
			breakin.Begin ( agent, Companies () [0]->name );
			Wait ( i ? 91 : 85 );
			std::string const name = breakin.Name ();
			bool const cut = breakin.Running () && breakin.CutLine ();
			if ( !TheTrail ().Open () )	printf ( "Driver: check secure cut %s: trail closed, %s\n", cut ? "too early" : "not there", name.empty () ? "no name" : "name" );
			else printf ( "Driver: check secure cut %s: trail open, %s and %s, %s\n", cut ? "in time" : "not there", name == agent->handle ? "name" : "wrong name",
						  TheTrail ().Home () == agent->localhost && Me ()->HasLink ( agent->localhost ) ? "address" : "no address", (int) Files ().NumDataFiles () == before ? "nothing taken" : "something is gone" );
		}
	}
	else if ( strcmp ( step, "off" ) == 0 ) {
		Install ( 2, 0, 1 );
		int wall [2];
		bool trace [2];
		for ( int i = 0; i < 2; ++i ) {
			breakin.Begin ( OfRating ( 7 ), Companies () [0]->name );
			Wait ( 5 );
			wall [i] = breakin.Firewall ();
			trace [i] = breakin.TraceDone () > 0.0f && Task ( "PC_TraceBack" );
			breakin.Leave ();
			breakin.Switch ( true );
			breakin.Switch ( false );
		}
		printf ( "Driver: check secure off firewall %d %d, trace %s %s\n", wall [0], wall [1], trace [0] ? "yes" : "no", trace [1] ? "yes" : "no" );
	}
	else if ( strcmp ( step, "unlock" ) == 0 ) {
		char const *const LETTER = "Look after your gateway";
		Affairs &affairs = TheAffairs ();
		affairs.Clear ();
		Me ()->rating.SetUplinkRating ( 6 );
		affairs.Explain ();
		for ( int day = 0; day < 20; ++day ) game->GetWorld ()->date.AdvanceDay ( 1 );
		int const mails = CountSubject ( LETTER );
		if ( Affairs::Unlocked ( Affairs::BREAKIN ) ) printf ( "Driver: check secure unlock already at 6\n" );
		Me ()->rating.SetUplinkRating ( 7 );
		for ( int i = 0; i < 3; ++i ) affairs.Explain ();
		int const last = LastSubject ( LETTER );
		std::string const text = last == -1 ? "" : Me ()->messages.get ( last )->GetBody ();
		printf ( "Driver: check secure unlock %d mail, %s", CountSubject ( LETTER ) - mails, Speaks ( text.c_str (), "HUD_PcSecure, 15000 credits" ) ? "HUD_PcSecure 15000" : "no offer" );
		for ( int day = 1; day <= 10; ++day ) {
			game->GetWorld ()->date.AdvanceDay ( 1 );
			if ( day >= 9 ) printf ( ", day %d %s", day, Affairs::Unlocked ( Affairs::BREAKIN ) ? "open" : "locked" );
		}
		printf ( "\n" );
	}

}

static std::string Kind ()											// Of what they would take
{

	std::string const what = BreakIn::Takes ();
	return what.substr ( 0, what.find ( ';' ) );

}

static void SecureFiles ( char const *step )
{

	BreakIn &breakin = TheBreakIn ();
	std::vector <Company *> const companies = Companies ();
	Bare ();
	Panel ( true );
	breakin.Update ();												// The letter about the last decoy

	if ( strncmp ( step, "vault:", 6 ) == 0 ) {
		int const version = atoi ( step + 6 ), places = version * 4;
		Install ( 0, version, 0 );
		SetMoney ( 200000 );
		for ( int i = 0; i < places + 2; ++i ) {
			char title [32];
			UplinkSnprintf ( title, sizeof ( title ), "Records %d", 100 + i );
			Stolen ( title, companies [1]->name );
		}
		int inside = 0, taken = 0;
		bool refused = false;
		for ( int i = 0; i < places + 2; ++i ) {
			char title [32];
			UplinkSnprintf ( title, sizeof ( title ), "Records %d", 100 + i );
			if ( BreakIn::Protect ( Files ().get ( title ) ) ) ++inside;
			else refused = true;
		}
		for ( int i = 0; i < 200; ++i ) {
			std::string const what = BreakIn::Takes ();
			if ( what.compare ( 0, 6, "files;" ) != 0 ) ++taken;		// The two outside are there for them
			for ( int j = 0; j < places; ++j ) {
				char title [32];
				UplinkSnprintf ( title, sizeof ( title ), "Records %d", 100 + j );
				if ( what.find ( title ) != std::string::npos ) ++taken;
			}
		}
		printf ( "Driver: check secure vault:%d %d places, the next %s, %d of 200 from the vault\n", version, inside, refused ? "refused" : "taken", taken );
	}
	else if ( strcmp ( step, "gateway" ) == 0 ) {
		Install ( 1, 1, 1 );
		for ( int i = 0; i < 3; ++i ) Stolen ( i == 0 ? "Records 1" : i == 1 ? "Records 2" : "Records 3", companies [i + 1]->name );
		BreakIn::Protect ( Files ().get ( "Records 1" ) );
		BreakIn::Protect ( Files ().get ( "Records 3" ) );
		int const before = BreakIn::Vaulted ();
		Gateway *gateway = Me ()->GetGateway ( GATEWAYSTATUS_FILES );
		gateway->ExchangeGateway ( game->GetWorld ()->gatewaydefs.get (4) );
		gateway->ExchangeGatewayComplete ();
		printf ( "Driver: check secure gateway vault %d then %d, panel %s, firewall %d\n", before, BreakIn::Vaulted (), BreakIn::HasPanel () ? "yes" : "no", breakin.Firewall () );
	}
	else if ( strcmp ( step, "room" ) == 0 ) {
		Without ();
		int const before = (int) Files ().NumDataFiles ();
		while ( Files ().FindValidPlacement ( 1 ) != -1 ) Stolen ( "Records", companies [1]->name );
		int const full = (int) Files ().NumDataFiles ();
		char const *problem = BreakIn::MakeDecoy ();
		printf ( "Driver: check secure room %s, %s\n", problem ? "no room" : "made", full > before && (int) Files ().NumDataFiles () == full ? "nothing lost" : "something is different" );
		Bare ();
	}
	else if ( strcmp ( step, "one" ) == 0 ) {
		Without ();
		game->GetInterface ()->GetTaskManager ()->RunSoftware ( "Decoy_Maker", 1.0f );
		DecoyMaker *tool = (DecoyMaker *) Task ( "Decoy_Maker" );
		if ( tool ) tool->Start ();
		char const *problem = BreakIn::MakeDecoy ();
		int decoys = 0;
		for ( size_t i = 0; i < Files ().GetDataSize (); ++i ) if ( BreakIn::IsDecoy ( Files ().GetDataFile (i) ) ) ++decoys;
		printf ( "Driver: check secure one %s, %d decoy\n", problem ? "refused" : "made", decoys );
	}
	else {
		Install ( 0, 0, 0 );
		for ( int i = 0; i < 3; ++i ) Stolen ( i == 0 ? "Records 1" : i == 1 ? "Records 2" : "Records 3", companies [i + 1]->name );
		companies [1]->SetOpinion ( 0 );
		char const *problem = BreakIn::MakeDecoy ();
		if ( strcmp ( step, "decoy" ) == 0 ) {
			int const before = (int) Files ().NumDataFiles ();
			std::string const kind = Kind ();
			Course ( OfRating ( 7 ) );
			printf ( "Driver: check secure decoy %s, %s, %s\n", problem ? "not made" : "made", kind.c_str (), companies [1]->opinion == 0 && (int) Files ().NumDataFiles () == before ? "nothing else" : "more" );
		}
		else if ( strcmp ( step, "reports" ) == 0 ) {
			char const *const LETTER = "The decoy has arrived";
			int const mails = CountSubject ( LETTER );
			Agent *agent = OfRating ( 7 );
			Course ( agent );
			int count [2];
			for ( int i = 0; i < 2; ++i ) {
				game->GetWorld ()->date.AdvanceHour ( i ? 2 : 5 );
				breakin.Update ();
				count [i] = CountSubject ( LETTER ) - mails;
			}
			int const last = LastSubject ( LETTER );
			bool const right = last != -1 && Speaks ( Me ()->messages.get ( last )->GetBody (), agent->localhost ) && TheTrail ().Home () == agent->localhost && Me ()->HasLink ( agent->localhost );
			printf ( "Driver: check secure reports after 5 hours %d, after 7 hours %d, %s\n", count [0], count [1], right ? "the address of their computer" : "no address" );
		}
		else if ( strcmp ( step, "again" ) == 0 ) {
			Agent *agent = OfRating ( 7 ), *other = agent;
			for ( int i = 0; i < 1000 && other == agent; ++i ) other = OfRating ( 7 );
			Course ( agent );
			std::string seen [3];
			for ( int i = 0; i < 3; ++i ) {
				if ( i == 2 ) {
					game->GetWorld ()->date.AdvanceDay ( 65 );
					breakin.Update ();
				}
				breakin.Begin ( i == 1 ? other : agent, companies [0]->name );
				seen [i] = Kind ();
				breakin.Leave ();
			}
			printf ( "Driver: check secure again same %s, another %s, same after 65 days %s\n", seen [0].c_str (), seen [1].c_str (), seen [2].c_str () );
		}
	}

}

static void SecureCheck ( char const *step )
{

	BreakIn &breakin = TheBreakIn ();
	if ( strcmp ( step, "equip" ) == 0 ) {
		Ready ( 8 );
		Bare ();
		Panel ( true );
		Install ( 2, 1, 2 );
		for ( int i = 0; i < 3; ++i ) Stolen ( i == 0 ? "Records 1" : i == 1 ? "Records 2" : "Records 3", Companies () [i + 1]->name );
		BreakIn::Protect ( Files ().get ( "Records 2" ) );
	}
	else if ( strcmp ( step, "attack" ) == 0 ) breakin.Begin ( OfRating ( 7 ), Companies () [0]->name );
	else if ( strcmp ( step, "panel" ) == 0 ) {
		bool const open = game->GetInterface ()->GetLocalInterface ()->InScreen () == SCREEN_PCSECURE;
		static char const *const parts [] = { "pcsecure_firewall", "pcsecure_traceback", "pcsecure_vault" };
		int count = 0;
		for ( int i = 0; i < 3; ++i ) if ( EclGetButton ( parts [i] ) && strstr ( EclGetButton ( parts [i] )->caption, " v" ) ) ++count;
		std::string icon = "none";
		for ( int i = 0; i < 8; ++i ) if ( HUDInterface::hudUpgrades [i].number == HUDUPGRADE_PCSECURE ) icon = HUDInterface::hudUpgrades [i].buttonFilename;
		printf ( "Driver: check secure panel %s, icon %s, %s, %d parts\n", open ? "open" : "closed", icon.substr ( icon.rfind ( '/' ) + 1 ).c_str (), open ? EclGetButton ( "pcsecure_who" )->caption : "nothing", count );
	}
	else if ( strcmp ( step, "prepare" ) == 0 ) {
		Ready ( 8 );
		SecureCheck ( "equip" );
		BreakIn::Protect ( Files ().get ( "Records 3" ) );
		BreakIn::MakeDecoy ();
		Course ( OfRating ( 7 ) );
		breakin.Switch ( true );
	}
	else if ( strcmp ( step, "show" ) == 0 ) {
		int decoys = 0;
		for ( size_t i = 0; i < Files ().GetDataSize (); ++i ) if ( BreakIn::IsDecoy ( Files ().GetDataFile (i) ) ) ++decoys;
		printf ( "Driver: check secure show firewall %s, trace %s, vault %d, panel %s, %d fooled, %d decoy\n", breakin.IsOn ( true ) ? "on" : "off", breakin.IsOn ( false ) ? "on" : "off", BreakIn::Vaulted (), BreakIn::HasPanel () ? "yes" : "no", breakin.Fooled (), decoys );
	}
	else {
		Ready ( 8 );
		if ( strncmp ( step, "vault:", 6 ) == 0 || strcmp ( step, "gateway" ) == 0 || strcmp ( step, "decoy" ) == 0 || strcmp ( step, "reports" ) == 0 || strcmp ( step, "again" ) == 0 || strcmp ( step, "room" ) == 0 || strcmp ( step, "one" ) == 0 ) SecureFiles ( step );
		else SecureParts ( step );
	}

}

// ============================================================================
// The Terminal Server

static void Terminal ( bool on )
{

	Gateway *gateway = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
	if ( on ) {
		if ( !gateway->HasHUDUpgrade ( HUDUPGRADE_TERMINAL ) ) gateway->GiveHUDUpgrade ( HUDUPGRADE_TERMINAL );
		gateway->HUDActivate ( HUDUPGRADE_TERMINAL );
	}
	else gateway->HUDDeactivate ( HUDUPGRADE_TERMINAL );

}

static Gateway *Number ( int number )								// Makes them until there are enough
{

	while ( (int) Me ()->gateways.size () <= number ) generateAuxiliaryGateway ( 1, Me () );
	return Me ()->gateways.get ( number );

}

static int IndexOf ( Gateway *gateway, char const *title )
{

	for ( size_t i = 0; i < gateway->databank.GetDataSize (); ++i ) if ( gateway->databank.GetDataFile (i) && strcmp ( gateway->databank.GetDataFile (i)->title, title ) == 0 ) return (int) i;
	return -1;

}

static char const *Where ( char const *title )						// Of the first two gateways
{

	bool const here = IndexOf ( Number (0), title ) != -1, there = IndexOf ( Number (1), title ) != -1;
	return here && there ? "twice" : here ? "here" : there ? "there" : "nowhere";

}

static void Big ( char const *title, int size )
{

	Data *file = Program ( title, size );
	file->version = 3.0f;
	file->SetContents ( "What is written in it" );
	Files ().insert ( file );
	file->SetVault ( true );

}

static int Astray ()												// Tasks that are not on exactly one gateway
{

	int wrong = 0;
	for ( int bit = 1; bit < GATEWAYSTATUS_ALL; bit <<= 1 ) {
		int count = 0;
		for ( int i = 0; i < (int) Me ()->gateways.size (); ++i ) if ( Me ()->gateways.get (i)->status & bit ) ++count;
		if ( count != 1 ) ++wrong;
	}
	return wrong;

}

static void TerminalRefuses ()
{

	BreakIn &breakin = TheBreakIn ();
	static char const *const cases [] = { "running", "room", "visitor", "second", "same" };
	for ( int i = 0; i < 5; ++i ) {
		Bare ();
		Stolen ( "Records 1", Companies () [0]->name );
		Stolen ( "Records 2", Companies () [0]->name );
		char const *title = "Records 1";
		int const second = (int) Number (1)->databank.GetSize ();
		if ( i == 0 ) {
			title = "File_Copier";
			if ( IndexOf ( Number (0), title ) == -1 ) Give ( title, SOFTWARETYPE_FILEUTIL );
			game->GetInterface ()->GetTaskManager ()->RunSoftware ( title, 1.0f );
		}
		if ( i == 1 ) while ( Number (1)->databank.FindValidPlacement ( 1 ) != (size_t) -1 ) Number (1)->databank.insert ( Program ( "Filler", 1 ) );
		if ( i == 2 ) breakin.Begin ( Trail::DrawAgent (), Companies () [0]->name );
		if ( i == 3 ) breakin.Move ( Number (0), IndexOf ( Number (0), "Records 2" ), Number (1) );
		int const before = (int) Files ().NumDataFiles ();
		std::string const problem = breakin.Move ( Number (0), IndexOf ( Number (0), title ), Number ( i == 4 ? 0 : 1 ) );
		printf ( "Driver: check terminal refuse %s: %s, %s\n", cases [i], problem.c_str (), (int) Files ().NumDataFiles () == before && IndexOf ( Number (0), title ) != -1 && ( i == 0 || IndexOf ( Number (1), title ) == -1 ) ? "all there" : "something is lost" );
		if ( i == 0 && Task ( "File_Copier" ) ) SvbRemoveTask ( SvbLookupPID ( Task ( "File_Copier" ) ) );
		if ( i == 1 ) Number (1)->databank.Format ( true );
		if ( i == 1 ) Number (1)->databank.setSize ( second );
		if ( i == 2 ) breakin.Leave ();
		breakin.Stop ( "" );
	}

}

static void TerminalWaits ()
{

	BreakIn &breakin = TheBreakIn ();
	Stolen ( "Records 1", Companies () [0]->name );
	breakin.Move ( Number (0), IndexOf ( Number (0), "Records 1" ), Number (1) );
	breakin.Begin ( Trail::DrawAgent (), Companies () [0]->name );
	Wait ( 5 );
	char const *const with = Where ( "Records 1" );
	breakin.Leave ();
	Wait ( 1 );
	printf ( "Driver: check terminal waits with a visitor %s, without %s\n", with, Where ( "Records 1" ) );
	Number (1)->databank.RemoveDataFile ( IndexOf ( Number (1), "Records 1" ) );

	Stolen ( "Records 1", Companies () [0]->name );
	breakin.Move ( Number (0), IndexOf ( Number (0), "Records 1" ), Number (1) );
	Number (0)->databank.RemoveDataFile ( IndexOf ( Number (0), "Records 1" ) );
	Wait ( 5 );
	printf ( "Driver: check terminal waits deleted: %s\n", breakin.moving.empty () && strcmp ( Where ( "Records 1" ), "nowhere" ) == 0 ? "nothing moves" : "something moves" );

	Stolen ( "Records 1", Companies () [0]->name );
	breakin.Move ( Number (0), IndexOf ( Number (0), "Records 1" ), Number (1) );
	while ( Number (1)->databank.FindValidPlacement ( 1 ) != (size_t) -1 ) Number (1)->databank.insert ( Program ( "Filler", 1 ) );
	Wait ( 5 );
	printf ( "Driver: check terminal waits full: %s %s\n", breakin.moving.empty () ? "stays" : "still moves", Where ( "Records 1" ) );
	int const size = (int) Number (1)->databank.GetSize ();
	Number (1)->databank.Format ( true );
	Number (1)->databank.setSize ( size );

}

static void TerminalCheck ( char const *step )
{

	BreakIn &breakin = TheBreakIn ();

	if ( strncmp ( step, "equip:", 6 ) == 0 ) {
		int const count = atoi ( step + 6 );
		if ( count == 1 ) {
			Ready ( 8 );
			Bare ();
			Files ().setSize ( 40 );
			Stolen ( "Records 1", Companies () [0]->name );
		}
		Terminal ( true );
		Number ( count - 1 );
	}
	else if ( strcmp ( step, "lines" ) == 0 ) {						// About 32 letters fit into the panel at 1024x768, a longer line pushes the last one out
		Gateway *gateway = Number (0);
		int const status = gateway->status;
		std::string const ip = gateway->outsideip;
		size_t longest = 0;
		strcpy ( gateway->outsideip, "255.255.255.255" );
		gateway->GiveHUDUpgrade ( HUDUPGRADE_CPPCLIENT );
		gateway->databank.setSize ( 128 );
		Big ( "Thing", 100 );
		for ( int i = 0; i < 64; ++i ) {
			gateway->status = i;
			( (TerminalInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen () )->ShowGateways ();
			std::istringstream text ( EclGetButton ( "terminal_details 0" )->caption );
			std::string line;
			while ( std::getline ( text, line ) ) longest = std::max ( longest, line.size () );
		}
		gateway->status = status;
		strcpy ( gateway->outsideip, ip.c_str () );
		printf ( "Driver: check terminal lines %d letters\n", (int) longest );
	}
	else if ( strcmp ( step, "panel" ) == 0 ) {
		bool const open = game->GetInterface ()->GetLocalInterface ()->InScreen () == SCREEN_TERMINAL;
		int count = 0;
		for ( int i = 0; i < 6; ++i ) {
			char name [32];
			UplinkSnprintf ( name, sizeof ( name ), "terminal_details %d", i );
			if ( EclGetButton ( name ) && strstr ( EclGetButton ( name )->caption, "Nobody is connected" ) ) ++count;
		}
		std::string icon = "none";
		for ( int i = 0; i < 8; ++i ) if ( HUDInterface::hudUpgrades [i].number == HUDUPGRADE_TERMINAL ) icon = HUDInterface::hudUpgrades [i].buttonFilename;
		printf ( "Driver: check terminal panel %s, icon %s, %d %s\n", open ? "open" : "closed", icon.substr ( icon.rfind ( '/' ) + 1 ).c_str (), count, count == 1 ? "gateway" : "gateways" );
	}
	else if ( strcmp ( step, "click" ) == 0 ) {
		for ( int i = 0; i < 20; ++i ) {
			char name [32];
			UplinkSnprintf ( name, sizeof ( name ), "terminal_row %d", i );
			if ( EclGetButton ( name ) && strstr ( EclGetButton ( name )->caption, "Records 1" ) ) {
				EclGetButton ( name )->MouseUp ();
				break;
			}
		}
		if ( EclGetButton ( "terminal_gateway 1" ) ) EclGetButton ( "terminal_gateway 1" )->MouseUp ();
	}
	else if ( strcmp ( step, "clicked" ) == 0 || strcmp ( step, "arrive" ) == 0 ) {
		if ( *step == 'a' ) Wait ( 700 );
		printf ( "Driver: check terminal %s Records 1 %s\n", step, Where ( "Records 1" ) );
	}
	else if ( strcmp ( step, "show" ) == 0 )
		printf ( "Driver: check terminal show %s on its way from %d to %d\n", breakin.moving.empty () ? "nothing" : breakin.moving.c_str (), breakin.from, breakin.to );
	else {

		Ready ( 8 );
		Bare ();
		SetMoney ( 200000 );
		Files ().setSize ( 200 );

		if ( strcmp ( step, "prepare" ) == 0 ) {
			Terminal ( true );
			Files ().insert ( Program ( "Records 1", 2 ) );
			breakin.Move ( Number (0), IndexOf ( Number (0), "Records 1" ), Number (1) );
			breakin.arrives.AdvanceSecond ( 600 );					// Quitting takes some seconds too
		}
		else if ( strcmp ( step, "shop" ) == 0 ) {
			for ( int i = 0; i < NUM_STARTINGSOFTWAREUPGRADES; ++i ) if ( strcmp ( SOFTWARE_UPGRADES [i].name, "HUD_TerminalServer" ) == 0 )
				printf ( "Driver: check terminal shop type %d, %d credits, %d GB", SOFTWARE_UPGRADES [i].TYPE, SOFTWARE_UPGRADES [i].cost, SOFTWARE_UPGRADES [i].size );
			bool const bought = Buy ( "HUD_TerminalServer" ) && Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->HasHUDUpgrade ( HUDUPGRADE_TERMINAL );
			CompanyUplink *shop = (CompanyUplink *) game->GetWorld ()->GetCompany ( game->GetWorld ()->GetComputer ( NAME_UPLINKINTERNALSERVICES )->companyname );
			shop->GenerateUpgrades ();
			bool listed = false;
			for ( int i = 0; shop->GetSWUpgrade (i); ++i ) listed = listed || strcmp ( shop->GetSWUpgrade (i)->title, "HUD_TerminalServer" ) == 0;
			printf ( ", %s, %s\n", bought ? "bought" : "not bought", listed ? "still in the list" : "no longer in the list" );
		}
		else if ( strcmp ( step, "move" ) == 0 ) {
			Terminal ( true );
			Big ( "Thing", 3 );
			breakin.Move ( Number (0), IndexOf ( Number (0), "Thing" ), Number (1) );
			Wait ( 2 );
			char const *const early = Where ( "Thing" );
			Wait ( 1 );
			char const *const late = Where ( "Thing" );
			Data const *file = Number (1)->databank.get ( "Thing" );
			bool const same = file && file->version == 3.0f && file->size == 3 && file->contents && strcmp ( file->contents, "What is written in it" ) == 0 && !file->vault;
			printf ( "Driver: check terminal move 3 GB: after 2 seconds %s, after 3 %s, %s\n", early, late, same ? "the same" : "changed" );
		}
		else if ( strcmp ( step, "refuse" ) == 0 )	TerminalRefuses ();
		else if ( strcmp ( step, "waits" ) == 0 )	TerminalWaits ();
		else if ( strcmp ( step, "line" ) == 0 ) {
			while ( Me ()->gateways.size () > 1 ) Me ()->gateways.get (1)->Nuke ( false );
			static char const *const names [] = { "1 gateway", "2 gateways", "without the panel" };
			for ( int i = 0; i < 3; ++i ) {
				if ( i ) Number (1);
				Terminal ( i != 2 );
				breakin.cut = false;
				breakin.Begin ( Trail::DrawAgent (), Companies () [0]->name );
				breakin.CutLine ();
				bool const open = Dial ();
				printf ( "Driver: check terminal line %s: %s%s\n", names [i], LineName (), open == ( i == 1 ) ? "" : ", but not for the player" );
			}
			breakin.cut = false;
			Terminal ( true );
		}
		else if ( strcmp ( step, "tasks" ) == 0 ) {
			Number (2);
			Me ()->ChangeGatewayStatusMask ( GATEWAYSTATUS_FILES | GATEWAYSTATUS_PURCHASES, 1 );
			int wrong = 0;
			for ( int i = 0; i < 100; ++i ) {
				Gateway *source = Number ( i % 3 ), *target = Number ( ( i + 1 ) % 3 );
				for ( size_t j = 0; j < source->databank.GetDataSize (); ++j ) if ( source->databank.GetDataFile (j) ) {
					breakin.Move ( source, (int) j, target );
					break;
				}
				Wait ( 10 );
				breakin.Begin ( Trail::DrawAgent (), Companies () [0]->name );
				breakin.CutLine ();
				wrong += Astray ();
			}
			Number (1)->Nuke ( false );
			printf ( "Driver: check terminal tasks %d wrong, %d wrong after the loss\n", wrong, Astray () );
		}
		else if ( strcmp ( step, "visits" ) == 0 ) {
			breakin.visits.clear ();
			Number (1);
			for ( int i = 0; i < 3; ++i ) {
				Me ()->ChangeGatewayStatusMask ( GATEWAYSTATUS_FILES, i == 2 ? 1 : 0 );
				breakin.Begin ( Trail::DrawAgent (), Companies () [0]->name );
				breakin.CutLine ();
			}
			Me ()->ChangeGatewayStatusMask ( GATEWAYSTATUS_FILES, 0 );
			int count [6];
			for ( int i = 0; i < 3; ++i ) {
				if ( i ) game->GetWorld ()->date.AdvanceDay ( i == 1 ? 25 : 10 );
				Wait ( 5 );
				count [i * 2] = breakin.VisitsOf ( Number (0) );
				count [i * 2 + 1] = breakin.VisitsOf ( Number (1) );
			}
			printf ( "Driver: check terminal visits %d and %d, after 25 days %d and %d, after 35 days %d and %d\n", count [0], count [1], count [2], count [3], count [4], count [5] );
		}
		else if ( strcmp ( step, "lost" ) == 0 ) {
			Stolen ( "Records 1", Companies () [0]->name );
			breakin.Move ( Number (0), IndexOf ( Number (0), "Records 1" ), Number (1) );
			Number (1)->Nuke ( false );
			Wait ( 5 );
			printf ( "Driver: check terminal lost target: file %s\n", breakin.moving.empty () ? Where ( "Records 1" ) : "still on its way" );
			Number (1)->databank.insert ( Program ( "Thing", 1 ) );
			std::string const problem = breakin.Move ( Number (1), IndexOf ( Number (1), "Thing" ), Number (0) );
			Number (1)->Nuke ( false );
			Wait ( 5 );
			printf ( "Driver: check terminal lost source: %s\n", problem.empty () && breakin.moving.empty () && strcmp ( Where ( "Thing" ), "nowhere" ) == 0 ? "nothing moves" : "something moves" );
		}
		else printf ( "Driver: check target terminal %s is unknown\n", step );

	}

}

// ============================================================================
// Fake servers and Traceroute

static Doubles &TheDoubles ()
{

	return game->GetWorld ()->plotgenerator.doubles;

}

static Computer *IpOf ( std::string const &ip )
{

	VLocation *vl = ip.empty () ? NULL : game->GetWorld ()->GetVLocation ( ip.c_str () );
	return vl ? vl->GetComputer () : NULL;

}

static std::string firstdouble;									// Address of the last one

static Mission *DoubleJob ( int TYPE, bool mainframe = false )		// Accepted, with a fake server
{

	World *world = game->GetWorld ();
	Computer *target = NULL;
	Company *employer = NULL;
	for ( int i = 0; i < 1000; ++i ) {
		target = WorldGenerator::GetRandomComputer ( mainframe ? COMPUTER_TYPE_CENTRALMAINFRAME : COMPUTER_TYPE_INTERNALSERVICESMACHINE, "Uplink" );
		employer = Companies () [0];
		if ( Relations::Ordinary ( world->GetCompany ( target->companyname ) ) && !PlotGenerator::IsPlotCompany ( target->companyname ) && strcmp ( target->companyname, employer->name ) != 0 ) break;
	}
	Mission *mission = TYPE == MISSION_STEALFILE ? MissionGenerator::Generate_StealSingleFile ( employer, target, 4 ) :
					   TYPE == MISSION_DESTROYFILE ? MissionGenerator::Generate_DestroySingleFile ( employer, target, 4 ) :
					   TYPE == MISSION_PLANTFILE ? MissionGenerator::Generate_PlantFile ( employer, target, 4 ) :
					   MissionGenerator::Generate_RemoveComputer ( employer, target, 4 );
	UplinkAssert ( mission );
	Uplink ()->RemoveMission ( Uplink ()->missions.find ( mission ) );
	mission->SetPayment ( 4000, 4400 );
	mission->paymentmethod = MISSIONPAYMENT_AFTERCOMPLETION;
	Surprises::Force ( SURPRISE_DOUBLE );
	Me ()->GiveMission ( mission, 14 );
	firstdouble = TheDoubles ().Count () ? TheDoubles ().doubles.back ().ip : "";
	return mission;

}

static void NoDoubles ()
{

	Dismiss ();
	for ( int i = 0; i < 20; ++i ) TheDoubles ().Update ();

}

static std::string Gone ( std::string const &ip, std::string const &computer )
{

	World *world = game->GetWorld ();
	bool listed = false;
	DArray <Computer *> *all = world->computers.ConvertToDArray ();
	size_t count = 0;
	for ( size_t i = 0; i < all->size (); ++i ) if ( all->valid (i) ) { ++count; if ( computer == all->get (i)->name ) listed = true; }
	delete all;
	size_t indexed = 0;
	for ( size_t i = 0; i < world->computerindex.size (); ++i ) if ( world->computerindex.valid (i) ) {
		DArray <Computer *> *some = world->computerindex.get (i)->ConvertToDArray ();
		for ( size_t j = 0; j < some->size (); ++j ) if ( some->valid (j) && computer == some->get (j)->name ) ++indexed;
		delete some;
	}
	std::string text = listed || world->GetComputer ( computer.c_str () ) ? "computer there" : "computer gone";
	text += world->GetVLocation ( ip.c_str () ) ? ", place there" : ", place gone";
	text += Me ()->HasLink ( ip.c_str () ) ? ", link there" : ", link gone";
	BTree <char *> *codes = Me ()->codes.find ( ip.c_str () );
	text += codes && codes->size () ? ", code there" : ", code gone";
	return text + ( indexed ? ", index there" : ", index gone" );

}

static void DoublesOften ( int rating )
{

	Me ()->rating.uplinkrating = rating;
	int doubles = 0, others = 0;
	for ( int i = 0; i < 3000; ++i ) {
		Computer *comp = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_CENTRALMAINFRAME, "Uplink", 60 );	// From there a file can move at every rating
		Computer *other = game->GetWorld ()->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( comp->companyname ) );
		if ( !Relations::Ordinary ( Named ( comp->companyname ) ) || !other || !other->isrunning || comp->tracespeed <= 0 || comp->traceaction <= 0 ) { --i; continue; }
		Mission *mission = TestMission ( Companies () [0], MISSION_PLANTFILE );
		if ( strcmp ( comp->companyname, mission->employer ) == 0 || !Surprises::Possible ( ( mission->SetCompletion ( comp->ip, "Nothing", "1", NULL, NULL ), mission ) ) ) { mission->Deleteme ( true ); --i; continue; }
		mission->SetFullDetails ( comp->ip );
		TheDoubles ().Accepted ( mission );
		if ( mission->surprise == SURPRISE_DOUBLE ) {
			++doubles;
			game->GetWorld ()->RemoveComputer ( IpOf ( TheDoubles ().doubles.back ().ip ) );
			TheDoubles ().doubles.pop_back ();
		}
		else {
			mission->SetTYPE ( MISSION_STEALFILE );
			Data *file = new Data ();
			file->SetTitle ( "Nothing" );
			file->SetDetails ( DATATYPE_DATA, 1, 0 );
			if ( !comp->databank.insert ( file ) ) { comp->databank.setSize ( comp->databank.GetSize () + 20 ); comp->databank.insert ( file ); }
			mission->SetPayment ( 0, 0 );
			int const mails = (int) Me ()->messages.size ();
			std::vector <float> levels;
			for ( int type = 0; type < 3; ++type ) {
				static int const TYPES [] = { SECURITY_TYPE_PROXY, SECURITY_TYPE_FIREWALL, SECURITY_TYPE_MONITOR };
				SecuritySystem *system = comp->security.GetSystemType ( TYPES [type] );
				levels.push_back ( system ? (float) system->level : -1.0f );
				if ( system ) system->SetLevel ( 1.0f );
			}
			std::string const before = mission->completionA;
			Surprises::Decide ( mission );
			if ( mission->surprise != SURPRISE_NONE || before != mission->completionA || (int) Me ()->messages.size () != mails ) ++others;
			for ( int type = 0; type < 3; ++type ) {
				static int const TYPES [] = { SECURITY_TYPE_PROXY, SECURITY_TYPE_FIREWALL, SECURITY_TYPE_MONITOR };
				SecuritySystem *system = comp->security.GetSystemType ( TYPES [type] );
				if ( system && levels [type] >= 0.0f ) system->SetLevel ( levels [type] );
			}
			Computer *const both [] = { comp, other };
			for ( int j = 0; j < 2; ++j ) for ( size_t k = 0; k < both [j]->databank.GetDataSize (); ++k )
				if ( both [j]->databank.GetDataFile (k) && strcmp ( both [j]->databank.GetDataFile (k)->title, "Nothing" ) == 0 ) both [j]->databank.RemoveDataFile (k);
		}
		mission->Deleteme ( true );
	}
	printf ( "Driver: check doubles often:%d %d jobs, %d doubles, %d others\n", rating, 3000, doubles, others );

}

static void DoublesDone ( char const *step )						// The job is done on the real server
{

	int const TYPE = strcmp ( step, "steal" ) == 0 ? MISSION_STEALFILE : strcmp ( step, "destroy" ) == 0 ? MISSION_DESTROYFILE : strcmp ( step, "plant" ) == 0 ? MISSION_PLANTFILE : MISSION_REMOVECOMPUTER;
	Mission *mission = DoubleJob ( TYPE );
	Computer *real = IpOf ( mission->completionA );
	Message *report = new Message ();
	report->SetTo ( mission->contact );
	report->SetFrom ( "PLAYER" );
	report->SetSubject ( "Done" );
	report->SetBody ( "Done" );
	bool const before = MissionGenerator::IsMissionComplete ( mission, Me (), report );
	if ( TYPE == MISSION_STEALFILE ) {
		Data *copy = new Data ( real->databank.get ( mission->completionB ) );
		copy->SetEncryption ( 0 );
		report->AttachData ( copy );
	}
	else if ( TYPE == MISSION_DESTROYFILE ) {
		Computer *backup = IpOf ( real->gatewayip );
		for ( size_t i = 0; backup && i < backup->databank.GetDataSize (); ++i ) if ( backup->databank.GetDataFile (i) && strcmp ( backup->databank.GetDataFile (i)->title, mission->completionB ) == 0 ) backup->databank.RemoveDataFile (i);
		for ( size_t i = 0; i < real->databank.GetDataSize (); ++i ) if ( real->databank.GetDataFile (i) && strcmp ( real->databank.GetDataFile (i)->title, mission->completionB ) == 0 ) real->databank.RemoveDataFile (i);
	}
	else if ( TYPE == MISSION_PLANTFILE ) {
		Data *file = new Data ();
		file->SetTitle ( mission->completionB );
		file->SetDetails ( DATATYPE_DATA, atoi ( mission->completionC ) );
		real->databank.setSize ( real->databank.GetSize () + 20 );
		real->databank.insert ( file );
	}
	else {
		if ( IpOf ( real->gatewayip ) ) IpOf ( real->gatewayip )->databank.Format ();	// Else the company still has everything
		real->databank.Format ();
		real->SetIsRunning ( false );
		real->CheckForSecurityBreaches ();							// Writes it in the news
	}
	int const letters = CountSubject ( "The address was wrong" );
	int const balance = Me ()->GetBalance ();
	bool const after = MissionGenerator::IsMissionComplete ( mission, Me (), report );	// Pays as well
	printf ( "Driver: check doubles %s %s, %s, %d%%, %d letter\n", step, before ? "done before" : "not done before", after ? "done" : "not done", ( Me ()->GetBalance () - balance ) * 100 / 4000, CountSubject ( "The address was wrong" ) - letters );
	report->Deleteme ( true );
	NoDoubles ();

}

static void Trace ( int percent )									// So much of the way is traced
{

	Connection *connection = Me ()->GetConnection ();
	connection->traceprogress = ( (int) connection->GetSize () - 1 ) * percent / 100;

}

static void LongWay ( char const *ip )								// Over eight servers
{

	Connection *connection = Me ()->GetConnection ();
	if ( connection->Connected () ) connection->Disconnect ();
	connection->Reset ();
	connection->AddVLocation ( Me ()->localhost );
	DArray <VLocation *> *all = game->GetWorld ()->locations.ConvertToDArray ();
	for ( size_t i = 0, count = 0; i < all->size () && count < 9; ++i ) {
		VLocation *vl = all->valid (i) ? all->get (i) : NULL;
		if ( !vl || !vl->listed || !vl->GetComputer () || strcmp ( vl->ip, ip ) == 0 || !strchr ( vl->ip, '.' ) ) continue;
		connection->AddVLocation ( vl->ip );
		++count;
	}
	delete all;
	connection->AddVLocation ( ip );
	connection->Connect ();
	game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();

}

static std::string Tracker ()										// What it says now
{

	TaskManager *tasks = game->GetInterface ()->GetTaskManager ();
	if ( !SvbGetTask ( "Trace_Tracker" ) ) tasks->RunSoftware ( "Trace_Tracker", 2.0f );
	TraceTracker *task = (TraceTracker *) SvbGetTask ( "Trace_Tracker" );
	task->lastupdate = 0;
	task->Tick ( 1 );
	char name [64];
	UplinkSnprintf ( name, sizeof ( name ), "tracetracker_display %d", SvbLookupPID ( task ) );
	return EclGetButton ( name )->caption;

}

static void DoublesTrace ( char const *step )
{

	if ( strcmp ( step, "ordinary" ) == 0 ) {
		Go ( OpenServer ()->ip );
		Me ()->GetConnection ()->BeginTrace ();
		printf ( "Driver: check doubles ordinary %s\n", Tracker ().c_str () );
		Leave ();
		return;
	}
	DoubleJob ( MISSION_STEALFILE );
	LongWay ( firstdouble.c_str () );
	bool const begun = Me ()->GetConnection ()->TraceInProgress ();
	std::string silent = "always";
	for ( int percent = 0; percent < 100; percent += 10 ) {
		Trace ( percent );
		if ( Tracker () == "No Traces" ) continue;
		char text [16];
		UplinkSnprintf ( text, sizeof ( text ), "%d%%", percent );
		silent = text;
		break;
	}
	Trace ( 80 );
	printf ( "Driver: check doubles silent %s, No Traces until %s, %s\n", begun ? "begins at once" : "does not begin", silent.c_str (), Tracker ().find ( "Trace: " ) == 0 ? "then shown" : "then nothing" );
	Leave ();
	NoDoubles ();

}

static void DoublesCaught ()
{

	Mission *mission = DoubleJob ( MISSION_STEALFILE );
	Company *company = Named ( IpOf ( mission->completionA )->companyname );
	std::string const real = mission->completionA;
	company->SetOpinion ( 0 );
	Me ()->RemoveLink ( real.c_str () );
	int const letters = CountSubject ( "This was not our server" ) + CountSubject ( "The right address" );
	int const fines = Fines (), seizures = Seizures (), score = Me ()->rating.uplinkscore;
	std::string const record = MyRecord ()->getConviction ();
	Go ( firstdouble.c_str () );
	ConsequenceGenerator::CaughtHacking ( Me (), IpOf ( firstdouble ) );
	bool const there = Me ()->missions.size () == 1 && strstr ( mission->GetFullDetails (), real.c_str () ) && !strstr ( mission->GetFullDetails (), firstdouble.c_str () );
	printf ( "Driver: check doubles caught %s, opinion %d, %d letters, %s, %s, record %d, fines %d, seizures %d, rating %s\n", Me ()->IsConnected () ? "connected" : "not connected", company->opinion,
			 CountSubject ( "This was not our server" ) + CountSubject ( "The right address" ) - letters, Me ()->HasLink ( real.c_str () ) ? "link to the real one" : "no link", there ? "job there" : "job wrong",
			 record == MyRecord ()->getConviction () ? 0 : 1, Fines () - fines, Seizures () - seizures, Me ()->rating.uplinkscore == score ? "same" : "different" );
	NoDoubles ();

}

static void DoublesBreach ()
{

	Mission *mission = DoubleJob ( MISSION_STEALFILE );
	Company *company = Named ( IpOf ( mission->completionA )->companyname );
	company->SetOpinion ( 0 );
	int const fines = Fines ();
	std::string const record = MyRecord ()->getConviction ();
	Computer *comp = IpOf ( firstdouble );
	AccessLog *log = new AccessLog ();
	log->SetProperties ( &(game->GetWorld ()->date), Me ()->localhost, "PLAYER", LOG_SUSPICIOUS, LOG_TYPE_CONNECTIONOPENED );
	comp->logbank.AddLog ( log );
	comp->databank.Format ();
	comp->SetIsRunning ( false );
	for ( int day = 0; day < 60; ++day ) {
		game->GetWorld ()->date.AdvanceDay ( 1 );
		for ( int i = 0; i < 4; ++i ) comp->CheckForSecurityBreaches ();
	}
	printf ( "Driver: check doubles breach after 60 days opinion %d, record %d, fines %d\n", company->opinion, record == MyRecord ()->getConviction () ? 0 : 1, Fines () - fines );
	NoDoubles ();

}

static void DoublesText ()
{

	for ( int i = 0; i < 2; ++i ) {
		Mission *mission = DoubleJob ( MISSION_STEALFILE, i == 1 );
		Computer *real = IpOf ( mission->completionA ), *wrong = IpOf ( firstdouble );
		std::string const text = mission->GetFullDetails (), ownname = wrong ? wrong->name + strlen ( wrong->companyname ) + 1 : "none";
		bool link = false;
		for ( size_t j = 0; j < mission->links.size (); ++j ) link = link || real->ip == std::string ( mission->links.get (j) );
		printf ( "Driver: check doubles text %s: %s, %s, real address %s\n", ownname.c_str (), text.find ( real->name ) != std::string::npos ? "right name" : "wrong name",
				 text.find ( firstdouble ) != std::string::npos && Me ()->HasLink ( firstdouble.c_str () ) ? "address of the double" : "no address", text.find ( real->ip ) != std::string::npos || link ? "there" : "nowhere" );
		NoDoubles ();
	}

}

static void DoublesOver ()
{

	static char const *const ways [] = { "done", "given up", "out of time" };
	for ( int i = 0; i < 3; ++i ) {
		Mission *mission = DoubleJob ( MISSION_STEALFILE );
		std::string const ip = firstdouble, name = IpOf ( ip )->name;
		Me ()->GiveOrRemoveCode ( ip.c_str (), "admin", "secret" );
		if ( i == 0 ) Finish ( mission );
		if ( i == 1 ) MissionGenerator::MissionFailed ( mission, Me (), "You gave it back" );
		if ( i ) Drop ();
		for ( int j = 0; j < 5; ++j ) TheDoubles ().Update ();
		printf ( "Driver: check doubles over %s: %s\n", ways [i], Gone ( ip, name ).c_str () );
		Dismiss ();
	}

}

static char const *Still ( std::string const &ip )
{

	for ( int i = 0; i < 5; ++i ) TheDoubles ().Update ();
	return IpOf ( ip ) ? "there" : "gone";

}

static void DoublesWait ()
{

	DoubleJob ( MISSION_STEALFILE );
	std::string const ip = firstdouble;
	Go ( ip.c_str () );
	Drop ();
	char const *const connected = Still ( ip );
	Connection *connection = Me ()->GetConnection ();
	connection->Disconnect ();
	connection->Reset ();
	connection->AddVLocation ( ip.c_str () );
	connection->AddVLocation ( OpenServer ()->ip );
	connection->Connect ();
	char const *const through = Still ( ip );
	Leave ();
	WorldMapInterface::CreateWorldMapInterface ( WORLDMAP_LARGE );
	char const *const map = Still ( ip );
	WorldMapInterface::CreateWorldMapInterface ( WORLDMAP_SMALL );
	printf ( "Driver: check doubles waits connected %s, way through it %s, open map %s, afterwards %s\n", connected, through, map, Still ( ip ) );

}

static void DoublesCheck ( char const *step )
{

	if ( strcmp ( step, "start" ) == 0 ) {
		Traceroute *task = (Traceroute *) SvbGetTask ( "Traceroute" );
		if ( task ) task->Start ();
		return;
	}
	if ( strcmp ( step, "lines" ) == 0 ) {
		int const pid = SvbLookupPID ( SvbGetTask ( "Traceroute" ) );
		printf ( "Driver: check doubles lines " );
		for ( int i = 0; i < 7; ++i ) {
			char name [64];
			UplinkSnprintf ( name, sizeof ( name ), "traceroute_line %d %d", pid, i );
			printf ( "%s; ", EclGetButton ( name ) ? EclGetButton ( name )->caption : "none" );
		}
		Computer *comp = IpOf ( firstdouble );
		printf ( "| %s, %d new logs\n", Me ()->IsConnected () ? "connected" : "not connected", (int) comp->logbank.logs.size () );
		return;
	}
	if ( strcmp ( step, "show" ) == 0 ) {
		std::vector <Doubles::Double> const &all = TheDoubles ().doubles;
		Mission *mission = Me ()->missions.size () ? Me ()->missions.get ( 0 ) : NULL;
		printf ( "Driver: check doubles show %d double, %s, %s, %s\n", (int) all.size (), !all.empty () && IpOf ( all [0].real ) ? "real one known" : "real one unknown",
				 !all.empty () && IpOf ( all [0].ip ) ? "computer there" : "no computer", mission && mission->surprise == SURPRISE_DOUBLE && !all.empty () && all [0].job && !all [0].gone ? "job there" : "no job" );
		return;
	}
	if ( strcmp ( step, "rows" ) == 0 ) {
		printf ( "Driver: check doubles rows %d doubles\n", (int) TheDoubles ().Count () );
		return;
	}

	Ready ( 8 );
	NoDoubles ();
	if ( strncmp ( step, "often:", 6 ) == 0 )	DoublesOften ( atoi ( step + 6 ) );
	else if ( strcmp ( step, "text" ) == 0 )	DoublesText ();
	else if ( strcmp ( step, "names" ) == 0 ) {
		Mission *mission = DoubleJob ( MISSION_STEALFILE );
		Computer *real = IpOf ( mission->completionA ), *wrong = IpOf ( firstdouble );
		bool const found = game->GetWorld ()->GetComputer ( real->name ) == real && game->GetWorld ()->GetComputer ( wrong->name ) == wrong && real != wrong;
		printf ( "Driver: check doubles names %s, a second double %s\n", found ? "real one found by its name" : "mixed up", TheDoubles ().Make ( real, wrong->name, real->companyname, real->companyname, true, true ) ? "made" : "refused" );
		NoDoubles ();
	}
	else if ( strcmp ( step, "servers" ) == 0 ) {
		int strange = 0, count = 0, red = 0;
		DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
		for ( size_t i = 0; i < all->size () && count < 200; ++i ) {
			if ( !all->valid (i) || strcmp ( all->get (i)->ip, IP_LOCALHOST ) == 0 ) continue;
			++count;
			std::vector <Traceroute::Line> const lines = Traceroute::Lines ( all->get (i)->ip );
			bool odd = lines.size () != 5;
			for ( size_t j = 0; j < lines.size (); ++j ) odd = odd || lines [j].red;
			if ( odd ) ++strange;
		}
		delete all;
		DoubleJob ( MISSION_STEALFILE );
		std::vector <Traceroute::Line> const lines = Traceroute::Lines ( firstdouble );
		for ( size_t j = 0; j < lines.size (); ++j ) if ( lines [j].red ) ++red;
		printf ( "Driver: check doubles servers %d of %d look strange, %d red lines for a double\n", strange, count, red );
		NoDoubles ();
	}
	else if ( strcmp ( step, "steal" ) == 0 || strcmp ( step, "destroy" ) == 0 || strcmp ( step, "plant" ) == 0 || strcmp ( step, "remove" ) == 0 ) DoublesDone ( step );
	else if ( strcmp ( step, "caught" ) == 0 )	DoublesCaught ();
	else if ( strcmp ( step, "breach" ) == 0 )	DoublesBreach ();
	else if ( strcmp ( step, "silent" ) == 0 || strcmp ( step, "ordinary" ) == 0 ) DoublesTrace ( step );
	else if ( strcmp ( step, "over" ) == 0 )	DoublesOver ();
	else if ( strcmp ( step, "waits" ) == 0 )	DoublesWait ();
	else if ( strcmp ( step, "route" ) == 0 ) {
		DoubleJob ( MISSION_STEALFILE );
		Connection *connection = Me ()->GetConnection ();
		connection->Reset ();
		connection->AddVLocation ( firstdouble.c_str () );
		connection->AddVLocation ( OpenServer ()->ip );
		int const before = (int) connection->GetSize ();
		Me ()->SaveConnection ();
		Drop ();
		for ( int i = 0; i < 5; ++i ) TheDoubles ().Update ();
		int const result = Me ()->LoadConnection (), after = (int) connection->GetSize ();
		bool const open = Routes::OpenTo ( OpenServer ()->ip );
		Leave ();
		printf ( "Driver: check doubles route %d of %d places left, %s\n", after, before, result == 0 && open ? "opens" : "does not open" );
	}
	else if ( strcmp ( step, "unlock" ) == 0 ) {
		TheAffairs ().Clear ();
		Me ()->rating.SetUplinkRating ( 6 );
		TheAffairs ().Explain ();
		std::string const text = Me ()->messages.get ( LastSubject ( "People know your name now" ) )->GetBody ();
		printf ( "Driver: check doubles unlock %s, %s\n", Speaks ( text.c_str (), "Record_Monitor, 12000 credits" ) ? "Record_Monitor 12000" : "nothing", Speaks ( text.c_str (), "Traceroute, 3500 credits" ) ? "Traceroute 3500" : "nothing" );
	}
	else if ( strcmp ( step, "open" ) == 0 || strcmp ( step, "prepare" ) == 0 ) {
		DoubleJob ( MISSION_STEALFILE );
		if ( strcmp ( step, "open" ) == 0 ) game->GetInterface ()->GetTaskManager ()->RunSoftware ( "Traceroute", 1.0f );
	}
	else printf ( "Driver: check target doubles %s is unknown\n", step );

}

// ============================================================================
// Trap jobs

static Traps &TheTraps ()
{

	return game->GetWorld ()->plotgenerator.traps;

}

static void NoTraps ()												// Neither job nor server
{

	Dismiss ();
	for ( int i = Traps::Offered (); i != -1; i = Traps::Offered () ) Uplink ()->RemoveMission ( i )->Deleteme ( true );
	if ( !TheTraps ().Possible () ) TheTraps ().Close ();
	NoDoubles ();

}

static Company *Fresh ( int rating )								// Somebody who sets one, and nothing is open
{

	NoTraps ();
	Ready ( rating );
	MyRecord ()->setConviction ( "None" );
	return Companies () [0];

}

static Mission *TakeTrap ( Company *enemy )
{

	Mission *mission = TheTraps ().Make ( enemy->name );
	UplinkAssert ( mission );
	Uplink ()->RemoveMission ( Uplink ()->missions.find ( mission ) );
	Me ()->GiveMission ( mission );
	TheTraps ().Update ();
	return mission;

}

static std::string Everything ()									// What a job can change
{

	std::string text;
	std::vector <Company *> const companies = Companies ();
	for ( size_t i = 0; i < companies.size (); ++i ) text += Opinions ( companies [i] ) + ",";
	char numbers [128];
	UplinkSnprintf ( numbers, sizeof ( numbers ), "%d %d %d %d ", Me ()->rating.uplinkrating, Me ()->rating.uplinkscore, Me ()->rating.neuromancerscore, Me ()->GetBalance () );
	return text + numbers + MyRecord ()->getConviction ();

}

static int Entries ()
{

	int count = 0;
	std::string const text = MyRecord ()->getConviction (), entry = "Unauthorised systems access";
	for ( size_t at = text.find ( entry ); at != std::string::npos; at = text.find ( entry, at + 1 ) ) ++count;
	return count;

}

static int Arrests ()
{

	int count = 0;
	LList <UplinkEvent *> const &events = game->GetWorld ()->scheduler.events;
	for ( size_t i = 0; i < events.size (); ++i ) if ( events.get (i)->GetOBJECTID () == OID_ARRESTEVENT ) ++count;
	return count;

}

static void NewDays ( int days )
{

	for ( int i = 0; i < days; ++i ) {
		NewDay ();
		TheTraps ().Update ();
		TheDoubles ().Update ();
	}

}

static bool TrapRuns ( Company *enemy )								// Warned, and then it is in the list
{

	enemy->SetOpinion ( -80 );
	if ( !TheAffairs ().Begin ( Affairs::TRAP, enemy->name ) ) return false;
	for ( int hour = 0; hour < 200 && TheAffairs ().Phase () == Affairs::WARNED; ++hour ) {
		game->GetWorld ()->date.AdvanceHour ( 1 );
		TheAffairs ().Update ();
	}
	return Traps::Offered () != -1;

}

static void TrapsPay ( int rating )
{

	std::vector <double> traps;
	double honest = 0;
	int count = 0;
	Company *enemy = Fresh ( rating );
	for ( int i = 0; i < 300; ++i ) {
		Mission *mission = TheTraps ().Make ( enemy->name );
		traps.push_back ( (double) mission->payment / mission->difficulty );
		NoTraps ();
	}
	while ( count < 300 ) {
		Computer *target = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, enemy->name, 59 );
		Mission *mission = MissionGenerator::Generate_StealSingleFile ( enemy, target, rating );
		if ( !mission ) continue;
		honest += (double) mission->payment / mission->difficulty / 300;
		++count;
		Uplink ()->RemoveMission ( Uplink ()->missions.find ( mission ) )->Deleteme ( true );
	}
	double sum = 0;
	for ( size_t i = 0; i < traps.size (); ++i ) sum += traps [i] / 300;
	printf ( "Driver: check traps pay:%d %d jobs, %d to %d to %d percent more\n", rating, (int) traps.size (), (int) ( *std::min_element ( traps.begin (), traps.end () ) * 100 / honest + 0.5 ) - 100,
			 (int) ( sum * 100 / honest + 0.5 ) - 100, (int) ( *std::max_element ( traps.begin (), traps.end () ) * 100 / honest + 0.5 ) - 100 );

}

static void TrapsSigns ( int rating )
{

	Company *enemy = Fresh ( rating );
	int pay = 0, nobody = 0, red = 0, ear = 0, fits = 0;
	Computer *names = At ( IP_INTERNIC );
	for ( int i = 0; i < 50; ++i ) {
		Mission *mission = TheTraps ().Make ( enemy->name );
		if ( mission->payment >= mission->difficulty * PAYMENT_MISSION_STEALFILE * 129 / 100 ) ++pay;
		bool known = Named ( mission->employer ) != NULL;
		for ( size_t j = 0; j < names->recordbank.records.size (); ++j ) {
			Record *record = names->recordbank.records.valid (j) ? names->recordbank.records.get (j) : NULL;
			char const *name = record ? record->getFieldValue ( RECORDBANK_NAME ) : NULL;
			if ( name && strstr ( name, mission->employer ) ) known = true;
		}
		if ( !known ) ++nobody;
		std::vector <Traceroute::Line> const lines = Traceroute::Lines ( mission->completionA );
		int wrong = 0;
		for ( size_t j = 0; j < lines.size (); ++j ) if ( lines [j].red ) ++wrong;
		if ( wrong >= 2 ) ++red;
		if ( LongEar::Report ( mission ).find ( std::string ( "Client: " ) + enemy->name ) == 0 ) ++ear;
		std::string const text = std::string ( mission->GetFullDetails () ) + mission->GetDetails ();
		if ( mission->acceptrating <= rating && mission->minuplinkrating <= rating && text.find ( mission->employer ) != std::string::npos && text.find ( mission->contact ) != std::string::npos &&
			 text.find ( mission->completionA ) != std::string::npos && text.find ( enemy->name ) == std::string::npos ) ++fits;
		NoTraps ();
	}
	printf ( "Driver: check traps signs:%d 50 jobs: %d pay too well, %d without an entry, %d red, %d named by Long_Ear, %d for this rating\n", rating, pay, nobody, red, ear, fits );

}

static void TrapsAdvance ()											// On the telephone
{

	int before = 0, answers = 0;
	Company *enemy = Fresh ( 12 );
	Computer *comp = game->GetWorld ()->GetComputer ( NAME_UPLINKINTERNALSERVICES );
	for ( int i = 0; i < 40; ++i ) {
		Mission *mission = TheTraps ().Make ( enemy->name );
		Go ( comp->ip );
		for ( size_t j = 0; j < comp->screens.size (); ++j )
			if ( comp->screens.valid (j) && comp->screens.get (j)->GetOBJECTID () == OID_BBSSCREEN ) game->GetInterface ()->GetRemoteInterface ()->RunScreen ( ( (BBSScreen *) comp->screens.get (j) )->contactpage, comp );
		ContactScreenInterface *contact = (ContactScreenInterface *) game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
		contact->SetTYPE ( CONTACT_TYPE_MISSION );
		contact->SetMission ( mission );
		ContactScreenInterface::AskQuestion ( 4 + i % 2 );
		if ( mission->paymentmethod != MISSIONPAYMENT_AFTERCOMPLETION ) ++before;
		if ( contact->askedpaymentmethod ) ++answers;
		Leave ();
		NoTraps ();
	}
	printf ( "Driver: check traps advance asked 40 times, %d pay before, %d answers\n", before, answers );

}

static void TrapsOnce ()
{

	int affairs = 0, most = 0, others = 0;
	for ( int i = 0; i < 10; ++i ) {
		Company *enemy = Fresh ( 8 );
		if ( TrapRuns ( enemy ) ) ++affairs;
		for ( int day = 0; day < 8; ++day ) {
			for ( int kind = 0; kind < Affairs::NUM_KINDS; ++kind ) if ( TheAffairs ().Begin ( kind, kind == Affairs::RACE || kind == Affairs::TALK ? "" : enemy->name ) ) ++others;
			if ( TheTraps ().Make ( enemy->name ) ) ++others;
			int now = 0;
			for ( size_t j = 0; j < Uplink ()->missions.size (); ++j ) if ( Uplink ()->missions.get (j)->trap ) ++now;
			most = std::max ( most, now );
			NewDays ( 1 );
		}
	}
	NoTraps ();
	printf ( "Driver: check traps once %d affairs, at most %d in the list, %d begun meanwhile\n", affairs, most, others );

}

static int InList ()
{

	return Traps::Offered () == -1 ? 0 : 1;

}

static void TrapsExpire ()
{

	Company *enemy = Fresh ( 8 );
	TrapRuns ( enemy );
	enemy->SetOpinion ( 0 );										// It calms down by itself
	std::string const ip = TheTraps ().ip, before = Everything ();
	NewDays ( 9 );
	Uplink ()->ExpireOldStuff ();
	int const first = InList ();
	std::string const phase = PhaseName ();
	NewDays ( 2 );
	bool const same = before == Everything ();
	printf ( "Driver: check traps expires 9 days: %d in the list, %s, 11 days: %d in the list, %s, server %s, %s\n", first, phase.c_str (), InList (), PhaseName (), IpOf ( ip ) ? "there" : "gone", same ? "all as before" : "something has changed" );
	NoTraps ();

}

static void TrapsLeft ( bool late )									// Given back, or out of time
{

	Company *enemy = Fresh ( 8 );
	TrapRuns ( enemy );
	Mission *mission = Uplink ()->RemoveMission ( Traps::Offered () );
	Me ()->GiveMission ( mission );
	TheTraps ().Update ();
	std::string const before = Everything ();
	size_t const mails = Me ()->messages.size ();
	if ( late ) {
		game->GetWorld ()->date.AdvanceDay ( 40 );
		Me ()->CheckMissionDueDates ();
	}
	else {
		MissionGenerator::MissionFailed ( mission, Me (), "You abandoned the mission." );
		Drop ();
	}
	TheTraps ().Update ();
	TheAffairs ().Update ();
	printf ( "Driver: check traps %s %s, %s, %d mails, %s\n", late ? "late" : "back", Traps::Open () ? "job there" : "job gone", before == Everything () ? "all as before" : "something has changed", (int) ( Me ()->messages.size () - mails ), PhaseName () );
	NoTraps ();

}

static void TrapsReport ()
{

	Mission *mission = TakeTrap ( Fresh ( 8 ) );
	std::string const before = Everything ();
	size_t const mails = Me ()->messages.size ();
	Message *report = new Message ();
	report->SetTo ( mission->contact );
	report->SetFrom ( "PLAYER" );
	report->SetSubject ( "Done" );
	report->SetBody ( mission->description );
	Data *copy = new Data ( IpOf ( mission->completionA )->databank.get ( mission->completionB ) );
	copy->SetEncryption ( 0 );
	report->AttachData ( copy );
	bool const done = MissionGenerator::IsMissionComplete ( mission, Me (), report );
	report->Deleteme ( true );
	printf ( "Driver: check traps report %s, %s, %s, %d mails\n", done ? "done" : "not done", Traps::Taken () != -1 ? "job there" : "job gone", before == Everything () ? "all as before" : "something has changed", (int) ( Me ()->messages.size () - mails ) );
	NoTraps ();

}

static void TrapsCaught ()											// Twice on the same server
{

	Company *enemy = Fresh ( 8 );
	enemy->SetOpinion ( 0 );
	int const mails = CountSubject ( "That job was a trap" ), fines = Fines (), seizures = Seizures (), arrests = Arrests (), score = Me ()->rating.uplinkscore;
	std::string const ip = TakeTrap ( enemy )->completionA;
	for ( int i = 0; i < 2; ++i ) {
		LongWay ( ip.c_str () );
		ConsequenceGenerator::CaughtHacking ( Me (), IpOf ( ip ) );
		TheTraps ().Update ();
		TheDoubles ().Update ();
		printf ( "Driver: check traps caught %s, %s, opinion %d, %d entry, fines %d, seizures %d, arrests %d, rating %s, server %s, %d mail\n", Me ()->IsConnected () ? "connected" : "not connected",
				 Traps::Open () ? "job there" : "job gone", enemy->opinion, Entries (), Fines () - fines, Seizures () - seizures, Arrests () - arrests, Me ()->rating.uplinkscore == score ? "same" : "different",
				 IpOf ( ip ) ? "there" : "gone", CountSubject ( "That job was a trap" ) - mails );
	}
	NoTraps ();

}

static void TrapsOthers ()											// Agents and the rival look at the list
{

	int kept = 0, taken = 0;
	for ( int i = 0; i < 6; ++i ) {
		Company *enemy = Fresh ( 8 );
		TheTraps ().Make ( enemy->name );
		for ( int day = 0; day < 9; ++day ) {
			NewDays ( 1 );
			size_t const before = Uplink ()->missions.size ();
			for ( int j = 0; j < 20; ++j ) {
				NotificationEvent event;
				event.SetRunDate ( &(game->GetWorld ()->date) );
				event.GiveMissionToNPC ();
			}
			taken += (int) before - (int) Uplink ()->missions.size ();
			TheRival ().jobtaken = false;
			TheRival ().TakeJob ();
			Uplink ()->ExpireOldStuff ();
		}
		int const index = Traps::Offered ();
		if ( index != -1 && Uplink ()->missions.get ( index )->takenby.empty () ) ++kept;
	}
	NoTraps ();
	printf ( "Driver: check traps others %d of the six are still there, others have taken %d jobs\n", kept, taken );

}

static void TrapsCheck ( char const *step )
{

	if ( strncmp ( step, "pay:", 4 ) == 0 )			TrapsPay ( atoi ( step + 4 ) );
	else if ( strncmp ( step, "signs:", 6 ) == 0 )	TrapsSigns ( atoi ( step + 6 ) );
	else if ( strcmp ( step, "advance" ) == 0 )		TrapsAdvance ();
	else if ( strcmp ( step, "once" ) == 0 )		TrapsOnce ();
	else if ( strcmp ( step, "expires" ) == 0 )		TrapsExpire ();
	else if ( strcmp ( step, "back" ) == 0 || strcmp ( step, "late" ) == 0 ) TrapsLeft ( strcmp ( step, "late" ) == 0 );
	else if ( strcmp ( step, "report" ) == 0 )		TrapsReport ();
	else if ( strcmp ( step, "caught" ) == 0 )		TrapsCaught ();
	else if ( strcmp ( step, "others" ) == 0 )		TrapsOthers ();
	else if ( strcmp ( step, "proof" ) == 0 ) {
		Company *enemy = Fresh ( 8 );
		Computer *comp = IpOf ( TakeTrap ( enemy )->completionA );
		int orders = 0;
		Data *order = NULL;
		for ( size_t i = 0; i < comp->databank.GetDataSize (); ++i )
			if ( comp->databank.GetDataFile (i) && strncmp ( comp->databank.GetDataFile (i)->title, "payment-order", 13 ) == 0 ) { order = comp->databank.GetDataFile (i); ++orders; }
		if ( order ) Open ( order );
		printf ( "Driver: check traps proof %d order, read: %s\n", orders, strstr ( LastMail ()->GetSubject (), enemy->name ) ? "names the enemy" : "names nobody" );
		NoTraps ();
	}
	else if ( strcmp ( step, "days" ) == 0 ) {
		Company *enemy = Fresh ( 8 );
		std::string const ip = TakeTrap ( enemy )->completionA;
		ConsequenceGenerator::CaughtHacking ( Me (), IpOf ( ip ) );
		NewDays ( 11 );
		char const *const first = IpOf ( ip ) ? "there" : "gone";
		NewDays ( 2 );
		printf ( "Driver: check traps days 11 days: %s, 13 days: %s\n", first, IpOf ( ip ) ? "there" : "gone" );
		NoTraps ();
	}
	else if ( strcmp ( step, "tips" ) == 0 ) {
		Company *enemy = Fresh ( 8 );
		Mission *mission = TheTraps ().Make ( enemy->name );
		for ( size_t i = Uplink ()->missions.size (); i-- > 0; ) if ( !Uplink ()->missions.get (i)->trap ) Uplink ()->RemoveMission ( (int) i )->Deleteme ( true );	// Nothing else to recommend
		int tips = 0;
		for ( int i = 0; i < 6; ++i ) {
			TheRival ().tips = i;
			if ( TheRival ().Tip () && strstr ( LastMail ()->GetBody (), mission->description ) ) ++tips;
		}
		printf ( "Driver: check traps tips %d for the trap, %s\n", tips, Rival::CanRace ( mission ) || mission->bonus ? "race" : "no race" );
		NoTraps ();
	}
	else if ( strcmp ( step, "listed" ) == 0 ) {
		Company *enemy = Fresh ( 8 );
		TrapRuns ( enemy );
		std::string const ip = TheTraps ().ip, before = Everything ();
		StoryMission ();
		TheAffairs ().Update ();
		TheDoubles ().Update ();
		Drop ();
		printf ( "Driver: check traps listed %d in the list, %s, server %s, %s\n", InList (), PhaseName (), IpOf ( ip ) ? "there" : "gone", before == Everything () ? "all as before" : "something has changed" );
		NoTraps ();
	}
	else if ( strcmp ( step, "taken" ) == 0 ) {
		Company *enemy = Fresh ( 8 );
		TrapRuns ( enemy );
		Mission *mission = Uplink ()->RemoveMission ( Traps::Offered () );
		Me ()->GiveMission ( mission );
		TheTraps ().Update ();
		int const mails = CountSubject ( "Your client does not exist" );
		StoryMission ();
		TheAffairs ().Update ();
		TheAffairs ().Update ();
		Drop ();
		char const *const job = Traps::Taken () != -1 ? "job there" : "job gone";
		std::string const phase = PhaseName ();
		enemy->SetOpinion ( 0 );
		ConsequenceGenerator::CaughtHacking ( Me (), IpOf ( mission->completionA ) );
		printf ( "Driver: check traps taken %s, %s, %d mail, caught: opinion %d, %d entries\n", job, phase.c_str (), CountSubject ( "Your client does not exist" ) - mails, enemy->opinion, Entries () );
		NoTraps ();
	}
	else if ( strcmp ( step, "warning" ) == 0 ) {
		Company *enemy = Fresh ( 8 );
		int const mails = CountSubject ( "Somebody asks about you" );
		enemy->SetOpinion ( -80 );
		TheAffairs ().Begin ( Affairs::TRAP, enemy->name );
		printf ( "Driver: check traps warning %d mail, %s\n", CountSubject ( "Somebody asks about you" ) - mails, strstr ( LastMail ()->GetBody (), "jobs that pay too well" ) ? "says it" : "does not say it" );
		NoTraps ();
	}
	else if ( strcmp ( step, "visit" ) == 0 ) {							// The best security that this rating meets
		Company *enemy = Fresh ( 6 );
		Computer *comp = NULL;
		for ( int i = 0; i < 300; ++i ) {
			comp = IpOf ( TakeTrap ( enemy )->completionA );
			if ( comp->security.GetSystemType ( SECURITY_TYPE_PROXY ) && comp->security.GetSystemType ( SECURITY_TYPE_FIREWALL ) && comp->security.GetSystemType ( SECURITY_TYPE_MONITOR ) && !comp->security.GetSystemType ( SECURITY_TYPE_ENCRYPTION ) &&
				 comp->security.GetSystemType ( SECURITY_TYPE_PROXY )->level >= 2 ) break;
			NoTraps ();
		}
		Route ( comp, 16 );
	}
	else if ( strcmp ( step, "pick" ) == 0 ) {							// The order, with a click on its line
		Computer *comp = IpOf ( TheTraps ().ip );
		int row = 0;
		bool found = false;
		for ( ; !found && row < 15; ++row ) {
			char name [64];
			UplinkSnprintf ( name, sizeof ( name ), "fileserverscreen_file %d", row );
			Data *file = NULL;
			int size = 0, index = -1;
			FileServerScreenInterface::GetInfoRowDisplayDataBank ( &(comp->databank), row, &file, &size, &index );
			if ( !file || strncmp ( file->title, "payment-order", 13 ) != 0 || !EclGetButton ( name ) ) continue;
			found = true;
			EclGetButton ( name )->MouseUp ();
		}
		printf ( "Driver: check traps pick %s\n", found ? "clicked" : "not found" );
	}
	else if ( strcmp ( step, "leave" ) == 0 ) {
		Connection *connection = Me ()->GetConnection ();
		int const percent = connection->traceprogress * 100 / std::max ( (int) connection->GetSize () - 1, 1 );
		bool const caught = !connection->Connected ();
		DataBank &bank = Me ()->GetGateway ( GATEWAYSTATUS_FILES )->databank;
		bool with = false;
		for ( size_t i = 0; i < bank.GetDataSize (); ++i ) if ( bank.GetDataFile (i) && strncmp ( bank.GetDataFile (i)->title, "payment-order", 13 ) == 0 ) with = true;
		Leave ();
		printf ( "Driver: check traps leave %s the order, %s, trace at %d percent\n", with ? "with" : "without", caught ? "caught" : "not caught", percent );
	}
	else if ( strcmp ( step, "prepare" ) == 0 ) {
		Company *enemy = Fresh ( 8 );
		TrapRuns ( enemy );
		Me ()->GiveMission ( Uplink ()->RemoveMission ( Traps::Offered () ) );
		TheTraps ().Update ();
	}
	else if ( strcmp ( step, "show" ) == 0 ) {
		Computer *comp = IpOf ( TheTraps ().ip );
		bool order = false;
		for ( size_t i = 0; comp && i < comp->databank.GetDataSize (); ++i ) if ( comp->databank.GetDataFile (i) && strncmp ( comp->databank.GetDataFile (i)->title, "payment-order", 13 ) == 0 ) order = true;
		printf ( "Driver: check traps show trap %s, server %s, order %s, %s, %s, mail %s\n", Traps::Taken () != -1 ? "with the player" : Traps::Offered () != -1 ? "in the list" : "gone", comp ? "there" : "gone", order ? "there" : "gone",
				 TheTraps ().caught ? "somebody was caught" : "nobody was caught", PhaseName (), Traps::Taken () != -1 && game->GetWorld ()->GetMailTarget ( Me ()->missions.get ( Traps::Taken () )->contact ) ? "arrives" : "comes back" );
	}
	else printf ( "Driver: check target traps %s is unknown\n", step );

}

// ============================================================================
// Companies learn

static Alerts &TheAlerts ()
{

	return game->GetWorld ()->plotgenerator.alerts;

}

static void NoAlerts ( int rating = 8 )
{

	NoTraps ();
	Ready ( rating );
	TheAlerts ().hacks.clear ();
	while ( !TheAlerts ().until.empty () ) TheAlerts ().End ( std::string ( TheAlerts ().until.begin ()->first ) );

}

static Computer *ServerOf ( Company const *company )
{

	return game->GetWorld ()->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( company->name ) );

}

static void Leaves ( Computer *comp, int count = 1 )				// Suspicious logs, and somebody looks at them once
{

	for ( int i = 0; i < count; ++i ) {
		AccessLog *log = new AccessLog ();
		log->SetProperties ( &(game->GetWorld ()->date), Me ()->localhost, "PLAYER", LOG_SUSPICIOUS, LOG_TYPE_CONNECTIONOPENED );
		comp->logbank.AddLog ( log );
		game->GetWorld ()->date.AdvanceMinute ( 2 );
	}

}

static void Look ( Computer *comp )
{

	comp->CheckForSecurityBreaches ();
	comp->logbank.empty ();											// What follows from it is not of interest here

}

static void Hacks ( Company const *company, int count, int days = 2 )
{

	for ( int i = 0; i < count; ++i ) {
		if ( i ) game->GetWorld ()->date.AdvanceDay ( days );
		Leaves ( ServerOf ( company ) );
		Look ( ServerOf ( company ) );
	}

}

static char const *OnAlert ( Company const *company )
{

	for ( int i = 0; i < 6; ++i ) TheAlerts ().Update ();
	return TheAlerts ().On ( company->name ) ? "on" : "off";

}

typedef std::map <SecuritySystem *, float> Levels;

static Levels LevelsOf ( Company const *company )
{

	Levels levels;
	std::vector <Computer *> const computers = Alerts::ComputersOf ( company->name );
	for ( size_t i = 0; i < computers.size (); ++i )
		for ( int j = 0; j < computers [i]->security.NumSystems (); ++j ) {
			SecuritySystem *system = computers [i]->security.GetSystem (j);
			if ( system && system->TYPE != SECURITY_TYPE_SESSIONKEY ) levels [system] = system->level;
		}
	return levels;

}

static int RaisedSystems ()
{

	int count = 0;
	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i ) if ( all->valid (i) )
		for ( int j = 0; j < all->get (i)->security.NumSystems (); ++j ) if ( all->get (i)->security.GetSystem (j) && all->get (i)->security.GetSystem (j)->raised ) ++count;
	delete all;
	return count;

}

static void AlertsLevels ()
{

	std::vector <Company *> const companies = Companies ();
	int done = 0, systems = 0, raised = 0, wrong = 0, kept = 0, tried = 0;
	for ( size_t i = 0; i < companies.size () && done < 20; ++i ) {
		NoAlerts ();
		Computer *server = ServerOf ( companies [i] );
		int number = -1;
		for ( int j = 0; j < server->security.NumSystems (); ++j ) if ( number == -1 && server->security.GetSystem (j) && server->security.GetSystem (j)->TYPE < SECURITY_TYPE_GATEWAY ) number = j;
		if ( number == -1 ) continue;
		++done;
		SecuritySystem *better = server->security.GetSystem ( number );
		Hacks ( companies [i], 3 );
		better->SetLevel ( 2 );
		Levels const before = LevelsOf ( companies [i] );
		OnAlert ( companies [i] );
		for ( Levels::const_iterator j = before.begin (); j != before.end (); ++j ) {
			bool const can = j->first->TYPE < SECURITY_TYPE_GATEWAY && j->second <= 4;
			++systems;
			if ( can ) ++raised;
			if ( j->first->level != j->second + ( can ? 1 : 0 ) ) ++wrong;
		}
		game->GetWorld ()->UpgradeTechLevel ( server, number );
		game->GetWorld ()->date.AdvanceDay ( 22 );
		if ( strcmp ( OnAlert ( companies [i] ), "off" ) != 0 ) ++wrong;
		++tried;
		for ( Levels::const_iterator j = before.begin (); j != before.end (); ++j ) {
			if ( j->first == better ) kept += j->first->level == j->second + 1 ? 1 : 0;
			else if ( j->first->level != j->second ) ++wrong;
			if ( j->first->raised ) ++wrong;
		}
	}
	printf ( "Driver: check alerts levels %d companies, %d systems, %d raised, %d wrong, %d of %d better ones kept\n", done, systems, raised, wrong, kept, tried );

}

static Company *WithSystems ( SecuritySystem **first, SecuritySystem **second )	// Somebody with two of them
{

	std::vector <Company *> const companies = Companies ();
	for ( size_t i = 0; i < companies.size (); ++i ) {
		Computer *server = ServerOf ( companies [i] );
		*first = server->security.GetSystemType ( SECURITY_TYPE_PROXY );
		*second = server->security.GetSystemType ( SECURITY_TYPE_MONITOR );
		if ( *first && *second ) return companies [i];
	}
	return NULL;

}

static int NumberOf ( Computer *comp, SecuritySystem const *system )
{

	for ( int i = 0; i < comp->security.NumSystems (); ++i ) if ( comp->security.GetSystem (i) == system ) return i;
	return -1;

}

static void AlertsVisits ()
{

	int watched [2] = { 0, 0 };
	Company *company = Companies () [0];
	for ( int on = 1; on >= 0; --on ) {
		NoAlerts ();
		if ( on ) { Hacks ( company, 3 ); OnAlert ( company ); }
		for ( int i = 0; i < 300; ++i ) {
			Go ( ServerOf ( company )->ip );
			if ( game->GetWorld ()->plotgenerator.surprises.watching ) ++watched [on];
			Leave ();
		}
	}
	printf ( "Driver: check alerts visits %d with an alert, %d without\n", watched [1], watched [0] );

}

static bool Comes ()												// The administrator, on the next visit that is watched
{

	std::vector <Company *> const companies = Companies ();
	size_t which = 0;
	while ( which + 1 < companies.size () && ServerOf ( companies [which] )->security.IsRunning_AccessControl () ) ++which;	// It would stop Night_Shift
	Company *company = companies [which];
	Surprises &surprises = game->GetWorld ()->plotgenerator.surprises;
	NoAlerts ();
	Hacks ( company, 3 );
	OnAlert ( company );
	for ( int i = 0; i < 100; ++i ) {
		Go ( ServerOf ( company )->ip );
		if ( surprises.watching ) break;
	}
	surprises.Hurry ();
	surprises.Update ();
	bool const comes = surprises.loggedin;
	Leave ();
	surprises.Update ();
	if ( isvisible_msgbox () ) remove_msgbox ();
	return comes;

}

static bool Smaller ( Company const *a, Company const *b )
{

	return a->size < b->size;

}

static std::vector <Company *> BySize ()							// Nearly every kind of job can go to the smallest
{

	std::vector <Company *> companies = Companies ();
	std::sort ( companies.begin (), companies.end (), Smaller );
	return companies;

}

static void AlertsPage ()											// The first job stays alone in the list
{

	std::vector <Company *> const companies = BySize ();
	Mission *stranger = NULL, *friendly = NULL;
	NoAlerts ();
	for ( int i = 0; i < 3; ++i ) Hacks ( companies [i], 3 );
	for ( int i = 0; i < 3; ++i ) OnAlert ( companies [i] );
	for ( int side = 0; side < 2; ++side ) {
		Me ()->rating.neuromancerscore = side ? 1000 : 0;
		for ( int i = 0; i < 3000 && !( side ? friendly : stranger ); ++i ) {
			Company *client = companies [3 + i % ( companies.size () - 3 )];
			client->SetOpinion ( side ? 100 : 0 );
			if ( Relations::Bonus ( client ) != ( side ? BONUS_STANDING_MAX : 0 ) ) continue;
			Mission *mission = MissionGenerator::GenerateTierMission ( 3, client );
			if ( mission && TheAlerts ().Target ( mission ) && !mission->trap ) ( side ? friendly : stranger ) = mission;
		}
	}
	printf ( "Driver: check alerts page stranger: %d percent\n", stranger ? stranger->bonus : -1 );
	printf ( "Driver: check alerts page friend: %d percent\n", friendly ? friendly->bonus : -1 );
	Me ()->rating.neuromancerscore = 0;
	for ( size_t i = Uplink ()->missions.size (); i-- > 0; ) if ( Uplink ()->missions.get (i) != stranger ) Uplink ()->RemoveMission ( (int) i )->Deleteme ( true );
	Computer *comp = game->GetWorld ()->GetComputer ( NAME_UPLINKINTERNALSERVICES );
	Go ( comp->ip );
	for ( size_t j = 0; j < comp->screens.size (); ++j ) if ( comp->screens.valid (j) && comp->screens.get (j)->GetOBJECTID () == OID_BBSSCREEN ) game->GetInterface ()->GetRemoteInterface ()->RunScreen ( (int) j, comp );

}

static void AlertsCheck ( char const *step )
{

	World *world = game->GetWorld ();
	Alerts &alerts = TheAlerts ();
	std::vector <Company *> const companies = Companies ();
	Company *company = companies [0];

	if ( strcmp ( step, "show" ) == 0 ) {
		printf ( "Driver: check alerts show %d on alert, %d other hacks, %d systems raised\n", (int) alerts.until.size (), (int) alerts.hacks.size (), RaisedSystems () );
		return;
	}
	if ( strcmp ( step, "over" ) == 0 ) {
		world->date.AdvanceDay ( 22 );
		OnAlert ( company );
		printf ( "Driver: check alerts over %d on alert, %d systems raised\n", (int) alerts.until.size (), RaisedSystems () );
		return;
	}

	NoAlerts ();
	if ( strcmp ( step, "two" ) == 0 ) {
		Hacks ( company, 2 );
		printf ( "Driver: check alerts two %s\n", OnAlert ( company ) );
	}
	else if ( strcmp ( step, "slow" ) == 0 ) {						// The first is 32 days old when the third is found
		Hacks ( company, 3, 16 );
		printf ( "Driver: check alerts slow %s\n", OnAlert ( company ) );
	}
	else if ( strcmp ( step, "three" ) == 0 ) {
		Hacks ( company, 3, 14 );
		printf ( "Driver: check alerts three %s", OnAlert ( company ) );
		world->date.AdvanceDay ( 20 );
		printf ( ", 20 days: %s", OnAlert ( company ) );
		world->date.AdvanceDay ( 2 );
		printf ( ", 22 days: %s", OnAlert ( company ) );
		world->date.AdvanceDay ( 1 );
		printf ( ", next day: %s\n", OnAlert ( company ) );
	}
	else if ( strcmp ( step, "visit" ) == 0 ) {
		Computer *mainframe = world->GetComputer ( NameGenerator::GenerateCentralMainframeName ( company->name ) );
		Leaves ( ServerOf ( company ), 3 );
		Leaves ( mainframe );
		Look ( ServerOf ( company ) );
		Look ( mainframe );
		printf ( "Driver: check alerts visit %d hack, %s\n", (int) alerts.hacks.size (), OnAlert ( company ) );
	}
	else if ( strcmp ( step, "novice" ) == 0 ) {
		Me ()->rating.uplinkrating = 5;
		Hacks ( company, 4 );
		printf ( "Driver: check alerts novice %s\n", OnAlert ( company ) );
	}
	else if ( strcmp ( step, "careful" ) == 0 ) {
		int begun [2] = { 0, 0 };
		for ( int dirty = 0; dirty < 2; ++dirty ) {
			NoAlerts ();
			for ( int day = 0; day < 60; ++day ) {
				Computer *comp = ServerOf ( companies [day / 2 % 3] );
				if ( day % 2 == 0 ) {
					Go ( comp->ip );
					Leaves ( comp );
					Leave ();
					if ( !dirty ) CleanLogs ( comp, 4 );
				}
				world->date.AdvanceDay ( 1 );
				Look ( comp );
				size_t const before = alerts.until.size ();
				alerts.Update ();
				if ( alerts.until.size () > before ) ++begun [dirty];
			}
		}
		printf ( "Driver: check alerts careful %d alerts, %d without cleaning\n", begun [0], begun [1] );
	}
	else if ( strcmp ( step, "most" ) == 0 ) {
		for ( int i = 0; i < 5; ++i ) Hacks ( companies [i], 3, 1 );
		OnAlert ( company );
		printf ( "Driver: check alerts most %d of 5\n", (int) alerts.until.size () );
	}
	else if ( strcmp ( step, "waits" ) == 0 ) {
		Mission *mission = Accept ();
		mission->SetCompletion ( ServerOf ( company )->ip, "Nothing", "1", NULL, NULL );
		Hacks ( company, 3 );
		printf ( "Driver: check alerts waits with the job: %s", OnAlert ( company ) );
		Drop ();
		printf ( ", afterwards: %s\n", OnAlert ( company ) );
	}
	else if ( strcmp ( step, "inside" ) == 0 ) {
		Hacks ( company, 3 );
		Go ( ServerOf ( company )->ip );
		printf ( "Driver: check alerts inside inside: %s", OnAlert ( company ) );
		Leave ();
		printf ( ", afterwards: %s\n", OnAlert ( company ) );
	}
	else if ( strcmp ( step, "none" ) == 0 ) {
		Computer *bank = NULL;
		DArray <Company *> *all = world->companies.ConvertToDArray ();
		for ( size_t i = 0; i < all->size () && !bank; ++i ) if ( all->valid (i) && all->get (i)->TYPE == COMPANYTYPE_FINANCIAL ) bank = world->GetComputer ( NameGenerator::GenerateInternationalBankName ( all->get (i)->name ) );
		delete all;
		Computer *const places [] = { bank, world->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( "Government" ) ), At ( IP_UPLINKINTERNALSERVICES ), At ( IP_GLOBALCRIMINALDATABASE ), world->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( "ARC" ) ) };
		int missing = 0;
		for ( int day = 0; day < 4; ++day ) {
			world->date.AdvanceDay ( 2 );
			for ( int i = 0; i < 5; ++i ) {
				if ( !places [i] ) { ++missing; continue; }
				AccessLog *log = new AccessLog ();
				log->SetProperties ( &(world->date), Me ()->localhost, "PLAYER", LOG_SUSPICIOUSANDNOTICED, LOG_TYPE_CONNECTIONOPENED );
				alerts.Noticed ( places [i], log );
				log->Deleteme ( true );
			}
		}
		OnAlert ( company );
		printf ( "Driver: check alerts none %d of %d\n", (int) alerts.until.size (), 5 - missing / 4 );
	}
	else if ( strcmp ( step, "levels" ) == 0 )	AlertsLevels ();
	else if ( strcmp ( step, "best" ) == 0 || strcmp ( step, "tech" ) == 0 ) {
		SecuritySystem *first = NULL, *second = NULL;
		company = WithSystems ( &first, &second );
		Computer *server = ServerOf ( company );
		Hacks ( company, 3 );
		int before = 0, after = 0;
		for ( int i = 0; i < 6; ++i ) before += world->tech [i].techlevel;
		if ( strcmp ( step, "tech" ) == 0 ) {
			int const level = std::min ( world->tech [first->TYPE - 1].techlevel, 5 ) - 1;
			first->SetLevel ( (float) level );
			OnAlert ( company );
			world->UpgradeTechLevel ( server, NumberOf ( server, first ) );
			alerts.End ( company->name );
			for ( int i = 0; i < 6; ++i ) after += world->tech [i].techlevel;
			printf ( "Driver: check alerts tech %s, %s\n", before == after ? "tech as before" : "the world is better", first->level == level + 1 ? "system one better" : "system wrong" );
		}
		else {
			first->SetLevel ( 4 );
			second->SetLevel ( 5 );
			OnAlert ( company );
			float const one = first->level, two = second->level;
			world->UpgradeTechLevel ( server, NumberOf ( server, first ) );
			float const better = first->level;
			alerts.End ( company->name );
			printf ( "Driver: check alerts best 4 to %g, 5 to %g, better meanwhile %g, afterwards %g and %g\n", one, two, better, first->level, second->level );
		}
	}
	else if ( strcmp ( step, "visits" ) == 0 )	AlertsVisits ();
	else if ( strcmp ( step, "night" ) == 0 ) {
		bool const without = Comes ();
		game->GetInterface ()->GetTaskManager ()->RunSoftware ( "Night_Shift", 1.0f );
		bool const with = Comes ();
		if ( SvbGetTask ( "Night_Shift" ) ) SvbRemoveTask ( SvbGetTask ( "Night_Shift" ) );
		printf ( "Driver: check alerts night without Night_Shift: %s, with it: %s\n", without ? "comes" : "stays away", with ? "comes" : "stays away" );
	}
	else if ( strcmp ( step, "share" ) == 0 ) {
		int jobs = 0, on = 0;
		std::vector <Company *> const small = BySize ();
		for ( int i = 0; i < 3; ++i ) Hacks ( small [i], 3 );
		OnAlert ( company );
		while ( jobs < 400 ) {
			Mission *mission = MissionGenerator::GenerateMission ();
			if ( !mission ) continue;
			++jobs;
			if ( alerts.Target ( mission ) ) ++on;
			int const index = Uplink ()->missions.find ( mission );
			if ( index != -1 ) Uplink ()->RemoveMission ( index )->Deleteme ( true );
		}
		printf ( "Driver: check alerts share %d jobs, %d on alert\n", jobs, on );
	}
	else if ( strcmp ( step, "page" ) == 0 )	AlertsPage ();
	else if ( strcmp ( step, "prepare" ) == 0 ) {
		Hacks ( company, 3 );
		OnAlert ( company );
		Hacks ( companies [1], 2 );
	}
	else printf ( "Driver: check target alerts %s is unknown\n", step );

}

// ============================================================================
// Everything together

static char const *const KIND_NAMES [] = { "blacklist", "bounty", "race", "talk", "framing", "break-in", "trap" };

static void Hour ()													// All that is hostile, as the game does it
{

	PlotGenerator &plot = game->GetWorld ()->plotgenerator;
	game->GetWorld ()->date.AdvanceHour ( 1 );
	plot.relations.Update ();
	plot.rival.Update ();
	plot.affairs.Update ();
	plot.framing.Update ();
	plot.traps.Update ();
	plot.doubles.Update ();
	plot.alerts.Update ();
	plot.trail.Update ();
	if ( plot.breakin.Running () ) Wait ( 300 );
	else plot.breakin.Update ();

}

static int ProgramsWorth ()
{

	int worth = 0;
	for ( size_t i = 0; i < Files ().GetDataSize (); ++i )
		if ( Files ().GetDataFile (i) && Files ().GetDataFile (i)->TYPE == DATATYPE_PROGRAM ) worth += std::max ( 0, Affairs::Price ( Files ().GetDataFile (i)->title ) );
	return worth;

}

static int LostOpinions ( std::map <std::string, int> &before )		// Of all who think worse of the player now than ever before
{

	int lost = 0;
	std::vector <Company *> const companies = Companies ();
	for ( size_t i = 0; i < companies.size (); ++i ) {
		std::map <std::string, int>::iterator const known = before.find ( companies [i]->name );
		if ( known == before.end () ) before [companies [i]->name] = companies [i]->opinion;
		else if ( companies [i]->opinion < known->second ) {
			lost += known->second - companies [i]->opinion;
			known->second = companies [i]->opinion;
		}
	}
	return lost;

}

static int CountData ()
{

	int count = 0;
	for ( size_t i = 0; i < Files ().GetDataSize (); ++i ) if ( Files ().GetDataFile (i) ) ++count;
	return count;

}

static Company *Victim ( bool tools )								// Everything that somebody could lose
{

	NoAlerts ();
	if ( TheFraming ().Active () ) TheFraming ().TakeBack ();
	if ( Me ()->GetGateway ( GATEWAYSTATUS_FILES )->memorysize < 120 ) Me ()->GetGateway ( GATEWAYSTATUS_FILES )->ChangeMemorySize ( 120 );
	Bare ();
	if ( tools ) {
		Equip ();
		for ( int i = 0; i < 8; ++i ) Give ( SPARES [i], SOFTWARETYPE_OTHER );
		Stolen ( "Test data 1", Companies () [2]->name );
		Stolen ( "Test data 2", Companies () [3]->name );
	}
	else for ( int i = 0; i < 4; ++i ) DeleteFile ( Me ()->GetGateway ( GATEWAYSTATUS_FILES ), TOOLS [i] );
	MyRecord ()->setConviction ( "None" );
	Company *company = Companies () [0];
	company->SetOpinion ( -80 );
	TheRival ().Change ( -200 );
	return company;

}

static bool Starts ( int kind, Company const *company )
{

	bool const own = kind == Affairs::RACE || kind == Affairs::TALK;
	return TheAffairs ().Begin ( kind, own ? "" : company->name );

}

static void AllLoss ()
{

	int const job = 8 * PAYMENT_MISSION_STEALFILE;
	for ( int kind = Affairs::FRAMING; kind <= Affairs::TRAP; ++kind ) {
		double sum = 0;
		int begun = 0;
		for ( int i = 0; i < 60; ++i ) {
			Company *company = Victim ( true );
			if ( i % 2 ) for ( int j = 0; j < 2; ++j ) DeleteFile ( Me ()->GetGateway ( GATEWAYSTATUS_FILES ), j ? "Test data 1" : "Test data 2" );	// Then they take a program
			SetMoney ( 10 * job );
			int const before = Me ()->GetBalance () + ProgramsWorth ();
			if ( !Starts ( kind, company ) ) continue;
			++begun;
			for ( int hour = 0; hour < 24 * 25 && TheAffairs ().Active (); ++hour ) Hour ();
			sum += before - Me ()->GetBalance () - ProgramsWorth ();
		}
		printf ( "Driver: check all loss %s: %d credits, %d begun\n", KIND_NAMES [kind], (int) ( sum / std::max ( begun, 1 ) ), begun );
	}
	printf ( "Driver: check all loss job: %d credits\n", job );
	NoAlerts ();
	SetMoney ( 9000 );

}

static void AllEnds ()
{

	for ( int kind = 0; kind < Affairs::NUM_KINDS; ++kind ) {
		Company *company = Victim ( true );
		SetMoney ( 100 );
		int const fines = Fines (), seizures = Seizures (), arrests = Arrests ();
		if ( !Starts ( kind, company ) ) printf ( "Driver: check all ends %s did not begin\n", KIND_NAMES [kind] );
		for ( int hour = 0; hour < 24 * 40; ++hour ) Hour ();
		printf ( "Driver: check all ends %s: seizures %d, arrests %d, fines %d, %s, %s, %s\n", KIND_NAMES [kind], Seizures () - seizures, Arrests () - arrests, Fines () - fines,
				 Me ()->GetBalance () >= 0 ? "no debt" : "a debt", Me ()->GetStatus () == PERSON_STATUS_NONE ? "free" : "not free",
				 !Me ()->GetGateway ( GATEWAYSTATUS_FILES )->nuked ? "gateway there" : "gateway gone" );
	}
	NoAlerts ();
	SetMoney ( 9000 );

}

static void AllSigns ()
{

	for ( int tools = 0; tools < 2; ++tools ) for ( int kind = 0; kind < Affairs::NUM_KINDS; ++kind ) {
		Company *company = Victim ( tools == 1 );
		SetMoney ( 50000 );
		if ( !tools ) Stolen ( "Test data 1", Companies () [2]->name );
		size_t const mails = Me ()->messages.size ();
		std::string const record = MyRecord ()->getConviction ();
		int const balance = Me ()->GetBalance (), files = CountData ();
		char const *result = "impossible";
		if ( Starts ( kind, company ) ) {
			result = "no harm";
			std::map <std::string, int> opinions;
			LostOpinions ( opinions );
			for ( int hour = 0; hour < 24 * 30; ++hour ) {
				bool const sign = Me ()->messages.size () > mails || HasWindow ();
				if ( Me ()->GetBalance () < balance || CountData () < files || record != MyRecord ()->getConviction () || LostOpinions ( opinions ) > 0 ) {
					result = sign ? "sign first" : "harm first";
					break;
				}
				Hour ();
			}
		}
		printf ( "Driver: check all signs %s %s: %s\n", tools ? "with" : "without", KIND_NAMES [kind], result );
	}
	NoAlerts ();

}

static void AllCheck ( char const *step )
{

	if ( strcmp ( step, "loss" ) == 0 )			AllLoss ();
	else if ( strcmp ( step, "ends" ) == 0 )	AllEnds ();
	else if ( strcmp ( step, "signs" ) == 0 )	AllSigns ();
	else printf ( "Driver: check target all %s is unknown\n", step );

}

// What a player does that is not in the plan

static bool Box () { return EclGetButton ( "msgbox_text" ) != NULL; }

static void CloseBox () { if ( Box () ) EclGetButton ( "msgbox_title" )->MouseUp (); }

static void ProofOf ( Company const *company )						// Found and opened
{

	TheTrail ().Lay ( Trail::DrawAgent (), OpenServer (), company->name );
	Open ( TheProof () );

}

static void Say ( char const *sentence )							// To the archive, without the mail it answers
{

	Message *answer = new Message ();
	answer->SetTo ( "archive@uplinkcorp.net" );
	answer->SetFrom ( "PLAYER" );
	answer->SetSubject ( "Order" );
	answer->SetBody ( sentence );
	TheTrail ().PlayerWrites ( answer );
	answer->Deleteme ( true );

}

static void DetailsCheck ( char const *step )
{

	World *world = game->GetWorld ();
	PlotGenerator &plot = world->plotgenerator;
	std::vector <Company *> const companies = Companies ();
	BreakIn &breakin = TheBreakIn ();
	Gateway *gateway = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );

	if ( strcmp ( step, "third" ) == 0 ) {							// Cut while they are taking something
		for ( int i = 0; i < 2; ++i ) {
			Knock ();
			Bare ();
			SetMoney ( 200000 );
			companies [1]->SetOpinion ( 0 );
			if ( i )	Give ( "Compressor", SOFTWARETYPE_FILEUTIL );
			else		Stolen ( "Records 17", companies [1]->name );
			while ( breakin.Running () && breakin.Step () != BreakIn::TAKES ) Wait ( 1 );
			Wait ( 3 );
			int const during = breakin.Step ();
			breakin.CutLine ();
			printf ( "Driver: check details third %s in step %d, opinion %d, %s\n", i ? "program" : "file", during, companies [1]->opinion, !i || Files ().ContainsData ( "Compressor" ) ? "nothing taken" : "something taken" );
		}
	}
	else if ( strcmp ( step, "ram" ) == 0 ) {
		Ready ( 8 );
		Install ( 1, 1, 1 );
		for ( int i = 0; i < 2; ++i ) {
			if ( i ) Panel ( true );								// Not bought before
			gateway->AdjustRAM ();
			int const before = gateway->freeram;
			for ( int j = 0; j < 9; ++j ) game->GetInterface ()->GetTaskManager ()->RunSoftware ( SECURE [j % 3], 1.0f );
			printf ( "Driver: check details ram %s %d lost, %s\n", i ? "with the panel" : "without the panel", before - (int) gateway->freeram, Box () ? "a box" : "no box" );
			CloseBox ();
		}
	}
	else if ( strcmp ( step, "speed" ) == 0 ) {
		for ( int i = 0; i < 2; ++i ) {
			Frame ( i ? Framing::LOG : Framing::ENTRY );
			TheFraming ().told = false;
			TheFraming ().tell.SetDate ( &(world->date) );
			game->SetGameSpeed ( GAMESPEED_MEGAFAST );
			TheFraming ().Update ();
			printf ( "Driver: check details speed %s %s\n", i ? "log" : "entry", game->GameSpeed () == GAMESPEED_NORMAL ? "normal" : "fast" );
			TheAffairs ().CallOff ();
		}
		game->SetGameSpeed ( GAMESPEED_NORMAL );
	}
	else if ( strcmp ( step, "off" ) == 0 ) {						// Switched while something is on its way
		for ( int i = 0; i < 4; ++i ) {
			Company *company = Culprit ();
			if ( i == 0 ) {
				Ready ( 8 );
				company->SetOpinion ( -80 );
				TheAffairs ().Begin ( Affairs::BREAKIN, company->name );
			}
			else if ( i == 1 ) Frame ( Framing::ENTRY );
			else if ( i == 2 ) TrapRuns ( Fresh ( 8 ) );
			else {
				Ready ( 8 );
				company->SetOpinion ( -80 );
				TheAffairs ().Begin ( Affairs::BLACKLIST, company->name );
			}
			std::string const before = PhaseName ();
			app->GetOptions ()->SetOptionValue ( "game_attacks", 2 );
			TheAffairs ().Update ();
			printf ( "Driver: check details off %s, then %s, record %s, %s\n", before.c_str (), PhaseName (), Framing::Lines ( MyRecord ()->getConviction () ).empty () ? "clean" : "not clean", Traps::Open () ? "a trap" : "no trap" );
			app->GetOptions ()->SetOptionValue ( "game_attacks", 0 );
			TheAffairs ().CallOff ();
		}
	}
	else if ( strcmp ( step, "full" ) == 0 ) {						// No room for the window of PC_TraceBack
		Ready ( 8 );
		Panel ( true );
		Install ( 1, 0, 3 );
		gateway->AdjustRAM ();
		int const left = gateway->freeram;
		gateway->AllocateRAM ( left );
		breakin.Begin ( OfRating ( 7 ), companies [0]->name );
		int boxes = 0;
		bool const window = Task ( "Intruder" ) != NULL;
		while ( breakin.Running () ) {
			Wait ( 1 );
			if ( Box () ) ++boxes;
			CloseBox ();
		}
		gateway->AllocateRAM ( -left );
		printf ( "Driver: check details full %d boxes, %s, %s\n", boxes, window ? "alarm" : "no alarm", breakin.traced ? "traced" : "not traced" );
	}
	else if ( strcmp ( step, "keys" ) == 0 ) {						// The player is choosing a key when it happens
		Ready ( 8 );
		LocalInterface *panel = game->GetInterface ()->GetLocalInterface ();
		panel->RunScreen ( SCREEN_KEYMAPPER );
		panel->GetHUD ()->SetFreeze ( true );
		breakin.Begin ( Trail::DrawAgent (), companies [0]->name );
		Wait ( 2 );
		bool const choosing = panel->GetHUD ()->IsFrozen (), early = Task ( "Intruder" ) != NULL;
		panel->GetHUD ()->SetFreeze ( false );
		Wait ( 2 );
		printf ( "Driver: check details keys %s, alarm %s, then %s\n", choosing ? "still choosing" : "key taken", early ? "open" : "waits", Task ( "Intruder" ) ? "open" : "not there" );
		breakin.Leave ();
		panel->RunScreen ( SCREEN_NONE );
	}
	else if ( strcmp ( step, "proofs" ) == 0 ) {					// Two of them, and the newer one is used first
		Ready ( 7 );
		ProofOf ( companies [1] );
		world->date.AdvanceDay ( 1 );
		ProofOf ( companies [0] );
		Tell ( "I want peace." );
		int const stories = (int) Uplink ()->news.size ();
		Say ( "I publish it." );
		printf ( "Driver: check details proofs %d news, %s\n", (int) Uplink ()->news.size () - stories, LastMail ()->GetSubject () );
	}
	else if ( strcmp ( step, "price" ) == 0 ) {						// As in the mail, whatever has become of the list, and with an empty one too
		Ready ( 7 );
		for ( int i = 0; i < 2; ++i ) {
			if ( i ) world->date.AdvanceDay ( 1 );
			else for ( int j = 0; Uplink ()->missions.size () < 10 && j < 200; ++j ) MissionGenerator::GenerateTierMission ( 3 );
			ProofOf ( companies [0] );
			std::string const mail = LastMail ()->GetBody ();
			int const offer = atoi ( mail.substr ( mail.find ( "rivals pays " ) + 12 ).c_str () );
			while ( Uplink ()->missions.size () > 0 ) Uplink ()->RemoveMission ( 0 )->Deleteme ( true );
			int const before = Me ()->GetBalance ();
			Tell ( "I sell it." );
			printf ( "Driver: check details price %s, %s\n", offer > 1000 ? "an offer" : "no offer", Me ()->GetBalance () - before == offer ? "paid" : "something else" );
		}
	}
	else if ( strcmp ( step, "clients" ) == 0 ) {					// They count the ends of lines
		Frame ( Framing::ENTRY );
		std::string const with = MyRecord ()->getConviction ();
		TheAffairs ().CallOff ();
		std::string const without = MyRecord ()->getConviction ();
		Frame ( Framing::ENTRY );
		MyRecord ()->setConviction ( ( std::string ( "Something else\nAnd this\n" ) + MyRecord ()->getConviction () ).c_str () );
		TheAffairs ().CallOff ();
		std::string const real = MyRecord ()->getConviction ();
		MyRecord ()->setConviction ( "None" );
		printf ( "Driver: check details clients %d with the entry, %d without, %d of others\n", (int) std::count ( with.begin (), with.end (), '\n' ), (int) std::count ( without.begin (), without.end (), '\n' ), (int) std::count ( real.begin (), real.end (), '\n' ) );
	}
	else if ( strcmp ( step, "tools" ) == 0 ) {						// Somebody has sold one, and nothing can ever begin
		Ready ( 8 );
		Equip ();
		companies [0]->SetOpinion ( -80 );
		TheAffairs ().Begin ( Affairs::FRAMING, companies [0]->name );
		DeleteFile ( Files ().ContainsData ( "VDPIN_Cracker" ) ? Me ()->GetGateway ( GATEWAYSTATUS_FILES ) : NULL, "VDPIN_Cracker" );
		int days = 0;
		while ( TheAffairs ().Phase () == Affairs::WARNED && days < 100 ) { world->date.AdvanceDay ( 1 ); TheAffairs ().Update (); ++days; }
		printf ( "Driver: check details tools %s after %d days\n", PhaseName (), days );
		Equip ();
	}
	else if ( strcmp ( step, "twice" ) == 0 ) {						// Caught by the same fake server while it is still there
		Ready ( 8 );
		Mission const *mission = DoubleJob ( MISSION_STEALFILE );
		Company *company = Named ( IpOf ( mission->completionA )->companyname );
		company->SetOpinion ( 0 );
		int const letters = CountSubject ( "This was not our server" ) + CountSubject ( "The right address" );
		for ( int i = 0; i < 2; ++i ) {
			Go ( firstdouble.c_str () );
			ConsequenceGenerator::CaughtHacking ( Me (), IpOf ( firstdouble ) );
		}
		printf ( "Driver: check details twice opinion %d, %d letters, %s\n", company->opinion, CountSubject ( "This was not our server" ) + CountSubject ( "The right address" ) - letters, Me ()->IsConnected () ? "connected" : "not connected" );
		NoDoubles ();
	}
	else if ( strcmp ( step, "nobody" ) == 0 ) {					// A fresh order of a company that is gone
		Ready ( 7 );
		TheTrail ().Lay ( Trail::DrawAgent (), OpenServer (), companies [0]->name );
		Data *order = Decrypted ( TheProof () );
		world->companies.erase ( companies [0]->name );
		FileTexts::Opened ( order );
		world->companies.insert ( companies [0]->name, companies [0] );
		order->Deleteme ( true );
		printf ( "Driver: check details nobody %s\n", LastMail ()->GetSubject () );
	}
	else printf ( "Driver: check target details %s is unknown\n", step );
	plot.Dirty ();

}

// For the owner's saved agents, after "check new agent" and "check world tester": somebody to whom something happens

static void Tomorrow ( int kind, Company const *enemy )				// Warned now, and it comes in a day
{

	TheAffairs ().CallOff ();										// Of the days before
	TheAffairs ().phase = Affairs::NOTHING;
	TheAffairs ().Begin ( kind, enemy->name );
	TheAffairs ().due.SetDate ( &(game->GetWorld ()->date) );
	TheAffairs ().due.AdvanceHour ( 24 );

}

static void Target ( int rating )
{

	World *world = game->GetWorld ();
	std::vector <Company *> const companies = Companies ();
	Company *enemy = NULL, *other = NULL;
	for ( size_t i = 0; i < companies.size (); ++i ) {
		if ( companies [i]->opinion <= RELATION_HOSTILE && !enemy ) enemy = companies [i];
		else if ( companies [i]->opinion == 0 && !other && ServerOf ( companies [i] ) ) other = companies [i];
	}
	UplinkAssert ( enemy && other );

	TheAffairs ().Explain ();
	TheAffairs ().opens.SetDate ( &(world->date) );
	TheAffairs ().opensbreakin.SetDate ( &(world->date) );
	if ( Files ().GetSize () < 48 ) Files ().setSize ( 48 );
	Equip ();
	if ( !Prototypes::Owned ( "Decrypter" ) ) Files ().insert ( Program ( "Decrypter", 5 ) );
	Files ().get ( "Decrypter" )->version = 7.0f;
	if ( !Prototypes::Owned ( "File_Viewer" ) ) Give ( "File_Viewer", SOFTWARETYPE_FILEUTIL );
	Give ( "Traceroute", SOFTWARETYPE_OTHER );

	if ( rating == 6 ) {											// Two at once, which the game itself never does
		TheTraps ().Make ( enemy->name );
		Tomorrow ( Affairs::FRAMING, enemy );
	}
	else {
		Panel ( true );
		for ( int i = 0; i < 3; ++i ) Files ().insert ( Program ( SECURE [i], 2 ) );
		Stolen ( "Records 1", companies [1]->name );
		Stolen ( "Records 2", companies [2]->name );
		if ( rating == 7 ) Tomorrow ( Affairs::BREAKIN, enemy );
		else {
			Number ( 1 );
			Terminal ( true );
			Hacks ( other, 3 );
			OnAlert ( other );
			TheBreakIn ().Begin ( Trail::DrawAgent (), enemy->name );
			while ( TheBreakIn ().Running () ) Wait ( 1 );
			TheAffairs ().CallOff ();
			TheAffairs ().Rest ();
		}
	}
	printf ( "Driver: check target %d: enemy %s, %s %s, trap %s, trail %s, on alert %s, %d gateways\n", rating, enemy->name, PhaseName (), TheAffairs ().Active () ? KIND_NAMES [TheAffairs ().Kind ()] : "",
			 Traps::Offered () != -1 ? Uplink ()->missions.get ( Traps::Offered () )->description : "none", TheTrail ().Open () ? TheTrail ().Home ().c_str () : "none", TheAlerts ().On ( other->name ) ? other->name : "nobody", (int) Me ()->gateways.size () );

}

static int Different ( std::string const &text )					// Dates in a saved line
{

	std::vector <std::string> dates;
	for ( size_t at = text.find ( 'T' ); at != std::string::npos; at = text.find ( 'T', at + 1 ) ) {
		if ( at < 8 || at + 8 >= text.size () || !isdigit ( (unsigned char) text [at + 1] ) || !isdigit ( (unsigned char) text [at - 1] ) ) continue;
		size_t const start = text.find_last_of ( ";|\n", at );
		std::string const date = text.substr ( start + 1, at + 9 - start - 1 );
		if ( !Has ( dates, date.c_str () ) ) dates.push_back ( date );
	}
	return (int) dates.size ();

}

static void DatesCheck ()											// Two dates in one line of the saved game stay two dates
{

	PlotGenerator &plot = game->GetWorld ()->plotgenerator;
	Computer *comp = OpenServer ();
	Go ( comp->ip );
	plot.backdoors.Install ( comp, 1.0f );
	char const *problem = plot.sniffers.Install ( comp, -1, 1.0f );
	Leave ();
	Ready ( 8 );
	Companies () [0]->SetOpinion ( -80 );
	TheAffairs ().Begin ( Affairs::BLACKLIST, Companies () [0]->name );
	DataFormat data;
	plot.backdoors.Save ( &data );
	plot.sniffers.Save ( &data );
	plot.affairs.Save ( &data );
	printf ( "Driver: check dates backdoor %d, sniffer %d%s, affair %d\n", Different ( data.getData ( "backdoors" ) ), Different ( data.getData ( "sniffers" ) ), problem ? problem : "",
			 std::min ( Different ( data.getData ( "affairs" ) ), 3 ) );

}

void TargetCheck ( char const *what, char const *step )
{

	if ( strcmp ( what, "affairs" ) == 0 )	AffairsCheck ( step );
	else if ( strcmp ( what, "trail" ) == 0 && strcmp ( step, "show" ) == 0 )	TrailShow ();
	else if ( strcmp ( what, "dates" ) == 0 )	DatesCheck ();
	else if ( strcmp ( what, "trail" ) == 0 )	TrailCheck ( step );
	else if ( strcmp ( what, "framing" ) == 0 )	FramingCheck ( step );
	else if ( strcmp ( what, "breakin" ) == 0 )	BreakInCheck ( step );
	else if ( strcmp ( what, "secure" ) == 0 )	SecureCheck ( step );
	else if ( strcmp ( what, "doubles" ) == 0 )	DoublesCheck ( step );
	else if ( strcmp ( what, "traps" ) == 0 )	TrapsCheck ( step );
	else if ( strcmp ( what, "alerts" ) == 0 )	AlertsCheck ( step );
	else if ( strcmp ( what, "all" ) == 0 )		AllCheck ( step );
	else if ( strcmp ( what, "details" ) == 0 )	DetailsCheck ( step );
	else if ( strcmp ( what, "tester" ) == 0 )	Target ( atoi ( step ) );
	else if ( strcmp ( what, "terminal" ) == 0 )	TerminalCheck ( step );
	else									printf ( "Driver: check target %s %s is unknown\n", what, step );

}

#endif
