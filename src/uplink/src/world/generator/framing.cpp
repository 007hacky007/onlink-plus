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

#include "interface/taskmanager/mimic.h"

#include "game/game.h"
#include "game/diary.h"
#include "game/data/data.h"
#include "interface/localinterface/hud_interface.h"

#include "world/world.h"
#include "world/agent.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/computer/logbank.h"
#include "world/computer/recordbank.h"
#include "world/generator/affairs.h"
#include "world/generator/framing.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/outside.h"
#include "world/generator/prototypes.h"
#include "world/generator/recordgenerator.h"
#include "world/generator/relations.h"
#include "world/generator/routes.h"
#include "world/generator/trail.h"

#include "mmgr.h"


static char const DATABASE [] = "Global Criminal Database";
static char const MONITOR [] = "Record_Monitor";

// Words that the database knows already.  An arrest takes a broken parole, and that is never one of them

static char const *const ENTRIES [] = {
	"Illegal modification of credit rating",
	"Theft of sensitive data",
	"Illegally transfering funds",
	"Falsifying academic results"
};
static int const NUM_ENTRIES = sizeof ( ENTRIES ) / sizeof ( ENTRIES [0] );


static std::string Number ( int number )
{

	char text [32];
	UplinkSnprintf ( text, sizeof ( text ), "%d", number );
	return text;

}

static Player *Me ()
{

	return game->GetWorld ()->GetPlayer ();

}

static void InDays ( Date &date, int days )
{

	date.SetDate ( &(game->GetWorld ()->date) );
	date.AdvanceDay ( days );

}


Framing::Framing ()
{

	form = NONE;
	told = watching = false;
	visit = 0;

}

void Framing::Dirty ()
{

	game->GetWorld ()->plotgenerator.Dirty ();

}

// ============================================================================
// Whether and where


bool Framing::Possible ()
{

	return Prototypes::Owned ( "Password_Breaker" ) && ( Prototypes::Owned ( "Proxy_Bypass" ) || Prototypes::Owned ( "Proxy_Disable" ) ) &&
		   Prototypes::Owned ( "VDPIN_Cracker" ) && Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->HasSYSUpgrade ( SYSUPGRADE_VDPINVIEW ) &&
		   Prototypes::Owned ( "Log_Deleter" );

}

Computer *Framing::Database ()
{

	return game->GetWorld ()->GetComputer ( DATABASE );

}

bool Framing::IsDatabase ( Computer const *comp )
{

	return comp && strcmp ( comp->name, DATABASE ) == 0;

}

Computer *Framing::Server ( Company const *company )
{

	Computer *comp = game->GetWorld ()->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( company->name ) );
	return comp && comp->isrunning && comp->isexternallyopen && !Routes::Limit ( comp ) && !comp->security.IsRunning_AccessControl () && !comp->security.IsRunning_Gateway () ? comp : NULL;

}

std::vector <Company *> Framing::Victims ( std::string const &by )
{

	std::vector <Company *> victims;
	DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i ) {
		Company *company = all->valid (i) ? all->get (i) : NULL;
		if ( company && company->opinion > 0 && by != company->name && Relations::Ordinary ( company ) && Server ( company ) ) victims.push_back ( company );
	}
	delete all;
	return victims;

}

std::vector <std::string> Framing::Lines ( char const *conviction )
{

	std::vector <std::string> lines;
	std::string rest = conviction ? conviction : "";
	while ( !rest.empty () ) {
		size_t const end = rest.find ( '\n' );
		std::string const line = rest.substr ( 0, end );
		rest = end == std::string::npos ? "" : rest.substr ( end + 1 );
		if ( line.find_first_not_of ( " \r" ) != std::string::npos && line.find ( "None" ) == std::string::npos ) lines.push_back ( line );
	}
	return lines;

}

static void Write ( CriminalRecord *record, std::vector <std::string> const &lines )
{

	std::string text;
	for ( size_t i = 0; i < lines.size (); ++i ) text += lines [i] + "\n";				// Clients count the ends of lines
	record->setConviction ( text.empty () ? "None" : text.c_str () );

}

int Framing::Penalty ( int balance )
{

	return balance <= 0 ? 0 : std::min ( balance / 100 * FRAMING_PENALTY + balance % 100 * FRAMING_PENALTY / 100, FRAMING_PENALTY_MOST );

}

// ============================================================================
// The course


bool Framing::MakeEntry ( std::string const &by, ::Agent *agent )
{

	CriminalRecord *record = (CriminalRecord *) RecordGenerator::GetCriminal ( "PLAYER" );
	if ( !record ) return false;
	std::vector <std::string> lines = Lines ( record->getConviction () );
	std::vector <std::string> possible;
	for ( int i = 0; i < NUM_ENTRIES; ++i ) if ( std::find ( lines.begin (), lines.end (), ENTRIES [i] ) == lines.end () ) possible.push_back ( ENTRIES [i] );
	if ( possible.empty () ) return false;

	{
		CrissCross::System::MutexHolder lock ( &m );
		form = ENTRY;
		entry = possible [NumberGenerator::RandomNumber ( (int) possible.size () )];
		InDays ( tell, watching ? 0 : FRAMING_TOLD_DAYS );
		InDays ( until, FRAMING_DAYS );
	}
	lines.push_back ( entry );
	Write ( record, lines );
	game->GetWorld ()->plotgenerator.trail.Lay ( agent, Database (), by );
	return true;

}

bool Framing::MakeLog ( std::string const &by, ::Agent *agent )
{

	std::vector <Company *> const victims = Victims ( by );
	if ( victims.empty () ) return false;
	Company const *company = victims [NumberGenerator::RandomNumber ( (int) victims.size () )];
	Computer *comp = Server ( company );
	game->GetWorld ()->plotgenerator.trail.Lay ( agent, comp, by );

	// It is not suspicious and has no route, so nobody but the administrator ever looks at it

	if ( comp->logbank.generate ) generateRandomLogs ( &(comp->logbank) );
	AccessLog *log = new AccessLog ();
	log->SetProperties ( &(game->GetWorld ()->date), Outside::Address (), " ", LOG_NOTSUSPICIOUS, LOG_TYPE_CONNECTIONOPENED );
	comp->logbank.AddLog ( log );
	{
		CrissCross::System::MutexHolder lock ( &m );
		form = LOG;
		victim = company->name;
		server = comp->ip;
		made.SetDate ( &(log->date) );
		InDays ( tell, 0 );
		InDays ( until, FRAMING_LOG_DAYS );
	}
	return true;

}

bool Framing::Begin ( std::string const &by, ::Agent *agent )
{

	UplinkAssert ( agent );
	if ( Active () ) return false;
	told = false;
	bool const first = NumberGenerator::RandomNumber ( 2 ) == 0;
	bool const done = first ? MakeEntry ( by, agent ) || MakeLog ( by, agent ) : MakeLog ( by, agent ) || MakeEntry ( by, agent );
	if ( !done ) return false;
	Diary::Write ( "affair", form == ENTRY ? "False entry: " + entry : "False log at " + victim );
	Dirty ();
	Update ();
	return true;

}

AccessLog *Framing::TheLog ( size_t *index ) const
{

	VLocation *vl = game->GetWorld ()->GetVLocation ( server.c_str () );
	Computer *comp = vl ? vl->GetComputer () : NULL;
	std::string blamed;
	for ( size_t i = 0; comp && i < comp->logbank.logs.size (); ++i ) {
		AccessLog *log = comp->logbank.logs.valid (i) ? comp->logbank.logs.get (i) : NULL;
		if ( !log || log->TYPE != LOG_TYPE_CONNECTIONOPENED || strcmp ( log->fromname, " " ) != 0 || !Outside::Mine ( log->fromip ) ||
			 !log->date.Equal ( &made ) || Mimic::Blamed ( log, blamed ) ) continue;
		if ( index ) *index = i;
		return log;
	}
	return NULL;

}

bool Framing::Solved () const
{

	if ( form == LOG ) return !TheLog ();
	CriminalRecord const *record = (CriminalRecord const *) RecordGenerator::GetCriminal ( "PLAYER" );
	if ( !record ) return true;
	std::vector <std::string> const lines = Lines ( record->getConviction () );
	return std::find ( lines.begin (), lines.end (), entry ) == lines.end ();

}

void Framing::Clear ()
{

	{
		CrissCross::System::MutexHolder lock ( &m );
		form = NONE;
		entry = victim = server = "";
		told = false;
	}
	Dirty ();

}

void Framing::TakeBack ()
{

	if ( form == ENTRY ) {
		CriminalRecord *record = (CriminalRecord *) RecordGenerator::GetCriminal ( "PLAYER" );
		std::vector <std::string> lines = Lines ( record ? record->getConviction () : NULL );
		std::vector <std::string>::iterator const line = std::find ( lines.begin (), lines.end (), entry );
		if ( line != lines.end () ) {
			lines.erase ( line );
			Write ( record, lines );
		}
	}
	size_t index = 0;
	if ( form == LOG && TheLog ( &index ) ) game->GetWorld ()->GetVLocation ( server.c_str () )->GetComputer ()->logbank.RemoveLog ( (int) index );
	if ( Active () ) Clear ();

}

void Framing::TooLate ()
{

	if ( form == ENTRY ) {

		// Never more than the account has that pays: an overdraft would become a fine, and an unpaid fine costs the gateway

		int const cost = std::min ( Penalty ( Me ()->GetBalance () ), std::max ( Me ()->GetCurrentBalance (), 0 ) );
		if ( cost > 0 ) Me ()->ChangeBalance ( -cost, "Global Criminal Database : Penalty" );
		Affairs::Write ( "internal@uplinkcorp.net", "A penalty from the criminal database", "The criminal database has a new entry about you, and nobody has objected to it. So it counts.\n\n" + entry + "\n\n" +
						 ( cost > 0 ? "A penalty of " + Number ( cost ) + " credits has been taken from your account. That settles the matter, there is nothing else to pay.\n\n"
									: "They wanted to take a penalty from your account and found nothing there. They have decided to let the matter rest.\n\n" ) +
						 "The entry stays in your record until somebody removes it. Clients read it.\n\nUplink Corporation" );
	}
	else {
		Company *company = game->GetWorld ()->GetCompany ( victim.c_str () );
		if ( company ) {
			Relations::Change ( company, FRAMING_LOG_OPINION );
			std::vector <std::string> const partners = Relations::Partners ( company );
			for ( size_t i = 0; i < partners.size (); ++i ) Relations::Change ( game->GetWorld ()->GetCompany ( partners [i].c_str () ), FRAMING_LOG_PARTNERS );
			Affairs::Write ( NameGenerator::GenerateEmailAddress ( company->name, company->administrator ), "I have reported it",
							 std::string ( "Four days are over and your name is still in our logs, so I have told the management. They were disappointed, and they have told our partners why.\n\n" ) +
							 company->administrator + "\nSystem administrator, " + company->name );
		}
	}
	Clear ();

}

// ============================================================================
// Mail


void Framing::Tell ()
{

	{
		CrissCross::System::MutexHolder lock ( &m );
		told = true;
	}
	Dirty ();
	HUDInterface::NormalSpeed ();										// Now the days count

	if ( form == LOG ) {

		Company const *company = game->GetWorld ()->GetCompany ( victim.c_str () );
		Computer const *comp = game->GetWorld ()->GetVLocation ( server.c_str () )->GetComputer ();
		static char const *const texts [] = {
			"I read our logs every morning, somebody has to. Today your gateway is in them. I have never seen you there before, and you have always done good work for us, so I ask you first.",
			"Your address stands in our logs. Either you were here at night, or somebody wants me to think so. I do not get paid to find out which.",
			"There is a connection from your gateway in our logs. My manager likes you, and I like my manager, so you hear it before they do."
		};
		Me ()->GiveLink ( comp->ip );
		Affairs::Write ( NameGenerator::GenerateEmailAddress ( company->name, company->administrator ), "Your name in our logs",
						 std::string ( texts [NumberGenerator::RandomNumber ( 3 )] ) + "\n\n" + comp->name + "\n" + comp->ip + "\n" + made.GetLongString () +
						 "\n\nI have to report it in " + Number ( FRAMING_LOG_DAYS ) + " days. If it is not there any more by then, I will have nothing to report.\n\n" +
						 company->administrator + "\nSystem administrator, " + company->name );
		return;

	}

	Me ()->GiveLink ( Database ()->ip );
	Trail const &trail = game->GetWorld ()->plotgenerator.trail;
	std::string const left = "\n\nWhoever has such an entry pays a tenth of their money, " + Number ( FRAMING_PENALTY_MOST ) + " credits at most. If it is gone in time, nobody pays anything.";

	if ( watching ) {
		if ( trail.Open () ) Me ()->GiveLink ( trail.First ().c_str () );
		Affairs::Write ( MONITOR, "Your record has changed", std::string ( "RECORD MONITOR V1.0\n" ) + DATABASE + "\n\nNew entry: " + entry + "\nDate: " + game->GetWorld ()->date.GetLongString () +
						 ( trail.Open () ? "\nChanged from: " + trail.First () : std::string () ) + "\nCounts in: " + Number ( FRAMING_DAYS ) + " days" + left );
		return;
	}

	std::string signature;
	std::string const from = Affairs::Friend ( signature );
	static char const *const texts [] = {
		"I was looking for somebody else in the criminal database and found you. That line was not there last week, was it?",
		"Congratulations, you are a criminal. At least the database says so since two days ago. I do not believe it, but I am not the one who has to.",
		"Have you read your own record lately? Somebody has, and has added something."
	};
	Affairs::Write ( from, "Read your own record", std::string ( texts [NumberGenerator::RandomNumber ( 3 )] ) + "\n\nNew entry: " + entry + "\nIn: " + DATABASE + "\nCounts in: " + Number ( FRAMING_DAYS - FRAMING_TOLD_DAYS ) +
					 " days" + left + "\n\nThe logs over there may still know who it was.\n\n" + signature );

}

// ============================================================================
// Record_Monitor


void Framing::Watch ()
{

	{
		CrissCross::System::MutexHolder lock ( &m );
		watching = true;
		visit = game->GetWorld ()->GetPlayer ()->GetConnection ()->bounceid;
		InDays ( since, 0 );
	}
	Dirty ();

}

void Framing::Blind ( char const *why )
{

	if ( !watching ) return;
	{
		CrissCross::System::MutexHolder lock ( &m );
		watching = false;
	}
	Dirty ();
	Affairs::Write ( MONITOR, "No answer", std::string ( "RECORD MONITOR V1.0\n" ) + DATABASE + "\n\nThe monitor in the database does not answer any more. " + why + "\n\nNobody watches your record now. Run the program there again to change that." );

}

void Framing::Noticed ( unsigned long later )
{

	if ( later > visit ) Blind ( "Somebody has noticed a visitor there and has cleaned up." );

}

// ============================================================================


void Framing::Update ()
{

	Date *now = &(game->GetWorld ()->date);

	if ( watching ) {
		Date end;
		end.SetDate ( &since );
		end.AdvanceDay ( MONITOR_DAYS );
		if ( !now->Before ( &end ) ) Blind ( "It was removed when the database was brought up to date." );
	}

	if ( !Active () ) return;
	if ( Solved () )								Clear ();
	else if ( !now->Before ( &until ) )				TooLate ();
	else if ( !told && !now->Before ( &tell ) )		Tell ();

}

// ============================================================================
// Lines: name;value


void Framing::Load ( DataFormat *data )
{

	char const *text = data->getData ( "framing" );
	std::string rest = text ? text : "";

	while ( !rest.empty () ) {

		size_t const end = rest.find ( '\n' );
		std::string const line = rest.substr ( 0, end );
		rest = end == std::string::npos ? "" : rest.substr ( end + 1 );
		size_t const split = line.find ( ';' );
		if ( split == std::string::npos ) continue;
		std::string const key = line.substr ( 0, split ), value = line.substr ( split + 1 );

		if		( key == "form" )		form = std::max ( (int) NONE, std::min ( atoi ( value.c_str () ), (int) LOG ) );
		else if ( key == "entry" )		entry = value;
		else if ( key == "victim" )		victim = value;
		else if ( key == "server" )		server = value;
		else if ( key == "made" )		made.SetDate ( value.c_str () );
		else if ( key == "tell" )		tell.SetDate ( value.c_str () );
		else if ( key == "until" )		until.SetDate ( value.c_str () );
		else if ( key == "told" )		told = value == "1";
		else if ( key == "watching" ) {
			watching = true;
			since.SetDate ( value.c_str () );
		}
		else if ( key == "visit" )		visit = strtoul ( value.c_str (), NULL, 10 );

	}

}

void Framing::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );
	std::string text;
	if ( form != NONE )
		text += "form;" + Number ( form ) + "\nentry;" + entry + "\nvictim;" + victim + "\nserver;" + server + "\nmade;" + made.GetSaveString () + "\ntell;" + tell.GetSaveString () +
				"\nuntil;" + until.GetSaveString () + "\ntold;" + ( told ? "1" : "0" ) + "\n";
	if ( watching ) {
		char number [32];
		UplinkSnprintf ( number, sizeof ( number ), "visit;%lu\n", visit );
		text += std::string ( "watching;" ) + since.GetSaveString () + "\n" + number;
	}
	data->insert ( "framing", text.c_str (), DataFormat::TYPE_STRING );

}
