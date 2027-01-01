#ifdef WIN32
#include <windows.h>
#endif

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "game/diary.h"
#include "world/agent.h"
#include "world/message.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/logbank.h"
#include "world/computer/recordbank.h"
#include "world/generator/affairs.h"
#include "world/generator/consequencegenerator.h"
#include "world/generator/contracts.h"
#include "world/generator/filetexts.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/recordgenerator.h"
#include "world/generator/relations.h"
#include "world/generator/rival.h"
#include "world/generator/worldgenerator.h"

#include "mmgr.h"


static char const BET [] = "I bet I am faster";


Rival::Rival ()
{

	state = NONE;
	mood = COMPETITOR;
	tips = 0;
	attitude = arrests = replies = 0;
	jobtaken = instead = askedjail = askedlog = false;

}

void Rival::Dirty () const
{

	game->GetWorld ()->plotgenerator.Dirty ();

}

Agent *Rival::Get () const
{

	Person *person = name.empty () ? NULL : game->GetWorld ()->GetPerson ( name.c_str () );
	return person && person->GetOBJECTID () == OID_AGENT ? (Agent *) person : NULL;

}

int Rival::Attitude () const
{

	return attitude <= RIVAL_ENEMY ? ENEMY : attitude >= RIVAL_ALLY ? ALLY : COMPETITOR;

}

std::string Rival::Handle () const
{

	Agent const *agent = Get ();
	return agent ? agent->handle : "";

}

std::string Rival::Address () const
{

	std::string address;
	std::string const handle = Handle ();
	for ( size_t i = 0; i < handle.size (); ++i ) if ( isalnum ( (unsigned char) handle [i] ) ) address += (char) tolower ( handle [i] );
	return ( address.empty () ? "agent" : address ) + "@agents.uplinkcorp.net";

}

void Rival::Write ( char const *subject, std::string const &body ) const
{

	Message *message = new Message ();
	message->SetTo ( "PLAYER" );
	message->SetFrom ( Address ().c_str () );
	message->SetSubject ( subject );
	message->SetBody ( ( body + "\n\n" + Handle () + "\n" ).c_str () );
	message->Send ();

}

void Rival::Change ( int amount )
{

	{
		CrissCross::System::MutexHolder lock ( &m );
		attitude = std::max ( -100, std::min ( attitude + amount, 100 ) );
	}
	Dirty ();
	char text [64];
	UplinkSnprintf ( text, sizeof ( text ), "%+d = %d", amount, attitude );
	Diary::Write ( "rival", text );

}

// ============================================================================
// Coming and going


void Rival::Appear ()
{

	int const rating = game->GetWorld ()->GetPlayer ()->rating.uplinkrating;
	Date const *now = &(game->GetWorld ()->date);

	Agent *agent = WorldGenerator::GenerateAgent ( NumberGenerator::RandomNumber ( 2 ) == 0, std::min ( rating + NumberGenerator::RandomNumber ( 2 ), NUM_UPLINKRATINGS - 1 ) );
	UplinkAssert ( agent );
	agent->SetIsTargetable ( false );						// For all that happens at random

	{
		CrissCross::System::MutexHolder lock ( &m );
		name = agent->name;
		state = ACTIVE;
		attitude = arrests = replies = 0;
		jobtaken = instead = askedjail = askedlog = false;
		logip = forcedby = "";
		mood = COMPETITOR;
		tips = 0;
		lastforced.SetDate ( 0, 0, 0, 1, 1, 1970 );
		notes.clear ();
		since.SetDate ( now );
		nextjob.SetDate ( now );
		nextjob.AdvanceDay ( RIVAL_JOB_DAYS );
		nextrating.SetDate ( now );
		nextrating.AdvanceDay ( RIVAL_RATING_DAYS );
	}
	Dirty ();

	game->GetWorld ()->LoadMailAddress ( Address ().c_str (), NULL );
	Write ( "Your name comes up a lot",
			"I read the ranking every morning, before the news. Lately your name is always near mine.\n\n"
			"I have nothing against you. There is work enough for two of us, and I take what you leave lying around too long. Just do not get in my way, then I will not get in yours.\n\n"
			"You can write to me, I answer now and then." );

}

// Nobody looks after their computer any more

void Rival::LeaveHome () const
{

	Agent const *agent = Get ();
	VLocation *vl = agent ? game->GetWorld ()->GetVLocation ( agent->localhost ) : NULL;
	Computer *comp = vl ? vl->GetComputer () : NULL;
	if ( !comp ) return;

	comp->security.RemoveAllSystems ();
	comp->SetTraceAction ( COMPUTER_TRACEACTION_NONE );

	Message *message = new Message ();
	message->SetTo ( "PLAYER" );
	message->SetFrom ( "internal@uplinkcorp.net" );
	message->SetSubject ( "An agent leaves us" );
	message->SetBody ( ( "Agent " + Handle () + " has been arrested again and will not come back. Their account is closed.\n\nTheir computer is still running, and nobody looks after it any more:\n" + comp->ip +
						 "\n\nWe tell this to every agent who was near them in the ranking. It will be switched off as soon as somebody finds the plug.\n\nUplink Corporation" ).c_str () );
	message->Send ();

}

void Rival::Arrested ( bool byplayer )
{

	// Nobody races from a cell

	StopRace ();

	{
		CrissCross::System::MutexHolder lock ( &m );
		state = INJAIL;
		until.SetDate ( &(game->GetWorld ()->date) );
		until.AdvanceDay ( RIVAL_JAIL_DAYS );
		logip = "";
		mood = COMPETITOR;
		if ( byplayer && ++arrests >= 2 ) {						// They do not come back this time
			state = GONE;
			until.AdvanceDay ( RIVAL_NEW_DAYS - RIVAL_JAIL_DAYS );
		}
	}
	Dirty ();
	if ( state == GONE ) LeaveHome ();
	if ( byplayer ) Change ( RIVAL_HARMED );

}

static bool ToFree ( Mission const *mission, std::string const &name )
{

	return mission && mission->TYPE == MISSION_FREEAGENT && mission->completionA && name == mission->completionA;

}

void Rival::RemoveFreeJobs () const
{

	Player *player = game->GetWorld ()->GetPlayer ();
	CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	UplinkAssert ( uplink );
	for ( size_t i = player->missions.size (); i-- > 0; ) if ( ToFree ( player->missions.get (i), name ) ) player->RemoveMission (i);
	for ( size_t i = uplink->missions.size (); i-- > 0; ) if ( ToFree ( uplink->missions.get (i), name ) ) uplink->RemoveMission ( (int) i )->Deleteme ( true );

}

void Rival::CheckJail ()
{

	Agent *agent = Get ();
	Date *now = &(game->GetWorld ()->date);

	if ( state == GONE ) {
		if ( now->Before ( &until ) ) return;
		CrissCross::System::MutexHolder lock ( &m );
		state = NONE;											// Somebody new as soon as the rating allows it
		name = "";
		return;
	}
	if ( state != INJAIL ) return;

	if ( agent && agent->GetStatus () == PERSON_STATUS_NONE ) {

		// Only the player opens doors in the criminal database

		{
			CrissCross::System::MutexHolder lock ( &m );
			state = ACTIVE;
		}
		Change ( RIVAL_HELPED );
		Write ( "I owe you something", "They have opened the door and nobody could tell me why. But I can read a database as well as you can.\n\n"
				"Thank you. I do not write that often." );

	}
	else if ( !now->Before ( &until ) ) {

		{
			CrissCross::System::MutexHolder lock ( &m );
			state = ACTIVE;
		}
		Dirty ();
		if ( agent ) agent->SetStatus ( PERSON_STATUS_NONE );

		// Nobody can free them any more, and nobody has failed to

		RemoveFreeJobs ();
		Write ( "I am back", Attitude () == ENEMY ? "Thirty days are a long time, and I have used them to find out who wrote those lines into my record. It was you.\n\n"
													"Look over your shoulder now and then."
												  : "Thirty days without a keyboard. The food was bad and the locks were worse.\n\nWhat have I missed?" );

	}

}

// They never fall far behind, and never run away

void Rival::CheckRating ()
{

	Date *now = &(game->GetWorld ()->date);
	Agent *agent = Get ();

	while ( !now->Before ( &nextrating ) ) {
		if ( agent ) {
			int const ours = game->GetWorld ()->GetPlayer ()->rating.uplinkrating, theirs = agent->rating.uplinkrating;
			if ( ours > theirs + 1 || ( ours == theirs + 1 && NumberGenerator::RandomNumber ( 3 ) == 0 ) ) agent->rating.SetUplinkRating ( theirs + 1 );
			else if ( ours < theirs - 1 ) agent->rating.SetUplinkRating ( theirs - 1 );
		}
		CrissCross::System::MutexHolder lock ( &m );
		nextrating.AdvanceDay ( RIVAL_RATING_DAYS );
	}

}

// ============================================================================
// Jobs


std::string Rival::TakenBy ( Mission const *mission )
{

	UplinkAssert ( mission );
	return mission->takenby.empty () ? "" : "Taken by Agent " + mission->takenby;

}

Mission *Rival::TakeJob ()
{

	Agent const *agent = Get ();
	CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	UplinkAssert ( uplink );
	if ( !agent ) return NULL;

	Mission *best = NULL;
	for ( size_t i = 0; i < uplink->missions.size (); ++i ) {
		Mission *mission = uplink->missions.get (i);
		if ( mission->TYPE == MISSION_SPECIAL || mission->TYPE == MISSION_FREEAGENT || mission->TYPE == MISSION_SATELLITE || mission->TYPE == MISSION_PHISHING || mission->trap || mission->npcpriority || !mission->takenby.empty () ||
			 agent->rating.uplinkrating < mission->minuplinkrating || game->GetWorld ()->date.DaysSince ( mission->createdate ) < RIVAL_JOB_AGE ) continue;
		if ( !best || mission->difficulty > best->difficulty ) best = mission;			// They are proud
	}
	if ( !best ) return NULL;

	best->SetTakenBy ( agent->handle );
	{
		CrissCross::System::MutexHolder lock ( &m );
		jobtaken = instead = true;
		taken.SetDate ( &(game->GetWorld ()->date) );
	}
	Dirty ();
	return best;

}

bool Rival::Instead ()
{

	if ( !instead ) return false;
	{
		CrissCross::System::MutexHolder lock ( &m );
		instead = false;
	}
	Dirty ();
	return true;

}

void Rival::CheckJobs ()
{

	Date *now = &(game->GetWorld ()->date);

	if ( jobtaken && now->DaysSince ( taken ) >= 1 ) {			// It stood there for a day

		CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
		UplinkAssert ( uplink );
		for ( int i = (int) uplink->missions.size () - 1; i >= 0; --i )
			if ( !uplink->missions.get (i)->takenby.empty () ) {
				Mission *mission = uplink->RemoveMission (i);
				if ( mission ) mission->Deleteme ( true );
			}
		{
			CrissCross::System::MutexHolder lock ( &m );
			jobtaken = false;
		}
		Dirty ();

	}

	if ( state != ACTIVE || jobtaken || now->Before ( &nextjob ) ) return;

	bool const found = TakeJob () != NULL;
	{
		CrissCross::System::MutexHolder lock ( &m );
		nextjob.SetDate ( now );
		nextjob.AdvanceDay ( found ? RIVAL_JOB_DAYS - 1 + NumberGenerator::RandomNumber ( 3 ) : 1 );
	}
	Dirty ();

}

// ============================================================================
// Notes


void Rival::PlaceNote ( Computer *comp )
{

	UplinkAssert ( comp );
	std::string const title = "note_" + Handle ();

	// The oldest one goes, so that they do not lie around for ever

	if ( notes.size () >= RIVAL_NOTES ) {
		VLocation *vl = game->GetWorld ()->GetVLocation ( notes [0].c_str () );
		Computer *old = vl ? vl->GetComputer () : NULL;
		for ( size_t i = 0; old && i < old->databank.GetDataSize (); ++i ) {
			Data *file = old->databank.GetDataFile (i);
			if ( file && title == file->title ) old->databank.RemoveDataFile (i);
		}
	}

	Data *file = new Data ();
	file->SetTitle ( title.substr ( 0, SIZE_DATA_TITLE - 1 ).c_str () );
	file->SetDetails ( DATATYPE_DATA, 1 );
	FileTexts::MarkNote ( file, comp, Handle () );
	if ( comp->databank.FindValidPlacement ( 1 ) == (size_t) -1 ) comp->databank.setSize ( comp->databank.GetSize () + 2 );
	comp->databank.insert ( file );

	{
		CrissCross::System::MutexHolder lock ( &m );
		if ( notes.size () >= RIVAL_NOTES ) notes.erase ( notes.begin () );
		notes.push_back ( comp->ip );
	}
	Dirty ();

}

void Rival::Accepted ( Mission *mission )
{

	UplinkAssert ( mission );
	if ( state != ACTIVE || mission->trap ) return;
	MaybeNote ( mission );
	MaybeRace ( mission );

}

void Rival::MaybeNote ( Mission const *mission )
{

	if ( mission->TYPE == MISSION_SPECIAL || NumberGenerator::RandomNumber ( 100 ) >= RIVAL_NOTE_CHANCE ) return;

	VLocation *vl = game->GetWorld ()->GetVLocation ( mission->completionA );
	Computer *comp = vl ? vl->GetComputer () : NULL;
	if ( !comp || !( comp->TYPE & ( COMPUTER_TYPE_INTERNALSERVICESMACHINE | COMPUTER_TYPE_CENTRALMAINFRAME ) ) ||
		 PlotGenerator::IsPlotCompany ( comp->companyname ) || std::find ( notes.begin (), notes.end (), comp->ip ) != notes.end () ) return;
	PlaceNote ( comp );

}

// ============================================================================
// Races


Mission *Rival::Race ( int race ) const
{

	LList <Mission *> const &missions = game->GetWorld ()->GetPlayer ()->missions;
	for ( size_t i = 0; i < missions.size (); ++i ) if ( missions.get (i)->race == race ) return missions.get (i);
	return NULL;

}

bool Rival::Racing () const
{

	return Race ( Mission::RACE_RUNNING ) != NULL;

}

bool Rival::CanForce () const
{

	return lastforced.GetYear () < 2000 || game->GetWorld ()->date.DaysSince ( lastforced ) >= RACE_FORCED_DAYS;

}

bool Rival::CanRace ( Mission const *mission )
{

	UplinkAssert ( mission );
	int part, parts, bonus;
	char company [SIZE_COMPANY_NAME];
	if ( ( mission->TYPE != MISSION_STEALFILE && mission->TYPE != MISSION_DESTROYFILE ) || mission->paymentmethod != MISSIONPAYMENT_AFTERCOMPLETION ||
		 ( mission->race != Mission::RACE_NONE && mission->race != Mission::RACE_OFFERED ) || Extra ( mission ) <= 0 || !mission->GetDueDate () ||
		 !Relations::Ordinary ( game->GetWorld ()->GetCompany ( mission->employer ) ) ||
		 ContractGenerator::IsPart ( mission, part, parts, bonus, company, sizeof ( company ) ) ) return false;

	Date limit;
	limit.SetDate ( &(game->GetWorld ()->date) );
	limit.AdvanceHour ( RACE_HOURS_MOST );
	return mission->GetDueDate ()->After ( &limit );

}

// Counts from the payment before anybody has negotiated or added something

int Rival::Extra ( Mission const *mission )
{

	int const percent = std::max ( 0, std::min ( BONUS_RACE, BONUS_MAX - mission->bonus ) );
	double const base = std::max ( mission->payment, mission->maxpayment ) / 1.1 * 100 / ( 100 + mission->bonus );
	return (int) ( base * percent / 1000 + 0.001 ) * 10;

}

static std::string Credits ( int number )
{

	char text [32];
	UplinkSnprintf ( text, sizeof ( text ), "%d credits", number );
	return text;

}

void Rival::Offer ( Mission *mission )
{

	UplinkAssert ( mission );
	mission->SetRace ( Mission::RACE_OFFERED );
	Write ( BET, std::string ( "I have seen what you have just taken:\n" ) + mission->description + "\n\n"
			"Two or three days are enough for that. For me, at least. Answer this mail and the clock starts. If you are faster, you get " + Credits ( Extra ( mission ) ) +
			" from me. If I am, the job is mine.\n\nIf you do not answer, nothing happens. I would just know what to think of it. And do not go there first: whoever has seen the place already does not bet, they cheat." );

}

void Rival::Visited ( std::string const &ip )
{

	Mission *offered = Race ( Mission::RACE_OFFERED );
	if ( offered && offered->completionA && ip == offered->completionA ) offered->SetRace ( Mission::RACE_NEVER );

}

void Rival::Start ( Mission *mission )
{

	UplinkAssert ( mission );
	UplinkAssert ( mission->GetDueDate () );

	Date due;
	due.SetDate ( &(game->GetWorld ()->date) );
	due.AdvanceHour ( RACE_HOURS_LEAST + NumberGenerator::RandomNumber ( RACE_HOURS_MOST - RACE_HOURS_LEAST + 1 ) );
	{
		CrissCross::System::MutexHolder lock ( &m );
		olddue.SetDate ( mission->GetDueDate () );
	}
	mission->SetDueDate ( &due );
	mission->SetRace ( Mission::RACE_RUNNING );
	Dirty ();

}

void Rival::MaybeRace ( Mission *mission )
{

	if ( !CanRace ( mission ) || Race ( Mission::RACE_RUNNING ) ) return;
	if ( Attitude () == ALLY || ( forcedby == name && Attitude () != ENEMY ) ) {			// They have thought better of it
		CrissCross::System::MutexHolder lock ( &m );
		forcedby = "";
	}

	if ( !forcedby.empty () && CanForce () ) {

		std::string const by = forcedby == name ? "" : forcedby;
		{
			CrissCross::System::MutexHolder lock ( &m );
			forcedby = "";
			lastforced.SetDate ( &(game->GetWorld ()->date) );
		}
		Mission *offered = Race ( Mission::RACE_OFFERED );						// One at a time
		if ( offered ) offered->SetRace ( Mission::RACE_NEVER );
		Start ( mission );
		std::string const end = std::string ( mission->description ) + "\n\nYou have until " + mission->GetDueDate ()->GetLongString () + ". After that the job is mine. "
								"If you are faster, I pay you " + Credits ( Extra ( mission ) ) + ", but I would not count on it.";
		if ( by.empty () ) Write ( "This one is mine", "I have not forgotten what you did to me. So I take something away from you:\n" + end );
		else Write ( "They pay me to be faster", by + " pays me to be faster than you. I would have done it for less:\n" + end );
		return;

	}

	if ( Attitude () != ALLY && !game->GetWorld ()->plotgenerator.affairs.Active () && !Race ( Mission::RACE_OFFERED ) && NumberGenerator::RandomNumber ( 100 ) < RACE_CHANCE ) Offer ( mission );

}

// The job goes, but nobody calls it a failure

void Rival::Lost ( Mission *mission )
{

	UplinkAssert ( mission );
	Write ( "I was faster", std::string ( "The client has what they wanted, and they have it from me:\n" ) + mission->description + "\n\n"
			"Do not take it to heart. They will not hold it against you, they do not even know that you were late." );

}

void Rival::Completed ( Mission const *mission )
{

	UplinkAssert ( mission );
	if ( mission->race != Mission::RACE_RUNNING ) return;

	int const extra = Extra ( mission );
	game->GetWorld ()->GetPlayer ()->ChangeBalance ( extra, ( "Race with Agent " + Handle () ).c_str () );
	Change ( RIVAL_RACE_WON );
	Write ( "You were faster", "I had just found the right door when they told me that the job was done. By you.\n\n" + Credits ( extra ) +
			" are in your account. I pay my debts. Next time I will sleep less." );

}

void Rival::StopRace ()
{

	Mission *race = Race ( Mission::RACE_RUNNING );
	if ( race ) {
		race->SetDueDate ( &olddue );
		race->SetRace ( Mission::RACE_NEVER );
	}
	{
		CrissCross::System::MutexHolder lock ( &m );
		forcedby = "";
	}
	Dirty ();

}

void Rival::EndBet ()
{

	Mission *offered = Race ( Mission::RACE_OFFERED );
	if ( offered ) offered->SetRace ( Mission::RACE_NEVER );

}

bool Rival::TakesBounty () const
{

	return state == ACTIVE && Attitude () != ALLY && forcedby.empty () && CanForce ();

}

void Rival::Bounty ( Company const *company )
{

	UplinkAssert ( company );
	{
		CrissCross::System::MutexHolder lock ( &m );
		forcedby = company->name;
	}
	Dirty ();

}

// ============================================================================
// Enemies and allies


void Rival::Talk ()
{

	std::vector <Company *> companies;
	DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i )
		if ( all->valid (i) && all->get (i)->opinion > RELATION_HOSTILE && Relations::Ordinary ( all->get (i) ) ) companies.push_back ( all->get (i) );
	delete all;
	if ( companies.empty () ) return;

	Company *company = companies [NumberGenerator::RandomNumber ( (int) companies.size () )];
	Relations::Change ( company, -RIVAL_TALK );
	Write ( "I have talked about you", std::string ( "Somebody at " ) + company->name + " wanted to know whom they can trust. I have told them a few things about you. Some of them were even true." );

}

bool Rival::Tip ()
{

	// By turns, as far as there is something to say

	std::string title, company;
	if ( tips % 3 == 2 && game->GetWorld ()->plotgenerator.prototypes.Hint ( title, company ) ) {
		Write ( "You did not hear this from me", company + " has something that no shop sells. They call it " + title + ", and it lies on one of their own servers.\n\n"
				"I have what I need. You can have that one." );
		return true;
	}

	std::string const striker = tips % 3 != 1 ? game->GetWorld ()->plotgenerator.relations.Striker () : "";
	if ( !striker.empty () ) {
		Write ( "Be careful", striker + " asks around about you, and not because they want to hire you. Expect something from them in the next days.\n\n"
				"If you want to settle it, work for their partners. If you do not, keep an eye on their Internal Services Machine." );
		return true;
	}

	CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	UplinkAssert ( uplink );
	int const rating = game->GetWorld ()->GetPlayer ()->rating.uplinkrating;
	Mission *best = NULL;
	for ( size_t i = 0; i < uplink->missions.size (); ++i ) {							// The newest is there for the longest time
		Mission *mission = uplink->missions.get (i);
		if ( mission->TYPE == MISSION_SPECIAL || mission->TYPE == MISSION_FREEAGENT || mission->trap || mission->payment <= 0 || !mission->takenby.empty () || mission->bonus > BONUS_MAX - BONUS_TIP ||
			 mission->minuplinkrating > rating || mission->acceptrating > rating || Relations::Refuses ( game->GetWorld ()->GetCompany ( mission->employer ) ) ) continue;
		if ( !best || mission->createdate.After ( &(best->createdate) ) ) best = mission;
	}
	if ( !best ) return false;

	Relations::Pay ( best, BONUS_TIP );
	Write ( "Something for you", std::string ( "There is a job in the list that I would take myself, if I had the time:\n" ) + best->description + "\n\n"
			"I have put in a good word for whoever takes it. They pay " + Credits ( best->payment ) + " now. Be quick, others can read as well." );
	return true;

}

void Rival::Deed ()
{

	Date *now = &(game->GetWorld ()->date);

	if ( mood != Attitude () ) {
		CrissCross::System::MutexHolder lock ( &m );
		mood = Attitude ();
		nextdeed.SetDate ( now );
		nextdeed.AdvanceDay ( mood == ENEMY ? RIVAL_ENEMY_DAYS : RIVAL_TIP_DAYS );
		return;
	}
	if ( mood != ALLY || now->Before ( &nextdeed ) || !Tip () ) return;				// Tomorrow, perhaps

	{
		CrissCross::System::MutexHolder lock ( &m );
		++tips;
		nextdeed.SetDate ( now );
		nextdeed.AdvanceDay ( RIVAL_TIP_DAYS );
	}
	Dirty ();

}

// An enemy waits for their turn, like everybody who wants to harm the player

bool Rival::CanAct ( int kind ) const
{

	if ( state != ACTIVE || Attitude () != ENEMY || mood != ENEMY || game->GetWorld ()->date.Before ( &nextdeed ) ) return false;
	return kind == Affairs::TALK || ( kind == Affairs::RACE && forcedby.empty () && CanForce () );

}

void Rival::Act ( int kind )
{

	if ( kind == Affairs::TALK ) Talk ();
	{
		CrissCross::System::MutexHolder lock ( &m );
		if ( kind == Affairs::RACE ) forcedby = name;
		nextdeed.SetDate ( &(game->GetWorld ()->date) );
		nextdeed.AdvanceDay ( RIVAL_ENEMY_DAYS );
	}
	Dirty ();

}

// ============================================================================
// What they ask for


void Rival::AskForJail ()
{

	Agent *agent = Get ();
	if ( !agent ) return;

	{
		CrissCross::System::MutexHolder lock ( &m );
		askedjail = true;
	}
	Arrested ( false );
	agent->SetStatus ( PERSON_STATUS_INJAIL );
	CriminalRecord *record = (CriminalRecord *) RecordGenerator::GetCriminal ( agent->name );
	if ( record ) record->setConviction ( "Unauthorised systems access\n" );
	ConsequenceGenerator::Arrested ( agent, NULL, "unauthorised systems access" );

	Write ( "Read this quickly", "I have three minutes and a borrowed terminal. They have got me, one log too many.\n\n"
			"The door opens from the criminal database: empty my record and authorise the release. My real name is " + std::string ( agent->name ) + ". "
			"Uplink will put it on the list as a job, so you do not even have to do it for me.\n\n"
			"If you would rather have less competition, I will understand. I will also remember." );

}

bool Rival::AskForLog ()
{

	Agent *agent = Get ();
	if ( !agent ) return false;

	Computer *comp = NULL;
	for ( int i = 0; i < 50 && !comp; ++i ) {
		Computer *next = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, NULL, 59, -1 );
		if ( next && Relations::Ordinary ( game->GetWorld ()->GetCompany ( next->companyname ) ) ) comp = next;
	}
	if ( !comp ) return false;

	AccessLog *log = new AccessLog ();
	log->SetProperties ( &(game->GetWorld ()->date), agent->localhost, agent->name, LOG_NOTSUSPICIOUS, LOG_TYPE_TEXT );
	log->SetData1 ( "Accessed File" );
	comp->logbank.AddLog ( log );

	{
		CrissCross::System::MutexHolder lock ( &m );
		askedlog = true;
		logip = comp->ip;
		loguntil.SetDate ( &(game->GetWorld ()->date) );
		loguntil.AdvanceDay ( RIVAL_LOG_DAYS );
	}
	Dirty ();

	Write ( "A small thing", "I was in a hurry and left a log behind, with my real name on it. When I came back, they had changed the locks. You are not on their list, so you still get in.\n\n" +
			std::string ( comp->name ) + "\n" + comp->ip + "\n\n"
			"The log says " + agent->name + ". Delete it before somebody reads it, I give it ten days. I will not forget it." );
	return true;

}

bool Rival::LogStands () const
{

	Agent const *agent = Get ();
	VLocation *vl = game->GetWorld ()->GetVLocation ( logip.c_str () );
	Computer *comp = vl ? vl->GetComputer () : NULL;
	if ( !agent || !comp ) return false;
	for ( size_t i = 0; i < comp->logbank.logs.size (); ++i ) {
		AccessLog const *log = comp->logbank.logs.valid (i) ? comp->logbank.logs.get (i) : NULL;
		if ( log && log->TYPE != LOG_TYPE_DELETED && strcmp ( log->fromname, agent->name ) == 0 ) return true;
	}
	return false;

}

void Rival::CheckLog ()
{

	if ( logip.empty () ) return;

	bool const stands = LogStands ();
	if ( stands && game->GetWorld ()->date.Before ( &loguntil ) ) return;

	std::string const ip = logip;
	{
		CrissCross::System::MutexHolder lock ( &m );
		logip = "";
	}
	Dirty ();

	if ( !stands ) {
		Change ( RIVAL_HELPED );
		Write ( "Clean", "It is gone. I have looked at it twice, there is nothing left of me on that machine.\n\nThat was good work. I owe you something." );
		return;
	}

	// They do it themselves in the end

	Agent const *agent = Get ();
	VLocation *vl = game->GetWorld ()->GetVLocation ( ip.c_str () );
	Computer *comp = vl ? vl->GetComputer () : NULL;
	for ( size_t i = 0; comp && agent && i < comp->logbank.logs.size (); ++i )
		if ( comp->logbank.logs.valid (i) && strcmp ( comp->logbank.logs.get (i)->fromname, agent->name ) == 0 ) {
			AccessLog *blank = new AccessLog ();
			blank->SetProperties ( &(comp->logbank.logs.get (i)->date), "Unknown", " ", LOG_NOTSUSPICIOUS, LOG_TYPE_DELETED );
			comp->logbank.AddLog ( blank, i );
		}
	Write ( "Never mind", "The log is gone. It took me a night and a friend at the telephone company.\n\nYou were busy, I suppose." );

}

void Rival::CheckRequests ()
{

	CheckLog ();
	if ( state != ACTIVE || Attitude () == ENEMY || !logip.empty () ) return;

	int const days = game->GetWorld ()->date.DaysSince ( since );
	if ( !askedjail && days >= RIVAL_ASK_JAIL_DAYS ) AskForJail ();
	else if ( !askedlog && days >= RIVAL_ASK_LOG_DAYS ) AskForLog ();

}

// ============================================================================


bool Rival::PlayerWrites ( Message *message )
{

	UplinkAssert ( message );
	if ( name.empty () || Address () != message->to ) return false;
	if ( state != ACTIVE ) return true;									// Nobody reads it

	// The answer to a mail repeats its subject

	if ( strstr ( message->GetBody (), BET ) || strstr ( message->GetSubject (), BET ) ) {
		Mission *mission = Race ( Mission::RACE_OFFERED );
		if ( Race ( Mission::RACE_RUNNING ) ) Write ( "Re", "We are in the middle of it. Stop writing and work." );
		else if ( mission && CanRace ( mission ) ) {
			Start ( mission );
			Write ( "The clock is running", std::string ( mission->description ) + "\n\nYou have until " + mission->GetDueDate ()->GetLongString () + ". If you are faster, you get " +
					Credits ( Extra ( mission ) ) + " from me. If not, the job is mine.\n\nGood luck. I will not need it." );
		}
		else {
			if ( mission ) mission->SetRace ( Mission::RACE_NEVER );
			Write ( "Too late", "You have thought about it for too long, or you were there already. There is nothing left to race for.\n\nMaybe next time." );
		}
		return true;
	}

	static char const *const answers [3] [3] = {
		{ "Save your breath. You will need it.",
		  "I have nothing to say to you that I would put in writing.",
		  "Are you still here?" },
		{ "I read it. I am working, and so should you be.",
		  "If you have time to write mails, then the jobs are too easy for you.",
		  "Fair enough. We will see who is faster." },
		{ "Good to hear from you. Keep your logs clean.",
		  "I am in the middle of something. If I hear anything that you can use, I will write.",
		  "You worry too much. That is why you are still here." }
	};
	int const number = replies % 3;
	{
		CrissCross::System::MutexHolder lock ( &m );
		++replies;
	}
	Dirty ();
	Write ( "Re", answers [Attitude ()] [number] );
	return true;

}

void Rival::Update ()
{

	if ( state == NONE && game->GetWorld ()->GetPlayer ()->rating.uplinkrating >= RIVAL_MINRATING ) Appear ();
	if ( state == NONE ) return;

	if ( !game->GetWorld ()->GetMailTarget ( Address ().c_str () ) ) game->GetWorld ()->LoadMailAddress ( Address ().c_str (), NULL );

	CheckRating ();
	CheckJail ();
	CheckJobs ();
	CheckRequests ();
	if ( state == ACTIVE ) Deed ();

}

// ============================================================================
// Lines with a name and a value


void Rival::Load ( DataFormat *data )
{

	char const *text = data->getData ( "rival" );
	std::string rest = text ? text : "";

	while ( !rest.empty () ) {

		size_t const end = rest.find ( '\n' );
		std::string const line = rest.substr ( 0, end );
		rest = end == std::string::npos ? "" : rest.substr ( end + 1 );
		size_t const split = line.find ( ' ' );
		if ( split == std::string::npos ) continue;
		std::string const key = line.substr ( 0, split ), value = line.substr ( split + 1 );
		int const number = atoi ( value.c_str () );

		if		( key == "name" )		name = value;
		else if ( key == "state" )		state = number;
		else if ( key == "attitude" )	attitude = number;
		else if ( key == "arrests" )	arrests = number;
		else if ( key == "since" )		since.SetDate ( value.c_str () );
		else if ( key == "until" )		until.SetDate ( value.c_str () );
		else if ( key == "nextjob" )	nextjob.SetDate ( value.c_str () );
		else if ( key == "taken" )		taken.SetDate ( value.c_str () );
		else if ( key == "nextrating" )	nextrating.SetDate ( value.c_str () );
		else if ( key == "jobtaken" )	jobtaken = number != 0;
		else if ( key == "instead" )	instead = number != 0;
		else if ( key == "askedjail" )	askedjail = number != 0;
		else if ( key == "askedlog" )	askedlog = number != 0;
		else if ( key == "logip" )		logip = value;
		else if ( key == "loguntil" )	loguntil.SetDate ( value.c_str () );
		else if ( key == "replies" )	replies = number;
		else if ( key == "forcedby" )	forcedby = value;
		else if ( key == "lastforced" )	lastforced.SetDate ( value.c_str () );
		else if ( key == "olddue" )		olddue.SetDate ( value.c_str () );
		else if ( key == "mood" )		mood = number;
		else if ( key == "nextdeed" )	nextdeed.SetDate ( value.c_str () );
		else if ( key == "tips" )		tips = number;
		else if ( key == "note" )		notes.push_back ( value );

	}

}

static void Add ( std::string &text, char const *key, std::string const &value )
{

	text += std::string ( key ) + " " + value + "\n";

}

static void Add ( std::string &text, char const *key, int value )
{

	char number [16];
	UplinkSnprintf ( number, sizeof ( number ), "%d", value );
	Add ( text, key, std::string ( number ) );

}

void Rival::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );

	std::string text;
	if ( state != NONE ) {
		Add ( text, "name", name );
		Add ( text, "state", state );
		Add ( text, "attitude", attitude );
		Add ( text, "arrests", arrests );
		Add ( text, "since", std::string ( since.GetSaveString () ) );
		Add ( text, "until", std::string ( until.GetSaveString () ) );
		Add ( text, "nextjob", std::string ( nextjob.GetSaveString () ) );
		Add ( text, "taken", std::string ( taken.GetSaveString () ) );
		Add ( text, "nextrating", std::string ( nextrating.GetSaveString () ) );
		Add ( text, "jobtaken", jobtaken );
		Add ( text, "instead", instead );
		Add ( text, "askedjail", askedjail );
		Add ( text, "askedlog", askedlog );
		if ( !logip.empty () ) Add ( text, "logip", logip );
		Add ( text, "loguntil", std::string ( loguntil.GetSaveString () ) );
		Add ( text, "replies", replies );
		if ( !forcedby.empty () ) Add ( text, "forcedby", forcedby );
		Add ( text, "lastforced", std::string ( lastforced.GetSaveString () ) );
		Add ( text, "olddue", std::string ( olddue.GetSaveString () ) );
		Add ( text, "mood", mood );
		Add ( text, "nextdeed", std::string ( nextdeed.GetSaveString () ) );
		Add ( text, "tips", tips );
		for ( size_t i = 0; i < notes.size (); ++i ) Add ( text, "note", notes [i] );
	}
	data->insert ( "rival", text.c_str (), DataFormat::TYPE_STRING );

}
