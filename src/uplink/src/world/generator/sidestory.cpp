
#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <sstream>
#include <string>

#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/message.h"
#include "world/person.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/company/news.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/recordbank.h"
#include "world/generator/computergenerator.h"
#include "world/generator/medical.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/sidestory.h"
#include "world/generator/worldgenerator.h"

#include "mmgr.h"


static int const MINRATING_STORY = 6;
static int const DAYS_OFFER = 10;
static int const DAYS_MISSION = 14;

static char const *const RAWDATA_FILE = "Calmadol Trial 7 raw";
static char const *const MINUTES_FILE = "Vitacore board minutes";

static char const *const OFFER_FIRST = "A patient of mine";
static char const *const OFFER_DOCTOR = "What the board knew";
static char const *const OFFER_COMPANY = "A better offer";


static Computer *Server ( char const *company )
{

	return game->GetWorld ()->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( company ) );

}

static std::string Address ( char const *company )
{

	return std::string ( "internal@" ) + NameGenerator::GenerateEmailDomain ( company ) + ".net";

}

static void Mail ( char const *company, char const *subject, std::string const &body )
{

	Message *message = new Message ();
	message->SetTo ( "PLAYER" );
	message->SetFrom ( Address ( company ).c_str () );
	message->SetSubject ( subject );
	message->SetBody ( body.c_str () );
	message->Send ();

}

static void Tell ( char const *headline, std::string const &details )
{

	News *news = new News ();
	news->SetHeadline ( headline );
	news->SetDetails ( details.c_str () );

	CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	UplinkAssert ( uplink );
	uplink->CreateNews ( news );

}

static void MakeRoom ( Computer *comp, int size )
{

	if ( comp->databank.FindValidPlacement ( size ) == (size_t) -1 )
		comp->databank.setSize ( comp->databank.GetSize () + size + 2 );

}

static void PutFile ( Computer *comp, char const *title, int size, int encryption )
{

	if ( comp->databank.ContainsData ( title ) ) return;

	Data *data = new Data ();
	data->SetTitle ( title );
	data->SetDetails ( DATATYPE_DATA, size, encryption );

	MakeRoom ( comp, size );
	comp->databank.insert ( data );

}

static Mission *NewMission ( char const *company, int type, int payment, int difficulty, char const *description )
{

	Mission *mission = new Mission ();
	mission->SetTYPE		( type );
	mission->SetEmployer	( company );
	mission->SetContact		( Address ( company ).c_str () );
	mission->SetPayment		( payment, payment );
	mission->SetRace		( Mission::RACE_NEVER );
	mission->SetDifficulty	( difficulty );
	mission->SetMinRating	( MINRATING_STORY );
	mission->SetAcceptRating ( MINRATING_STORY );
	mission->SetDescription ( description );
	return mission;

}

static void Give ( Mission *mission, Computer *target, std::string const &task )
{

	std::ostringstream details;
	details << task << std::endl
			<< "TARGET COMPUTER DATA :" << std::endl
			<< "   LOCATION: " << target->name << std::endl
			<< "   IP      : " << target->ip << std::endl
			<< std::endl
			<< "Send a notice of completion to" << std::endl
			<< mission->contact << std::endl
			<< std::endl
			<< "END";

	mission->SetDetails ( task.c_str () );
	mission->SetFullDetails ( details.str ().c_str () );
	mission->GiveLink ( target->ip );
	game->GetWorld ()->GetPlayer ()->GiveMission ( mission, DAYS_MISSION );

}

static Company *StoryCompany ( char const *name, int size, int type, int growth )
{

	Company *company = new Company ();
	company->SetName ( name );
	company->setSize ( size );
	company->SetTYPE ( type );
	company->SetGrowth ( growth );
	company->SetAlignment ( 0 );
	game->GetWorld ()->CreateCompany ( company );

	Person *boss = WorldGenerator::GetRandomPerson ();
	Person *admin = WorldGenerator::GetRandomPerson ();
	UplinkAssert ( boss );
	UplinkAssert ( admin );
	boss->SetIsTargetable ( false );
	admin->SetIsTargetable ( false );
	company->SetBoss ( boss->name );
	company->SetAdmin ( admin->name );

	// Nobody else gets missions against them

	generatePublicAccessServer ( name )->SetIsTargetable ( false );
	generateInternalServicesMachine ( name )->SetIsTargetable ( false );

	game->GetWorld ()->LoadMailAddress ( Address ( name ).c_str (), NULL );
	company->Grow ( 0 );
	return company;

}


// ============================================================================


SideStory::SideStory ()
{

	scene = ASLEEP;
	side = NOBODY;
	doctor [0] = '\0';
	patient [0] = '\0';

}

void SideStory::Initialise ()
{

	StoryCompany ( STORYCOMPANY_DRUGS, 40, COMPANYTYPE_COMMERCIAL, 20 );
	generateCentralMainframe ( STORYCOMPANY_DRUGS )->SetIsTargetable ( false );
	StoryCompany ( STORYCOMPANY_CLINIC, 12, COMPANYTYPE_ACADEMIC, 5 );
	StoryCompany ( STORYCOMPANY_AUTHORITY, 30, COMPANYTYPE_GOVERNMENT, 5 );

}

bool SideStory::IsStoryCompany ( char const *name )
{

	return strcmp ( name, STORYCOMPANY_DRUGS ) == 0 || strcmp ( name, STORYCOMPANY_CLINIC ) == 0 ||
		   strcmp ( name, STORYCOMPANY_AUTHORITY ) == 0;

}

// Its companies also hunt hackers and collect fines, that is not part of it

static bool IsOwn ( Mission const *mission )
{

	return SideStory::IsStoryCompany ( mission->employer ) &&
		   ( mission->TYPE == MISSION_STEALFILE || mission->TYPE == MISSION_CHANGEDATA ||
			 mission->TYPE == MISSION_PLANTFILE || mission->TYPE == MISSION_DESTROYFILE );

}

void SideStory::Begin ( int newscene, int days )
{

	scene = newscene;
	next.SetDate ( &(game->GetWorld ()->date) );
	next.AdvanceDay ( days );
	next.AdvanceHour ( NumberGenerator::RandomNumber ( 12 ) );
	game->GetWorld ()->plotgenerator.Dirty ();

}

void SideStory::Hurry ()
{

	next.SetDate ( &(game->GetWorld ()->date) );
	next.AdvanceMinute ( -1 );

}

Mission *SideStory::GetMission () const
{

	Player *player = game->GetWorld ()->GetPlayer ();
	for ( size_t i = 0; i < player->missions.size (); ++i )
		if ( IsOwn ( player->missions.get (i) ) ) return player->missions.get (i);
	return NULL;

}

void SideStory::Update ( bool quiet )
{

	bool const waiting = scene == RAWDATA || scene == PATIENT || scene == MIDDLE || scene == LAST;

	if ( scene == OVER ) return;

	if ( waiting ) {
		if ( !GetMission () ) Lose ();
		return;
	}

	if ( scene == ASLEEP ) {

		if ( !quiet || game->GetWorld ()->GetPlayer ()->rating.uplinkrating < MINRATING_STORY ) return;

		Company *clinic = game->GetWorld ()->GetCompany ( STORYCOMPANY_CLINIC );
		if ( !clinic || !game->GetWorld ()->GetComputer ( COMPUTERNAME_MEDICALDATABASE ) ) return;

		UplinkStrncpy ( doctor, clinic->boss, sizeof ( doctor ) );
		Begin ( OPENING, NumberGenerator::RandomNumber ( 4 ) + 1 );
		return;

	}

	if ( !game->GetWorld ()->date.After ( &next ) ) return;

	switch ( scene ) {

		case OPENING :			if ( quiet ) RunOpening ();		break;
		case RAWDATADONE :		RunPatient ();					break;
		case PATIENTDONE :		RunChoice ();					break;
		case MIDDLEDONE :		RunLast ();						break;
		case LASTDONE :			RunEnd ();						break;
		case EPILOGUE :			RunEpilogue ();					break;

		default :				Lose ();						break;			// An offer without an answer

	}

}

bool SideStory::PlayerWrites ( Message *message )
{

	UplinkAssert ( message );

	char const *body = message->GetBody ();
	bool const clinic = Address ( STORYCOMPANY_CLINIC ) == message->to;
	bool const company = Address ( STORYCOMPANY_DRUGS ) == message->to;

	if ( scene == OFFERED && clinic && strstr ( body, OFFER_FIRST ) ) {
		GiveRawData ();
		return true;
	}

	if ( scene == CHOICE && ( ( clinic && strstr ( body, OFFER_DOCTOR ) ) || ( company && strstr ( body, OFFER_COMPANY ) ) ) ) {
		side = clinic ? DOCTOR : COMPANY;
		GiveMiddle ();
		return true;
	}

	return false;

}

void SideStory::MissionCompleted ( Mission const *mission )
{

	UplinkAssert ( mission );
	if ( !IsOwn ( mission ) ) return;

	if		( scene == RAWDATA )	Begin ( RAWDATADONE, 1 );
	else if ( scene == PATIENT )	Begin ( PATIENTDONE, 1 );
	else if ( scene == MIDDLE )		Begin ( MIDDLEDONE, 1 );
	else if ( scene == LAST )		Begin ( LASTDONE, 2 );

}

void SideStory::Lose ()
{

	std::string const name = doctor;

	if ( side == COMPANY )
		Mail ( STORYCOMPANY_DRUGS, "Our arrangement",
			   "We have not received what we paid for. Others will finish this matter.\n\n"
			   "We do not expect to hear from you again, and you should not expect to hear from us." );
	else if ( scene != OFFERED )
		Mail ( STORYCOMPANY_CLINIC, "Never mind",
			   "I had hoped for help, but I understand. Not everybody can afford an enemy of that size.\n\n"
			   "I will go on alone. Please forget that we ever wrote to each other.\n\n" + name );

	scene = OVER;
	game->GetWorld ()->plotgenerator.Dirty ();

}

void SideStory::RunOpening ()
{

	Tell ( "Calmadol approved in record time",
		   "The Drug Licensing Authority has approved Calmadol, the new sedative of Vitacore, after only eleven weeks.\n\n"
		   "The drug is meant for everybody who sleeps badly. According to the company that is one person in three. "
		   "\"Not one of the four thousand volunteers in our trials had a serious problem\", a speaker said.\n\n"
		   "Shares of Vitacore are expected to rise." );

	std::ostringstream body;
	body << "You do not know me. I run a small clinic, and a colleague who owes you a favour gave me this address." << std::endl
		 << std::endl
		 << "Three weeks ago a patient of mine died in the seventh trial of a drug named Calmadol. I have just read in the news "
			"that nobody did." << std::endl
		 << std::endl
		 << "Vitacore keeps the raw data of that trial on its internal file server. I want to see it. I cannot pay what a "
			"company would pay, but I can pay." << std::endl
		 << std::endl
		 << "Reply to this mail if you are willing to help. I will take any answer as a yes." << std::endl
		 << std::endl
		 << doctor << std::endl
		 << STORYCOMPANY_CLINIC << std::endl;

	Mail ( STORYCOMPANY_CLINIC, OFFER_FIRST, body.str () );
	Begin ( OFFERED, DAYS_OFFER );

}

void SideStory::GiveRawData ()
{

	Computer *target = Server ( STORYCOMPANY_DRUGS );
	UplinkAssert ( target );
	PutFile ( target, RAWDATA_FILE, 4, 0 );

	Mission *mission = NewMission ( STORYCOMPANY_CLINIC, MISSION_STEALFILE, 4000, 6, "Get the raw data of a drug trial" );
	mission->SetCompletion ( target->ip, RAWDATA_FILE, NULL, NULL, NULL );
	mission->SetWhoIsTheTarget ( STORYCOMPANY_DRUGS );

	Give ( mission, target, std::string ( "Copy the raw data of the trial from the file server of Vitacore, and send it with your report.\n\n"
										  "   FILENAME: " ) + RAWDATA_FILE + "\n" );
	Begin ( RAWDATA, 0 );

}

void SideStory::RunPatient ()
{

	// The record of one patient was made harmless

	Computer *database = game->GetWorld ()->GetComputer ( COMPUTERNAME_MEDICALDATABASE );
	UplinkAssert ( database );

	Record *record = NULL;
	for ( int i = 0; i < 200 && !record; ++i ) {
		Person *person = WorldGenerator::GetRandomPerson ();
		if ( !person || strcmp ( person->name, doctor ) == 0 || strcmp ( person->name, "PLAYER" ) == 0 ) continue;
		record = database->recordbank.GetRecordFromName ( person->name );
		if ( record ) UplinkStrncpy ( patient, person->name, sizeof ( patient ) );
	}
	if ( !record ) {
		Lose ();
		return;
	}
	record->setFieldValue ( "Medical", "None" );

	Tell ( "Vitacore denies deaths in its trials",
		   "Vitacore calls rumours about deaths in the trials of its sedative Calmadol \"a campaign of competitors\".\n\n"
		   "\"Everybody is welcome to look into the records\", the company said. \"All our volunteers are in the best of health.\"\n\n"
		   "The records of the Global Medical Database do confirm that." );

	std::ostringstream body;
	body << "I have read all of it, twice. Nine people died, and all of them of the liver. On paper they are healthy to this day, "
			"because somebody has cleaned their records in the Global Medical Database." << std::endl
		 << std::endl
		 << "For one of them, " << patient << ", I still have the original on paper. Put the record right again, and somebody "
			"will have to explain the difference." << std::endl
		 << std::endl
		 << "It is on its way to your mission list." << std::endl
		 << std::endl
		 << doctor << std::endl;
	Mail ( STORYCOMPANY_CLINIC, "Nine names", body.str () );

	Mission *mission = NewMission ( STORYCOMPANY_CLINIC, MISSION_CHANGEDATA, 5000, 6, "Put a medical record right again" );
	mission->SetCompletion ( database->ip, patient, "Medical", "Liver failure", "Liver failure" );
	mission->SetWhoIsTheTarget ( "Whoever has changed the record before you." );

	std::ostringstream task;
	task << "The Global Medical Database shows no illness for this person. Change the list of conditions to what it was." << std::endl
		 << std::endl
		 << "   NAME      : " << patient << std::endl
		 << "   CONDITIONS: Liver failure" << std::endl;
	Give ( mission, database, task.str () );
	Begin ( PATIENT, 0 );

}

void SideStory::RunChoice ()
{

	std::ostringstream news;
	news << "A single entry in the Global Medical Database puts Vitacore under pressure. The record of " << patient
		 << ", a volunteer in the trials of Calmadol, now lists a liver failure.\n\n"
		 << "Vitacore speaks of a typing error. The Drug Licensing Authority says that it \"takes note\".\n\n"
		 << "The sale of the drug begins as planned.";
	Tell ( "Doubts about Calmadol", news.str () );

	std::ostringstream first;
	first << "They call it a typing error." << std::endl
		  << std::endl
		  << "One of their own people has told me about a meeting of the board, where the nine deaths were on the agenda. The "
			 "minutes are on the central mainframe. With them nobody can speak of errors any more." << std::endl
		  << std::endl
		  << "This is the last thing I ask of you, in two steps. It is dangerous, and I would not blame you if you said no." << std::endl
		  << std::endl
		  << "Reply only if you want to finish this." << std::endl
		  << std::endl
		  << doctor << std::endl;
	Mail ( STORYCOMPANY_CLINIC, OFFER_DOCTOR, first.str () );

	std::ostringstream second;
	second << "Agent," << std::endl
		   << std::endl
		   << "we know who has read our files, and we know for how little. We are not angry. We admire good work, and we pay for it." << std::endl
		   << std::endl
		   << "Our problem is not a drug, our problem is one doctor. A doctor whose own medical record gave reason for doubt would be no problem "
			  "at all. There is a second small matter after that, and then you are a rich agent." << std::endl
		   << std::endl
		   << "A reply is a yes. You can work for only one of us." << std::endl
		   << std::endl
		   << "Corporate Security, " << STORYCOMPANY_DRUGS << std::endl;
	Mail ( STORYCOMPANY_DRUGS, OFFER_COMPANY, second.str () );

	Begin ( CHOICE, DAYS_OFFER );

}

void SideStory::GiveMiddle ()
{

	if ( side == DOCTOR ) {

		Computer *target = game->GetWorld ()->GetComputer ( NameGenerator::GenerateCentralMainframeName ( STORYCOMPANY_DRUGS ) );
		UplinkAssert ( target );
		PutFile ( target, MINUTES_FILE, 2, 0 );

		Mission *mission = NewMission ( STORYCOMPANY_CLINIC, MISSION_STEALFILE, 6000, 8, "Get the minutes of a board meeting" );
		mission->SetCompletion ( target->ip, MINUTES_FILE, NULL, NULL, NULL );
		mission->SetWhoIsTheTarget ( STORYCOMPANY_DRUGS );
		Give ( mission, target, std::string ( "Copy the minutes of the board from the central mainframe of Vitacore, and send them with your report. "
											  "Keep your own copy, you will need it.\n\n   FILENAME: " ) + MINUTES_FILE + "\n" );

	}
	else {

		Computer *database = game->GetWorld ()->GetComputer ( COMPUTERNAME_MEDICALDATABASE );
		UplinkAssert ( database );

		Mission *mission = NewMission ( STORYCOMPANY_DRUGS, MISSION_CHANGEDATA, 15000, 7, "Give a doctor a history" );
		mission->SetCompletion ( database->ip, doctor, "Psychology", "Paranoid", "Paranoid" );
		mission->SetWhoIsTheTarget ( "Somebody who asks too many questions." );

		std::ostringstream task;
		task << "The medical record of this doctor should give reason for doubt. Change it as follows." << std::endl
			 << std::endl
			 << "   NAME      : " << doctor << std::endl
			 << "   PSYCHOLOGY: Paranoid" << std::endl;
		Give ( mission, database, task.str () );

	}

	Begin ( MIDDLE, 0 );

}

void SideStory::RunLast ()
{

	if ( side == DOCTOR ) {

		Computer *target = Server ( STORYCOMPANY_AUTHORITY );
		UplinkAssert ( target );
		MakeRoom ( target, 2 );

		std::ostringstream body;
		body << "Page four: \"The board has taken note of the nine cases. They will not be mentioned.\"" << std::endl
			 << std::endl
			 << "If I send that to the Drug Licensing Authority, it disappears in a drawer. But every night the authority copies "
				"its own file server to all of its members, and nobody can stop a copy that is on its way." << std::endl
			 << std::endl
			 << "Put the minutes on that server, under the same name. The file comes with a mail of its own, in case you kept none." << std::endl
			 << std::endl
			 << doctor << std::endl;
		Mail ( STORYCOMPANY_CLINIC, "Page four", body.str () );

		Mission *mission = NewMission ( STORYCOMPANY_CLINIC, MISSION_PLANTFILE, 6000, 8, "Let the authority find the minutes" );
		mission->SetCompletion ( target->ip, MINUTES_FILE, "2", NULL, NULL );
		mission->SetWhoIsTheTarget ( STORYCOMPANY_AUTHORITY );
		Give ( mission, target, std::string ( "Copy the minutes to the file server of the Drug Licensing Authority.\n\n   FILENAME: " ) + MINUTES_FILE + "\n" );

	}
	else {

		Computer *target = Server ( STORYCOMPANY_CLINIC );
		UplinkAssert ( target );
		PutFile ( target, RAWDATA_FILE, 4, 0 );

		std::ostringstream news;
		news << doctor << ", the doctor behind the rumours about Calmadol, has been under treatment for paranoia. This follows "
				"from the Global Medical Database.\n\n"
			 << "The clinic did not want to comment. Vitacore wished the doctor a quick recovery.";
		Tell ( "Critic of Calmadol was a patient", news.str () );

		Mail ( STORYCOMPANY_DRUGS, "The small matter",
			   "Very good. Nobody listens any more.\n\n"
			   "Now the small matter: your copy of our trial is still on the file server of Open Clinic. Delete it, "
			   "and nothing of this has ever happened.\n\n"
			   "Corporate Security, Vitacore" );

		Mission *mission = NewMission ( STORYCOMPANY_DRUGS, MISSION_DESTROYFILE, 20000, 7, "Delete the last copy of a trial" );
		mission->SetCompletion ( target->ip, RAWDATA_FILE, NULL, NULL, NULL );
		mission->SetWhoIsTheTarget ( STORYCOMPANY_CLINIC );
		Give ( mission, target, std::string ( "Delete the raw data of the trial from the file server of Open Clinic.\n\n   FILENAME: " ) + RAWDATA_FILE + "\n" );

	}

	Begin ( LAST, 0 );

}

void SideStory::RunEnd ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	Company *vitacore = game->GetWorld ()->GetCompany ( STORYCOMPANY_DRUGS );
	UplinkAssert ( vitacore );

	if ( side == DOCTOR ) {

		std::ostringstream news;
		news << "This morning the police searched the head office of Vitacore. " << vitacore->boss << ", head of the company, "
				"was led away in handcuffs.\n\n"
			 << "The Drug Licensing Authority had found the minutes of a board meeting on its own file server. They prove that "
				"the company knew of nine deaths in its trials and kept silent.\n\n"
			 << "How the minutes got there is unknown. \"We are not looking very hard\", an official said.\n\n"
			 << "Calmadol is no longer for sale. The shares of the company are worth next to nothing.";
		Tell ( "Vitacore: nine deaths, one arrest", news.str () );

		vitacore->setSize ( 8 );
		vitacore->SetGrowth ( -40 );
		vitacore->Grow ( 0 );

		std::ostringstream body;
		body << "I watched it on the news together with the families." << std::endl
			 << std::endl
			 << "A few of us have put some money together. It is not what a company would pay, but I believe you knew that from the start." << std::endl
			 << std::endl
			 << "Thank you." << std::endl
			 << std::endl
			 << doctor << std::endl;
		Mail ( STORYCOMPANY_CLINIC, "Thank you", body.str () );

		player->ChangeBalance ( 8000, "Friends of Open Clinic" );
		player->rating.ChangeNeuromancerScore ( 100 );

	}
	else {

		Tell ( "Calmadol conquers the world",
			   "Two weeks after its launch, the sedative Calmadol is for sale in ninety countries. Vitacore is taking on a "
			   "thousand people.\n\n"
			   "There is no talk of the old rumours any more. The only known critic has closed the clinic and moved away.\n\n"
			   "Analysts recommend the shares of the company." );

		vitacore->setSize ( 90 );
		vitacore->SetGrowth ( 40 );
		vitacore->Grow ( 0 );

		Mail ( STORYCOMPANY_DRUGS, "Our arrangement",
			   "The bonus is on your account. We have never written to each other.\n\n"
			   "Sleep well.\n\n"
			   "Corporate Security, Vitacore" );

		player->ChangeBalance ( 40000, "Consulting" );
		player->rating.ChangeNeuromancerScore ( -200 );

	}

	Begin ( EPILOGUE, 21 );

}

void SideStory::RunEpilogue ()
{

	if ( side == DOCTOR ) {

		std::ostringstream news;
		news << "The families of the nine people who died in the trials of Calmadol receive a compensation from what is left of "
				"Vitacore.\n\n"
			 << "The money goes through Open Clinic. " << doctor << " will use the rest to check other trials. \"I still have a "
				"few addresses\", the doctor said.";
		Tell ( "Compensation for victims of Calmadol", news.str () );

	}
	else {

		Tell ( "Hospitals report a wave of liver failures",
			   "Hospitals in eleven countries report an unusual number of patients with liver failure. A common cause has "
			   "not been found.\n\n"
			   "\"We are sure that it has nothing to do with our products\", Vitacore said, without having been asked." );

		std::ostringstream body;
		body << "I know that it was you. I even understand it, it was a lot of money." << std::endl
			 << std::endl
			 << "I only thought that you should see the news of today." << std::endl
			 << std::endl
			 << doctor << std::endl;
		Mail ( STORYCOMPANY_CLINIC, "Have you seen the news", body.str () );

	}

	scene = OVER;
	game->GetWorld ()->plotgenerator.Dirty ();

}

void SideStory::Load ( DataFormat *data )
{

	// Saved games from before have none of this

	char const *text = data->getData ( "story_scene" );
	if ( !text ) return;

	scene = atoi ( text );
	side = data->getData ( "story_side" ) ? data->getInt ( "story_side" ) : NOBODY;
	if ( data->getData ( "story_next" ) ) next.SetDate ( data->getData ( "story_next" ) );
	if ( data->getData ( "story_doctor" ) ) UplinkStrncpy ( doctor, data->getData ( "story_doctor" ), sizeof ( doctor ) );
	if ( data->getData ( "story_patient" ) ) UplinkStrncpy ( patient, data->getData ( "story_patient" ), sizeof ( patient ) );

}

void SideStory::Save ( DataFormat *data ) const
{

	data->insert ( "story_scene", scene );
	data->insert ( "story_side", side );
	data->insert ( "story_next", next.GetSaveString ().c_str (), DataFormat::TYPE_STRING );
	data->insert ( "story_doctor", doctor, DataFormat::TYPE_STRING );
	data->insert ( "story_patient", patient, DataFormat::TYPE_STRING );

}
