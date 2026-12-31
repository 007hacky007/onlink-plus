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
#include "world/generator/affairs.h"
#include "world/generator/plotgenerator.h"
#undef protected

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

static void NewDay ()												// Only what companies, the rival and the affairs do
{

	World *world = game->GetWorld ();
	world->date.AdvanceDay ( 1 );
	world->plotgenerator.relations.Update ();
	world->plotgenerator.rival.Update ();
	world->plotgenerator.affairs.Update ();

}

static void Ready ( int rating )									// Nobody thinks anything, the rival is there, and the last time is long ago
{

	Dismiss ();
	game->GetWorld ()->date.AdvanceDay ( 20 );
	Me ()->rating.SetUplinkRating ( rating );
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

static void AffairsWait ( std::string const &why )
{

	World *world = game->GetWorld ();
	Company *company = Companies () [0];
	Ready ( 8 );
	company->SetOpinion ( -80 );
	TheAffairs ().Begin ( Affairs::BLACKLIST, company->name );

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

void TargetCheck ( char const *what, char const *step )
{

	if ( strcmp ( what, "affairs" ) == 0 )	AffairsCheck ( step );
	else									printf ( "Driver: check target %s %s is unknown\n", what, step );

}

#endif
