#ifdef WIN32
#include <windows.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

#include "soundgarden.h"
#include "vanbakel.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "interface/interface.h"
#include "interface/localinterface/hud_interface.h"
#include "interface/taskmanager/taskmanager.h"

#include "game/game.h"
#include "game/diary.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/agent.h"
#include "world/player.h"
#include "world/company/company.h"
#include "world/company/mission.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/generator/affairs.h"
#include "world/generator/breakin.h"
#include "world/generator/filetexts.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/relations.h"
#include "world/generator/trail.h"

#include "mmgr.h"


static char const WINDOW [] = "Intruder";
static char const DECOY [] = "DECOY";

// Nobody needs these for a job, and Uplink sells them again

static char const *const SPARE [] = { "Compressor", "Defrag", "Encrypter", "File_Viewer", "IP_Lookup", "IP_Probe", "Ping", "Traceroute" };


static Player *Me ()
{

	return game->GetWorld ()->GetPlayer ();

}

static std::vector <std::string> Split ( std::string text, char mark )
{

	std::vector <std::string> parts;
	for ( size_t at = text.find ( mark ); at != std::string::npos; at = text.find ( mark ) ) {
		parts.push_back ( text.substr ( 0, at ) );
		text = text.substr ( at + 1 );
	}
	parts.push_back ( text );
	return parts;

}

static bool IsRunning ( char const *program )
{

	LList <TaskWrapper *> *tasks = SvbGetTaskList ();
	for ( size_t i = 0; i < tasks->size (); ++i )
		if ( tasks->valid (i) && strcmp ( tasks->get (i)->name, program ) == 0 ) return true;
	return false;

}

static void CloseWindow ()
{

	LList <TaskWrapper *> *tasks = SvbGetTaskList ();
	for ( size_t i = 0; i < tasks->size (); ++i )
		if ( tasks->valid (i) && strcmp ( tasks->get (i)->name, WINDOW ) == 0 ) {
			SvbRemoveTask ( tasks->get (i)->pid );
			return;
		}

}


BreakIn::BreakIn ()
{

	step = NOBODY;
	seconds [0] = seconds [1] = seconds [2] = 0;
	unfinished = cut = false;

}

void BreakIn::Dirty ()
{

	game->GetWorld ()->plotgenerator.Dirty ();

}

DataBank &BreakIn::Memory ()
{

	return Me ()->GetGateway ( GATEWAYSTATUS_FILES )->databank;

}

// ============================================================================
// What they want


bool BreakIn::IsDecoy ( Data const *file )
{

	return file && file->contents && strncmp ( file->contents, DECOY, strlen ( DECOY ) ) == 0;

}

bool BreakIn::OfOpenJob ( Data const *file )
{

	for ( size_t i = 0; i < Me ()->missions.size (); ++i ) {
		Mission const *mission = Me ()->missions.get (i);
		char const *const needed [] = { mission->completionA, mission->completionB, mission->completionC, mission->completionD, mission->completionE };
		for ( int j = 0; j < 5; ++j ) if ( strstr ( needed [j], file->title ) ) return true;
	}
	return false;

}

bool BreakIn::Spare ( Data const *file )
{

	if ( file->TYPE != DATATYPE_PROGRAM || file->vault || IsRunning ( file->title ) ) return false;
	int const count = sizeof ( SPARE ) / sizeof ( SPARE [0] );
	bool known = false;
	for ( int i = 0; i < count; ++i ) known = known || strcmp ( file->title, SPARE [i] ) == 0;
	for ( int i = 0; known && i < NUM_STARTINGSOFTWAREUPGRADES; ++i ) {
		ComputerUpgrade const &sold = SOFTWARE_UPGRADES [i];
		if ( strcmp ( sold.name, file->title ) == 0 && sold.data == (int) file->version )
			return sold.cost <= BREAKIN_PROGRAM_MOST && sold.cost <= Me ()->GetBalance () / 100 * BREAKIN_PROGRAM_SHARE;
	}
	return false;

}

std::string BreakIn::Takes ()
{

	DataBank const &memory = Memory ();
	std::vector <std::string> files, programs;

	for ( size_t i = 0; i < memory.GetDataSize (); ++i ) {
		Data const *file = memory.GetDataFile (i);
		if ( !file ) continue;
		if ( IsDecoy ( file ) ) return std::string ( "decoy;" ) + file->title;
		if ( file->TYPE == DATATYPE_DATA && !file->vault && !FileTexts::Owner ( file ).empty () && !OfOpenJob ( file ) ) files.push_back ( file->title );
		if ( Spare ( file ) ) programs.push_back ( file->title );
	}

	std::string result;
	for ( int i = 0; i < BREAKIN_FILES && !files.empty (); ++i ) {
		size_t const which = NumberGenerator::RandomNumber ( (int) files.size () );
		result += ( result.empty () ? "files;" : ";" ) + files [which];
		files.erase ( files.begin () + which );
	}
	if ( result.empty () && !programs.empty () ) result = "program;" + programs [NumberGenerator::RandomNumber ( (int) programs.size () )];
	return result;

}

void BreakIn::Take ()
{

	std::string const found = Takes ();
	std::vector <std::string> const parts = Split ( found, ';' );
	{
		CrissCross::System::MutexHolder lock ( &m );
		taken = found;
	}
	Dirty ();
	DataBank &memory = Memory ();

	if ( parts [0] == "files" ) {

		// They only take copies, but the owners hear where the files were

		std::vector <std::string> owners;
		for ( size_t i = 1; i < parts.size (); ++i ) {
			Data const *file = memory.get ( parts [i].c_str () );
			std::string const owner = file ? FileTexts::Owner ( file ) : "";
			if ( !owner.empty () && std::find ( owners.begin (), owners.end (), owner ) == owners.end () ) owners.push_back ( owner );
		}
		for ( size_t i = 0; i < owners.size (); ++i ) {
			Company *owner = game->GetWorld ()->GetCompany ( owners [i].c_str () );
			if ( Relations::Ordinary ( owner ) ) Relations::Change ( owner, BREAKIN_FILES_OPINION );
		}

	}
	else if ( parts [0] == "program" ) {

		for ( size_t i = 0; i < memory.GetDataSize (); ++i ) {
			Data const *file = memory.GetDataFile (i);
			if ( !file || parts [1] != file->title || !Spare ( file ) ) continue;
			memory.RemoveDataFile (i);
			break;
		}

	}

}

// ============================================================================
// The course


void BreakIn::SetStep ( int newstep )
{

	{
		CrissCross::System::MutexHolder lock ( &m );
		step = newstep;
	}
	Dirty ();
	if ( step == NOBODY ) CloseWindow ();

}

void BreakIn::Begin ( ::Agent *who, std::string const &forwhom )
{

	UplinkAssert ( who );
	int const all = BREAKIN_LEAST + NumberGenerator::RandomNumber ( BREAKIN_SPREAD + 1 );
	{
		CrissCross::System::MutexHolder lock ( &m );
		agent = who->name;
		company = forwhom;
		taken = "";
		cut = unfinished = false;
		begun.SetDate ( &(game->GetWorld ()->date) );
		seconds [0] = all * BREAKIN_SHARE_IN / 100;
		seconds [1] = seconds [0] + all * BREAKIN_SHARE_LOOK / 100;
		seconds [2] = all;
	}
	SetStep ( GETSIN );
	HUDInterface::NormalSpeed ();
	SgPlaySound ( "sounds/tracebleep.wav", true );
	Update ();

}

int BreakIn::SecondsLeft () const
{

	if ( !Running () ) return 0;
	Date end;
	end.SetDate ( &begun );
	end.AdvanceSecond ( seconds [step - 1] );
	Date now;
	now.SetDate ( &(game->GetWorld ()->date) );
	int left = 0;
	while ( now.Before ( &end ) && left < 1000 ) {
		now.AdvanceSecond ( 1 );
		++left;
	}
	return left;

}

float BreakIn::Done () const
{

	if ( !Running () ) return 0.0f;
	int const length = seconds [step - 1] - ( step == GETSIN ? 0 : seconds [step - 2] );
	return length <= 0 ? 1.0f : 1.0f - std::min ( 1.0f, (float) SecondsLeft () / length );

}

void BreakIn::Remember ( std::string const &result )
{

	Visit visit;
	visit.date.SetDate ( &(game->GetWorld ()->date) );
	visit.gateway = Me ()->GetGateway ( GATEWAYSTATUS_FILES )->name;
	visit.result = result;
	{
		CrissCross::System::MutexHolder lock ( &m );
		visits.push_back ( visit );
	}
	Dirty ();

}

bool BreakIn::CutLine ()
{

	if ( !Running () ) return false;
	SetStep ( NOBODY );
	{
		CrissCross::System::MutexHolder lock ( &m );
		cut = true;
		blocked.SetDate ( &(game->GetWorld ()->date) );
		blocked.AdvanceHour ( BREAKIN_BLOCKED_HOURS );
	}
	Remember ( "cut" );
	Diary::Write ( "affair", "The line is cut" );
	game->GetWorld ()->plotgenerator.affairs.End ( "the line was cut" );
	return true;

}

bool BreakIn::Blocked ( Date &until ) const
{

	if ( !cut || !game->GetWorld ()->date.Before ( &blocked ) ) return false;
	until.SetDate ( &blocked );
	return true;

}

void BreakIn::Leave ()
{

	{
		CrissCross::System::MutexHolder lock ( &m );
		cut = false;
	}
	if ( Running () ) SetStep ( NOBODY );

}

void BreakIn::Lost ( Gateway const *gateway )
{

	if ( !Running () || gateway != Me ()->GetGateway ( GATEWAYSTATUS_FILES ) ) return;
	Leave ();
	game->GetWorld ()->plotgenerator.affairs.End ( "the gateway is gone" );

}

// They are out again.  Whoever let them go on finds out where they came from

void BreakIn::Finish ()
{

	std::vector <std::string> const parts = Split ( taken, ';' );
	SetStep ( NOBODY );
	Remember ( parts [0].empty () ? "nothing" : parts [0] );
	Diary::Write ( "affair", "Taken: " + taken );

	Trail &trail = game->GetWorld ()->plotgenerator.trail;
	Person *person = game->GetWorld ()->GetPerson ( agent.c_str () );
	if ( person && person->GetOBJECTID () == OID_AGENT ) trail.Lay ( (Agent *) person, Me ()->GetGateway ( GATEWAYSTATUS_FILES ), company );

	std::string text = "Somebody was in your gateway, and now they are gone. ";
	if ( parts [0] == "decoy" )			text += "They took the first thing they saw, " + parts [1] + ", and looked no further.";
	else if ( parts [0] == "files" )	text += "They have made a copy of " + parts [1] + ( parts.size () > 2 ? " and of " + parts [2] : std::string () ) + ". Your own files are all still there, but the owners will hear where they were.";
	else if ( parts [0] == "program" )	text += "They have deleted " + parts [1] + ". You can buy it again in our shop.";
	else								text += "They found nothing that was worth the trouble, and have left you a note:\n\n\"Is this all you have? I was told that you are somebody.\"";
	if ( trail.Open () ) {
		text += "\n\nThe last address they came from was " + trail.First () + ". It is surely not their own, but its logs know the one before.";
		Me ()->GiveLink ( trail.First ().c_str () );
	}
	Affairs::Write ( "internal@uplinkcorp.net", "You had a visitor", text + "\n\nUplink Corporation" );
	game->GetWorld ()->plotgenerator.affairs.End ( "they have left" );

}

void BreakIn::Update ()
{

	if ( unfinished ) {
		unfinished = false;
		CutLine ();
	}

	if ( Running () ) {
		while ( Running () && SecondsLeft () == 0 ) {
			if ( step == TAKES ) Finish ();
			else {
				SetStep ( step + 1 );
				if ( step == TAKES ) Take ();
			}
		}
		if ( Running () && !IsRunning ( WINDOW ) ) game->GetInterface ()->GetTaskManager ()->RunSoftware ( WINDOW, 1.0f );	// Also when it was closed
	}

	if ( visits.empty () || game->GetWorld ()->date.DaysSince ( visits [0].date ) <= BREAKIN_VISIT_DAYS ) return;
	{
		CrissCross::System::MutexHolder lock ( &m );
		visits.erase ( visits.begin () );
	}
	Dirty ();

}

// ============================================================================
// Lines: name;value, and visit;date;result;gateway


void BreakIn::Load ( DataFormat *data )
{

	char const *text = data->getData ( "breakin" );
	std::vector <std::string> const lines = Split ( text ? text : "", '\n' );

	for ( size_t i = 0; i < lines.size (); ++i ) {

		std::vector <std::string> const parts = Split ( lines [i], ';' );
		if ( parts.size () < 2 ) continue;
		if ( parts [0] == "running" ) {						// Whoever quits has pulled the plug
			unfinished = true;
			step = GETSIN;
			seconds [0] = seconds [1] = seconds [2] = 1000;
			begun.SetDate ( &(game->GetWorld ()->date) );
		}
		else if ( parts [0] == "blocked" ) {
			cut = true;
			blocked.SetDate ( parts [1].c_str () );
		}
		else if ( parts [0] == "visit" && parts.size () >= 4 ) {
			Visit visit;
			visit.date.SetDate ( parts [1].c_str () );
			visit.result = parts [2];
			visit.gateway = parts [3];
			visits.push_back ( visit );
		}

	}

}

void BreakIn::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );
	std::string text;
	if ( step != NOBODY ) text += "running;1\n";
	if ( cut ) text += "blocked;" + blocked.GetSaveString () + "\n";
	for ( size_t i = 0; i < visits.size (); ++i ) text += "visit;" + visits [i].date.GetSaveString () + ";" + visits [i].result + ";" + visits [i].gateway + "\n";
	data->insert ( "breakin", text.c_str (), DataFormat::TYPE_STRING );

}
