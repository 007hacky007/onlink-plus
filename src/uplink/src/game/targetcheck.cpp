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
#include "world/generator/trail.h"
#include "world/generator/framing.h"
#include "world/generator/recordgenerator.h"
#include "interface/taskmanager/mimic.h"
#include "interface/taskmanager/recordmonitor.h"
#include "interface/localinterface/pccontrol_interface.h"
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
		if ( log && log->TYPE == LOG_TYPE_CONNECTIONOPENED && strcmp ( log->fromip, Me ()->localhost ) == 0 ) return i;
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
			printf ( "Driver: check framing story log %s, opinion %d\n", log && strcmp ( log->fromip, Me ()->localhost ) == 0 ? "stays" : "gone", victim->opinion );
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
	else									printf ( "Driver: check target %s %s is unknown\n", what, step );

}

#endif
