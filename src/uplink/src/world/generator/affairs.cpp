#ifdef WIN32
#include <windows.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "options/options.h"

#include "game/game.h"
#include "game/diary.h"
#include "game/data/data.h"

#include "interface/localinterface/hud_interface.h"

#include "world/world.h"
#include "world/agent.h"
#include "world/message.h"
#include "world/player.h"
#include "world/company/company.h"
#include "world/company/mission.h"
#include "world/generator/affairs.h"
#include "world/generator/breakin.h"
#include "world/generator/framing.h"
#include "world/generator/trail.h"
#include "world/generator/traps.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/relations.h"
#include "world/generator/rival.h"
#include "world/generator/satellites.h"

#include "mmgr.h"


static char const *const NAMES [] = { "blacklist", "bounty", "race", "talk", "framing", "break-in", "trap" };


static PlotGenerator &Plot ()
{

	return game->GetWorld ()->plotgenerator;

}

static Company *Find ( std::string const &name )
{

	return game->GetWorld ()->GetCompany ( name.c_str () );

}

static void InDays ( Date &date, int days )
{

	date.SetDate ( &(game->GetWorld ()->date) );
	date.AdvanceDay ( days );

}

static int Between ( int least, int most )
{

	return least + NumberGenerator::RandomNumber ( most - least + 1 );

}


Affairs::Affairs ()
{

#ifndef MOD_PORT
	rehearsal = false;
#endif
	explained = warned = false;
	phase = NOTHING;
	kind = BLACKLIST;
	last = -1;

}

void Affairs::Clear ()
{

	CrissCross::System::MutexHolder lock ( &m );
	phase = NOTHING;
	kind = BLACKLIST;
	last = -1;
	by = agent = "";
	explained = warned = false;
	opens.SetDate ( 0, 0, 0, 1, 1, 1970 );
	opensbreakin.SetDate ( 0, 0, 0, 1, 1, 1970 );
	alone.clear ();
	due.SetDate ( 0, 0, 0, 1, 1, 1970 );
	quiet.SetDate ( &due );
	nextlook.SetDate ( &due );

}

void Affairs::Dirty ()
{

	Plot ().Dirty ();

}

// ============================================================================
// Whether something may happen


int Affairs::Switch ()
{

	Option const *option = app->GetOptions ()->GetOption ( "game_attacks" );
	return option ? option->value : 0;

}

bool Affairs::StoryRuns ()
{

	return Plot ().StoryRuns ();

}

bool Affairs::DueSoon ()
{

	Date limit;
	limit.SetDate ( &(game->GetWorld ()->date) );
	limit.AdvanceHour ( AFFAIR_DUE_HOURS );
	LList <Mission *> const &missions = game->GetWorld ()->GetPlayer ()->missions;
	for ( size_t i = 0; i < missions.size (); ++i )
		if ( missions.get (i)->GetDueDate () && missions.get (i)->GetDueDate ()->Before ( &limit ) ) return true;
	return false;

}

bool Affairs::MustWait ( int kind )
{

	if ( StoryRuns () || Plot ().rival.Racing () || DueSoon () || TheSatellites ().PassNow () ) return true;
#ifndef MOD_PORT
	if ( Plot ().affairs.rehearsal ) return false;
#endif
	return ( kind == BREAKIN && game->GetWorld ()->GetPlayer ()->IsConnected () ) || ( kind == FRAMING && !Framing::Possible () );

}

bool Affairs::Unlocked ( int kind )
{

	int const rating = game->GetWorld ()->GetPlayer ()->rating.uplinkrating;
	if ( kind <= TALK ) return rating >= STRIKE_MINRATING;
	if ( Switch () == 2 || rating < ( kind == BREAKIN ? AFFAIR_RATING_BREAKIN : AFFAIR_RATING_FRAMING ) ) return false;
	Affairs const &affairs = Plot ().affairs;
#ifndef MOD_PORT
	if ( affairs.rehearsal ) return true;
#endif
	if ( kind == BREAKIN ) return affairs.warned && !game->GetWorld ()->date.Before ( &(affairs.opensbreakin) );
	return affairs.explained && !game->GetWorld ()->date.Before ( &(affairs.opens) );

}

int Affairs::Price ( char const *title )
{

	for ( int i = 0; i < NUM_STARTINGSOFTWAREUPGRADES; ++i ) if ( strcmp ( SOFTWARE_UPGRADES [i].name, title ) == 0 ) return SOFTWARE_UPGRADES [i].cost;
	return 0;

}

bool Affairs::Announce ( int rating, bool &told, Date &from )
{

	if ( told || Switch () == 2 || game->GetWorld ()->GetPlayer ()->rating.uplinkrating < rating ) return false;
#ifndef MOD_PORT
	if ( rehearsal ) return false;
#endif
	{
		CrissCross::System::MutexHolder lock ( &m );
		told = true;
		InDays ( from, AFFAIR_UNLOCK_DAYS );
	}
	Dirty ();
	return true;

}

static std::string Offer ( char const *title )							// With its price
{

	char text [96];
	UplinkSnprintf ( text, sizeof ( text ), "%s, %d credits", title, Affairs::Price ( title ) );
	return text;

}

void Affairs::Explain ()
{

	if ( Announce ( AFFAIR_RATING_FRAMING, explained, opens ) ) Write ( "internal@uplinkcorp.net", "People know your name now",
			"You are good enough to be noticed, and not only by clients. From now on somebody may pay another agent to harm you. It happens to everybody at your level, and we cannot prevent it.\n\n"
			"They like to make you look guilty: with a line in your criminal record, or with your address in the logs of a company that trusts you. Both can be removed like any other entry or log. If you are quick, it costs you nothing.\n\n"
			"Our shop has something that helps:\n\n"
			+ Offer ( "Record_Monitor" ) + ". Install it in the Global Criminal Database, and it tells you at once when your record changes, and where the change came from.\n"
			+ Offer ( "Traceroute" ) + ". Fake servers are about, and jobs that lead to them. It shows you one before you connect.\n\n"
			"There is always a sign before something happens. Read your mail.\n\nUplink Corporation" );

	if ( Announce ( AFFAIR_RATING_BREAKIN, warned, opensbreakin ) ) Write ( "internal@uplinkcorp.net", "Look after your gateway",
			"What you do to others, others can do to you. Agents of your level are worth a visit, so somebody may be paid to break into your gateway.\n\n"
			"You always get rid of them for free. A window opens when they come, and Cut the line throws them out. You cannot connect anywhere for 12 hours after that, and you do not find out who it was.\n\n"
			"If you want to know, or keep them out for longer, our shop has this:\n\n"
			+ Offer ( "HUD_PcSecure" ) + ". A panel for your gateway, with a lock. The others need it.\n"
			+ Offer ( "PC_Firewall" ) + ". Holds them up.\n"
			+ Offer ( "PC_TraceBack" ) + ". Finds out who they are, also when you cut the line.\n"
			+ Offer ( "PC_Vault" ) + ". Keeps some of your files from them.\n"
			+ Offer ( "Decoy_Maker" ) + ". Gives them something to steal, and tells you where they took it.\n\nUplink Corporation" );

}

bool Affairs::Possible ( int kind, std::string const &by )
{

	Affairs const &affairs = Plot ().affairs;
	Rival const &rival = Plot ().rival;
	Company const *company = by.empty () ? NULL : Find ( by );

#ifndef MOD_PORT
	if ( affairs.rehearsal && by.empty () == ( kind == RACE || kind == TALK ) )
		return kind > BOUNTY || company->opinion <= RELATION_HOSTILE;
#endif

	if ( kind == RACE || kind == TALK ) return by.empty () && rival.CanAct ( kind );
	if ( !Relations::Ordinary ( company ) || affairs.IsLeftAlone ( by ) ) return false;

	switch ( kind ) {
		case BLACKLIST	:	return Plot ().relations.CanStrike ( company );
		case BOUNTY		:	return Plot ().relations.CanStrike ( company ) && rival.TakesBounty ();
		case FRAMING	:	return Framing::Possible () && !Plot ().framing.Active ();
		case BREAKIN	:	return !Plot ().breakin.Running ();
		case TRAP		:	return Plot ().traps.Possible ();
		default			:	return false;
	}

}

int Affairs::Chance () const
{

	int hostile = 0;
	DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i )
		if ( all->valid (i) && all->get (i)->opinion <= RELATION_HOSTILE && Relations::Ordinary ( all->get (i) ) ) ++hostile;
	delete all;

	Rival const &rival = Plot ().rival;
	bool const enemy = rival.State () == Rival::ACTIVE && rival.Attitude () == Rival::ENEMY;
	return AFFAIR_CHANCE + std::min ( hostile * AFFAIR_CHANCE_HOSTILE, AFFAIR_CHANCE_HOSTILE_MOST ) + ( enemy ? AFFAIR_CHANCE_ENEMY : 0 );

}

void Affairs::LeaveAlone ( std::string const &company, int days )
{

	{
		CrissCross::System::MutexHolder lock ( &m );
		InDays ( alone [company], days );
	}
	Dirty ();

}

bool Affairs::IsLeftAlone ( std::string const &company ) const
{

	std::map <std::string, Date>::const_iterator const found = alone.find ( company );
	return found != alone.end () && game->GetWorld ()->date.Before ( &(found->second) );

}

// ============================================================================
// Who does what


// First enemies, then those who think badly of the player, then those who fear them

std::vector <std::string> Affairs::Candidates ( int tier ) const
{

	std::vector <std::string> names;
	Rival const &rival = Plot ().rival;
	if ( tier == 0 && rival.State () == Rival::ACTIVE && rival.Attitude () == Rival::ENEMY ) names.push_back ( "" );

	DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i ) {

		Company const *company = all->valid (i) ? all->get (i) : NULL;
		if ( !company ) continue;
		if ( tier < 2 ) {
			if ( company->opinion < 0 && ( company->opinion <= RELATION_HOSTILE ) == ( tier == 0 ) && Relations::Ordinary ( company ) ) names.push_back ( company->name );
			continue;
		}
		if ( company->opinion <= RELATION_FRIENDLY ) continue;
		std::vector <std::string> const rivals = Relations::Rivals ( company );
		for ( size_t j = 0; j < rivals.size (); ++j )
			if ( Find ( rivals [j] )->opinion < RELATION_FRIENDLY && std::find ( names.begin (), names.end (), rivals [j] ) == names.end () ) names.push_back ( rivals [j] );

	}
	delete all;

	for ( size_t i = names.size (); i > 1; --i ) std::swap ( names [i - 1], names [NumberGenerator::RandomNumber ( (int) i )] );
	return names;

}

void Affairs::Choose ()
{

	// The same kind again only when nobody can do anything else

	for ( int again = 0; again < 2; ++again )
		for ( int tier = 0; tier < 3; ++tier ) {

			std::vector <std::string> const names = Candidates ( tier );
			for ( size_t i = 0; i < names.size (); ++i ) {

				std::vector <int> kinds;
				for ( int j = 0; j < NUM_KINDS; ++j ) if ( ( again || j != last ) && Unlocked (j) && Possible ( j, names [i] ) ) kinds.push_back (j);
				if ( kinds.empty () ) continue;
				Begin ( kinds [NumberGenerator::RandomNumber ( (int) kinds.size () )], names [i] );
				return;

			}

		}

}

// ============================================================================
// Mail


void Affairs::Write ( std::string const &from, char const *subject, std::string const &body )
{

	Message *message = new Message ();
	message->SetTo ( "PLAYER" );
	message->SetFrom ( from.c_str () );
	message->SetSubject ( subject );
	message->SetBody ( body.c_str () );
	message->Send ();

}

std::string Affairs::Friend ( std::string &signature )
{

	Rival const &rival = Plot ().rival;
	if ( rival.State () == Rival::ACTIVE && rival.Attitude () == Rival::ALLY ) {
		signature = rival.Handle ();
		return rival.Address ();
	}

	Company const *best = NULL;
	DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i ) {
		Company const *company = all->valid (i) ? all->get (i) : NULL;
		if ( company && company->opinion >= RELATION_FRIENDLY && ( !best || company->opinion > best->opinion ) && Relations::Ordinary ( company ) ) best = company;
	}
	delete all;
	signature = best ? std::string ( "The management of " ) + best->name : "Uplink Corporation";
	return best ? std::string ( "internal@" ) + NameGenerator::GenerateEmailDomain ( best->name ) + ".net" : "internal@uplinkcorp.net";

}

// ============================================================================
// The course of an affair


bool Affairs::Begin ( int newkind, std::string const &newby )
{

	UplinkAssert ( newkind >= 0 && newkind < NUM_KINDS );
	if ( phase != NOTHING || StoryRuns () || Plot ().rival.Racing () || !Unlocked ( newkind ) || !Possible ( newkind, newby ) ) return false;

	bool const strike = newkind == BLACKLIST || newkind == BOUNTY, own = newkind == RACE || newkind == TALK;
	{
		CrissCross::System::MutexHolder lock ( &m );
		phase = WARNED;
		kind = last = newkind;
		by = newby;
		agent = "";
		InDays ( due, own ? 0 : strike ? AFFAIR_WARN_STRIKE : Between ( AFFAIR_WARN_LEAST, AFFAIR_WARN_MOST ) );
	}
	Dirty ();

#ifndef MOD_PORT
	if ( rehearsal ) return true;
#endif

	Plot ().rival.EndBet ();
	Diary::Write ( "affair", std::string ( "Warning: " ) + NAMES [kind] + " of " + ( by.empty () ? "the rival" : by ) );
	if ( own ) Attack ();
	else {
		HUDInterface::NormalSpeed ();
		if ( strike ) Plot ().relations.Warn ( Find ( by ), kind );
		else WriteWarning ();
	}
	return true;

}

void Affairs::WriteWarning () const
{

	std::string signature;
	std::string const from = Friend ( signature );

	if ( kind == BREAKIN ) {
		Date day;
		day.SetDate ( &due );
		day.AdvanceDay ( Between ( -1, 1 ) );
		std::string const when = day.GetShortString ();
		static char const *const scans [] = {
			"Somebody has scanned your gateway, from the outside and very slowly. People do that when they want to come back.",
			"Your gateway is on a list that I was shown today. Next to it stood a day, and the word \"visit\".",
			"I know somebody who boasts too much. This time they have boasted about your gateway, and that they already know how to get in."
		};
		Write ( from, "Your gateway was scanned", std::string ( scans [NumberGenerator::RandomNumber ( 3 )] ) + "\n\nI think it will be on " + when.substr ( when.rfind ( ' ' ) + 1 ) + ", a day earlier or later.\n\n"
				"They only come while your line is free. When it happens, a window tells you, and you can cut the line at any time. Then you cannot connect anywhere for half a day, but nothing is lost.\n\n" + signature );
		return;
	}

	static char const *const texts [] = {
		"Somebody is asking about you. Which computers you use, who pays you, what your real name is. The questions were very polite, and that is what worries me.",
		"I was offered money today for everything I know about you. I said that I know nothing. The next one they ask may need the money.",
		"Your name was mentioned in a conversation that I should not have heard. It was not about your birthday."
	};
	Write ( from, "Somebody asks about you", std::string ( texts [NumberGenerator::RandomNumber ( 3 )] ) +
			"\n\nI do not know what they want to do. If I were you, I would keep an eye on my record and my mail for the next days, and have my tools ready. And I would look twice at jobs that pay too well.\n\n" + signature );

}

bool Affairs::Visit ()
{

	::Agent *who = Trail::DrawAgent ();
	if ( !who ) return false;
	{
		CrissCross::System::MutexHolder lock ( &m );
		agent = who->name;
	}
	Dirty ();
	Plot ().breakin.Begin ( who, by );
	return true;

}

bool Affairs::Frame ()
{

	::Agent *who = Trail::DrawAgent ();
	if ( !who || !Plot ().framing.Begin ( by, who ) ) return false;
	{
		CrissCross::System::MutexHolder lock ( &m );
		agent = who->name;
		due.SetDate ( &(Plot ().framing.Until ()) );
	}
	Dirty ();
	return true;

}

void Affairs::Attack ()
{

	static int const LONGEST [] = { BLACKLIST_DAYS + 1, AFFAIR_BOUNTY_DAYS, AFFAIR_BOUNTY_DAYS, 1, FRAMING_DAYS, 1, TRAP_DAYS };
	{
		CrissCross::System::MutexHolder lock ( &m );
		phase = RUNNING;
		InDays ( due, LONGEST [kind] );
	}
	Dirty ();

#ifndef MOD_PORT
	if ( rehearsal ) {
		static int const USUAL [] = { BLACKLIST_DAYS, 8, 8, 0, 5, 0, 10 };
		InDays ( due, USUAL [kind] );
		return;
	}
#endif

	Diary::Write ( "affair", std::string ( "Attack: " ) + NAMES [kind] );
	switch ( kind ) {

		case BLACKLIST	:
		case BOUNTY		:
			if ( Find ( by )->opinion > RELATION_HOSTILE ) {
				End ( "they have calmed down" );
				break;
			}
			Plot ().relations.Strike ( Find ( by ), kind == BOUNTY ? Relations::STRIKE_BOUNTY : Relations::STRIKE_BLACKLIST );
			if ( kind == BOUNTY && !Plot ().rival.Forcing () ) {				// The agent was not available
				CrissCross::System::MutexHolder lock ( &m );
				kind = BLACKLIST;
				InDays ( due, LONGEST [BLACKLIST] );
			}
			break;

		case RACE		:	Plot ().rival.Act ( RACE );			break;
		case TALK		:	Plot ().rival.Act ( TALK );
							End ( "done" );						break;
		case FRAMING	:	if ( !Frame () ) End ( "nobody could do it" );	break;
		case BREAKIN	:	if ( !Visit () ) End ( "nobody could do it" );	break;
		case TRAP		:	if ( !Plot ().traps.Make ( by ) ) End ( "nobody could do it" );	break;
		default			:	UplinkAbort ( "Unrecognised affair" );

	}

}

bool Affairs::Gone () const
{

	Rival const &rival = Plot ().rival;
	if ( kind == RACE || kind == TALK ) return rival.State () != Rival::ACTIVE;
	if ( !Relations::Ordinary ( Find ( by ) ) ) return true;
	if ( agent.empty () ) return false;
	Person const *person = game->GetWorld ()->GetPerson ( agent.c_str () );
	return !person || person->GetStatus () != PERSON_STATUS_NONE;

}

bool Affairs::Over () const
{

	bool const late = !game->GetWorld ()->date.Before ( &due );
#ifndef MOD_PORT
	if ( rehearsal ) return late;
#endif
	switch ( kind ) {
		case BLACKLIST	:	return Plot ().relations.Blacklists ().count ( by ) == 0;
		case BOUNTY		:
		case RACE		:	return !Plot ().rival.Racing () && ( late || !Plot ().rival.Forcing () );
		case FRAMING	:	return !Plot ().framing.Active ();		// It ends by itself, solved or not
		case BREAKIN	:	return !Plot ().breakin.Running ();
		case TRAP		:	return !Traps::Open ();
		default			:	return late;
	}

}

void Affairs::Rest ()
{

	int const times = Switch () == 1 ? 2 : 1;
	{
		CrissCross::System::MutexHolder lock ( &m );
		phase = QUIET;
		by = agent = "";
		InDays ( quiet, Between ( AFFAIR_QUIET_LEAST * times, AFFAIR_QUIET_MOST * times ) );
	}
	Dirty ();

}

void Affairs::Withdraw ()
{

#ifndef MOD_PORT
	if ( rehearsal ) return;
#endif
	if ( phase != RUNNING ) return;
	switch ( kind ) {
		case BLACKLIST	:	Plot ().relations.RemoveBlacklist ( by );	break;
		case BOUNTY		:
		case RACE		:	Plot ().rival.StopRace ();					break;
		case FRAMING	:	Plot ().framing.TakeBack ();				break;
		case BREAKIN	:	Plot ().breakin.Leave ();					break;
		case TRAP		:	Plot ().traps.Withdraw ();					break;
		default			:	break;
	}

}

void Affairs::End ( char const *result )
{

	if ( !Active () ) return;
	Diary::Write ( "affair", std::string ( "End: " ) + NAMES [kind] + ", " + result );
	if ( ( kind == BOUNTY || kind == RACE ) && phase == RUNNING ) Withdraw ();			// Nobody waits for a job any more
	Rest ();

}

void Affairs::CallOff ()
{

	if ( !Active () ) return;
	Diary::Write ( "affair", std::string ( "Called off: " ) + NAMES [kind] );
	Withdraw ();
	Rest ();

}

void Affairs::Accepted ( Mission *mission ) const
{

	UplinkAssert ( mission );
	if ( !Active () || mission->surprise != SURPRISE_UNDECIDED ) return;
	mission->surprise = SURPRISE_NONE;
	mission->Dirty ();

}

void Affairs::Update ()
{

	Date *now = &(game->GetWorld ()->date);
	Explain ();

	if ( Active () ) {
		if ( StoryRuns () || ( kind > TALK && Switch () == 2 ) )	CallOff ();
		else if ( Gone () ) {
			Withdraw ();
			End ( "nobody is behind it any more" );
		}
		else if ( phase == WARNED ) {
			if ( now->Before ( &due ) ) return;
			Date last;
			last.SetDate ( &due );
			last.AdvanceDay ( AFFAIR_WAIT_MOST );
			if ( !MustWait ( kind ) )				Attack ();
			else if ( !now->Before ( &last ) )		CallOff ();			// Else nothing would ever happen again
		}
		else if ( Over () )							End ( "over" );
		return;
	}

	if ( phase == QUIET && !now->Before ( &quiet ) ) {
		CrissCross::System::MutexHolder lock ( &m );
		phase = NOTHING;
	}
	if ( now->Before ( &nextlook ) ) return;
	{
		CrissCross::System::MutexHolder lock ( &m );
		InDays ( nextlook, 1 );
		for ( std::map <std::string, Date>::iterator i = alone.begin (); i != alone.end (); )
			if ( now->Before ( &(i->second) ) ) ++i;
			else alone.erase ( i++ );
	}
	Dirty ();
	if ( phase != NOTHING || game->GetWorld ()->GetPlayer ()->rating.uplinkrating < STRIKE_MINRATING ) return;
	if ( NumberGenerator::RandomNumber ( Switch () == 1 ? 200 : 100 ) < Chance () ) Choose ();

}

// ============================================================================
// Lines: name;value


void Affairs::Load ( DataFormat *data )
{

	Clear ();
	char const *text = data->getData ( "affairs" );
	std::string rest = text ? text : "";

	while ( !rest.empty () ) {

		size_t const end = rest.find ( '\n' );
		std::string const line = rest.substr ( 0, end );
		rest = end == std::string::npos ? "" : rest.substr ( end + 1 );
		size_t const split = line.find ( ';' );
		if ( split == std::string::npos ) continue;
		std::string const key = line.substr ( 0, split ), value = line.substr ( split + 1 );
		int const number = atoi ( value.c_str () );

		if		( key == "phase" )	phase = number;
		else if ( key == "kind" )	kind = number;
		else if ( key == "last" )	last = number;
		else if ( key == "by" )		by = value;
		else if ( key == "agent" )	agent = value;
		else if ( key == "due" )	due.SetDate ( value.c_str () );
		else if ( key == "quiet" )	quiet.SetDate ( value.c_str () );
		else if ( key == "next" )	nextlook.SetDate ( value.c_str () );
		else if ( key == "opens" ) {
			explained = true;
			opens.SetDate ( value.c_str () );
		}
		else if ( key == "opensbreakin" ) {
			warned = true;
			opensbreakin.SetDate ( value.c_str () );
		}
		else if ( key == "alone" )	alone [value.substr ( 0, value.find ( ';' ) )].SetDate ( value.substr ( value.find ( ';' ) + 1 ).c_str () );

	}

}

void Affairs::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );

	char numbers [64];
	UplinkSnprintf ( numbers, sizeof ( numbers ), "phase;%d\nkind;%d\nlast;%d\n", phase, kind, last );
	std::string text = std::string ( numbers ) + "by;" + by + "\nagent;" + agent + "\ndue;" + due.GetSaveString () + "\nquiet;" + quiet.GetSaveString () +
					   "\nnext;" + nextlook.GetSaveString () + "\n";
	if ( explained ) text += std::string ( "opens;" ) + opens.GetSaveString () + "\n";
	if ( warned ) text += std::string ( "opensbreakin;" ) + opensbreakin.GetSaveString () + "\n";
	for ( std::map <std::string, Date>::const_iterator i = alone.begin (); i != alone.end (); ++i ) text += "alone;" + i->first + ";" + i->second.GetSaveString () + "\n";
	data->insert ( "affairs", text.c_str (), DataFormat::TYPE_STRING );

}
