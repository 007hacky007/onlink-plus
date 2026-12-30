
#include "stdafx.h"

#include <sstream>

#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/serialise.h"
#include "app/text_stream_readers.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/message.h"
#include "world/person.h"
#include "world/player.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/recordbank.h"
#include "world/generator/mailgenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/puzzle.h"
#include "world/generator/worldgenerator.h"
#include "world/scheduler/uplinkevent.h"

#include "mmgr.h"


LList <char *> MailGenerator::spamstrings;
LList <char *> MailGenerator::spamtitles;
LList <char *> MailGenerator::spammers;

static char const *viruses [] = {
	"Fi1e_c0pier",
	"File_de1eter",
	"Encrypt0r",
	"Decrypt0r",
	"C0mpress0r",
	"Dec0mpress0r"
};


void MailGenerator::Initialise ()
{

	TextReader *file;

	file = app->resource.GetTextReader ( "data/spam_t.txt" );

	while ( file->ReadLine () ) {
		char *text = new char [64] ();
		sscanf ( file->m_line, "%63[^\r\n]", text );
		spamtitles.insert_back ( text );
	}

	// The last line is empty

	delete [] spamtitles.get ( spamtitles.size () - 1 );
	spamtitles.remove ( spamtitles.size () - 1 );

	delete file;

	file = app->resource.GetTextReader ( "data/spam.txt" );

	while ( file->ReadLine () ) {
		char *text = new char [64] ();
		sscanf ( file->m_line, "%63[^\r\n]", text );
		spamstrings.insert_back ( text );
	}

	// The last line is empty

	delete [] spamstrings.get ( spamstrings.size () - 1 );
	spamstrings.remove ( spamstrings.size () - 1 );

	delete file;

	file = app->resource.GetTextReader ( "data/fornames.txt" );

	while ( file->ReadLine () ) {
		char *text = new char [64] ();
		sscanf ( file->m_line, "%63s", text );
		spammers.insert_back ( text );
	}

	// The last line is empty

	delete [] spammers.get ( spammers.size () - 1 );
	spammers.remove ( spammers.size () - 1 );

	delete file;

}

void MailGenerator::RemoveOldSecurityMail ( Company *company, Person *person )
{

	char subject [128];
	UplinkSnprintf ( subject, sizeof ( subject ), "%s: Security Update", company->name );

	size_t nummessages = person->messages.size ();

	for ( size_t i = 0; i < nummessages; ++i ) {
		Message *message = person->messages.get (i);
		if ( message && strstr ( message->GetSubject (), subject ) )
			person->RemoveMessage ( i-- );
	}

}

static void WriteVdpin ( std::ostream &body, Computer *computer )
{

	LogInRecord *record = VDPIN::getRecord ( computer );
	if ( !record || !VDPIN::isCode ( record->getPassword () ) ) return;

	for ( char const *code = record->getPassword (); *code; ++code ) {
		char letter = *code + '@';
		if ( letter > 'P' ) ++letter;							// There is no Q
		body << " " << letter;
	}

}

static void WriteVsec ( std::ostream &body, Computer *computer )
{

	LogInRecord *record = VSEC::getRecord ( computer );
	if ( !record ) return;

	char const *solution = VSEC::solvePattern ( atoi ( record->getPassword () ), record->getSecurity (), 500 );

	for ( ; solution && *solution; ++solution ) {
		char tile = *solution - 1;
		body << " " << (char) ( tile > 9 ? tile + '7' : tile + '0' );
	}

}

void MailGenerator::GenerateSecurityMail ( Company *company, Person *person )
{

	if ( company->size < 55 ) return;

	Message *message = new Message ();
	message->SetTo ( NameGenerator::GenerateEmailAddress ( company->name, person->name ) );
	message->SetFrom ( NameGenerator::GenerateEmailAddress ( company->name, "internal" ) );

	char text [128];
	UplinkSnprintf ( text, sizeof ( text ), "%s: Security Update", company->name );
	message->SetSubject ( text );

	std::ostringstream body;

	body << "Dear " << person->name << "," << std::endl << std::endl;
	body << "We wish to inform you that we have recently updated our security codes for our systems. "
			"Your new credentials are as follow:" << std::endl << std::endl;

	if ( company->size > 55 ) {

		UplinkStrncpy ( text, NameGenerator::GenerateGatewayName ( company->name ), sizeof ( text ) );
		Computer *computer = game->GetWorld ()->GetComputer ( text );

		if ( computer ) {

			body << "Gateway Security System:" << std::endl;
			body << "  your VDPIN:";

			WriteVdpin ( body, computer );

			body << std::endl << "  your Vsec code:";

			WriteVsec ( body, computer );

			body << std::endl << std::endl;

		}

	}

	if ( company->size > 65 ) {

		UplinkStrncpy ( text, NameGenerator::GenerateLiftingServerName ( company->name ), sizeof ( text ) );
		Computer *computer = game->GetWorld ()->GetComputer ( text );

		if ( computer ) {

			body << "Main Lifting Server:" << std::endl;
			body << "  your VDPIN:";

			WriteVdpin ( body, computer );

			body << std::endl << std::endl;

		}

	}

	if ( company->size > 82 ) {

		UplinkStrncpy ( text, NameGenerator::GenerateSecondaryLiftingServerName ( company->name ), sizeof ( text ) );
		Computer *computer = game->GetWorld ()->GetComputer ( text );

		if ( computer ) {

			body << "Backup Lifting Server:" << std::endl;
			body << "  your VDPIN:";

			WriteVdpin ( body, computer );

			body << std::endl << std::endl;

		}

	}

	if ( company->size > 72 ) {

		UplinkStrncpy ( text, NameGenerator::GenerateACLServerName ( company->name ), sizeof ( text ) );
		Computer *computer = game->GetWorld ()->GetComputer ( text );

		if ( computer ) {

			body << "Access Control System:" << std::endl;
			body << "  your VDPIN:";

			WriteVdpin ( body, computer );

			body << std::endl;
			body << "  your Vsec code:";

			WriteVsec ( body, computer );

			body << std::endl << std::endl;

		}

	}

	body << "DO NOT share this information with anyone." << std::endl << std::endl
		 << "Regards," << std::endl << company->name << std::endl;

	message->SetBody ( body.str ().c_str () );

	// It arrives as if it was sent when the codes changed

	Date date;

	if ( company->recentAttack )
		date = company->recentAttackDate;

	else {
		date = game->GetWorld ()->date;
		date.AdvanceMinute ( -( NumberGenerator::RandomNumber ( 10 ) * 1440 +
								NumberGenerator::RandomNumber ( 24 ) * 60 +
								NumberGenerator::RandomNumber ( 60 ) ) );
	}

	message->Send ( &date );

}

void MailGenerator::GenerateSecurityMails ( Computer *computer )
{

	Person *p = game->GetWorld ()->GetPerson ( computer->companyname );
	UplinkAssert ( p );

	DArray <Company *> *companies = game->GetWorld ()->companies.ConvertToDArray ();

	for ( size_t i = companies->size (); i-- > 0; ) {
		if ( companies->valid (i) && companies->get (i) ) {

			Company *company = companies->get (i);

			if ( strcmp ( company->boss, p->name ) == 0 || strcmp ( company->administrator, p->name ) == 0 )
				if ( company->size > 55 )
					GenerateSecurityMail ( company, p );

		}
	}

	delete companies;

}

void MailGenerator::GenerateMails ( Computer *computer )
{

	GenerateSecurityMails ( computer );

}

// About once in ten days, one in four has a file.  Uplink warns of them before the first one

void MailGenerator::SpamForPlayer ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	if ( player->rating.uplinkrating < 3 || NumberGenerator::RandomNumber ( 27 ) != 0 ) return;

	PlotGenerator *plot = &game->GetWorld ()->plotgenerator;

	if ( !plot->spamwarned ) {

		plot->spamwarned = true;
		plot->Dirty ();

		Message *message = new Message ();
		message->SetTo ( "PLAYER" );
		message->SetFrom ( "internal@uplinkcorp.net" );
		message->SetSubject ( "Files from unknown senders" );
		message->SetBody ( "Agent,\n\n"
						   "Your mail address has turned up on a list that is sold to advertisers. We cannot stop their mail. You can "
						   "delete it.\n\n"
						   "Be careful with attached programs. Their names look like those of the tools that you know, but somebody "
						   "has replaced a letter with a number. They are viruses. Do not run them. One of them deletes files, and we do "
						   "not replace lost software.\n\n"
						   "Uplink Corporation" );
		message->Send ();
		return;

	}

	GenerateSpam ( player, NumberGenerator::RandomNumber ( 4 ) == 0 );

}

void MailGenerator::ExpireMails ()
{

	if ( spamtitles.size () == 0 ) Initialise ();

	Date expiredate;
	expiredate.SetDate ( &(game->GetWorld ()->date) );
	expiredate.AdvanceMinute ( -TIME_TOEXPIREMAILS );

	DArray <Person *> *people = game->GetWorld ()->people.ConvertToDArray ();

	for ( size_t i = 0; i < people->size (); ++i ) {

		if ( !people->valid (i) ) continue;
		Person *person = people->get (i);
		bool const player = person == game->GetWorld ()->GetPlayer ();
		if ( !player && person->GetOBJECTID () != OID_AGENT ) continue;

		// The player keeps everything but advertisements. Nobody looks at the mail of the others,
		// unless there are codes in it

		for ( size_t j = person->messages.size (); j-- > 0; ) {

			Message *message = person->messages.get (j);
			if ( !message || !message->date.Before ( &expiredate ) ) continue;

			bool old = !player && message->codes.size () == 0 && !message->get ();
			if ( player )
				for ( size_t k = 0; k < spamtitles.size () && !old; ++k )
					old = strcmp ( message->GetSubject (), spamtitles.get (k) ) == 0;

			if ( old ) person->RemoveMessage ( (int) j );

		}

	}

	delete people;

}

void MailGenerator::GenerateSpam ( Person *person, bool infected )
{

	UplinkAssert ( person );

	if ( spamtitles.size () == 0 ) Initialise ();

	GenerateSpam_ForMale ( person, infected );

}

void MailGenerator::GenerateSpam_ForMale ( Person *person, bool infected )
{

	int titleindex = NumberGenerator::RandomNumber ( spamtitles.size () );
	int senderindex = NumberGenerator::RandomNumber ( spammers.size () );

	Company *company = WorldGenerator::GetRandomCompany ();
	UplinkAssert ( company );

	char *sender = new char [128];
	sprintf ( sender, "%s@%s.net", spammers.get ( senderindex ), NameGenerator::GenerateEmailDomain ( company->name ) );

	Message *message = new Message ();
	message->SetTo ( person->name );
	message->SetSubject ( spamtitles.get ( titleindex ) );
	message->SetFrom ( sender );

	std::ostringstream body;
	body << "Hi!" << std::endl << std::endl;

	int numlines = NumberGenerator::RandomNumber ( 15 ) + 5;

	for ( int i = 0; i < numlines; ++i ) {
		char *line = new char [64];
		strcpy ( line, GenerateSpamString_ForMale () );
		body << line << " ";
	}

	message->SetBody ( body.str ().c_str () );

	if ( infected ) message->AttachData ( GenerateRandomVirus () );

	Date date = game->GetWorld ()->date;
	if ( strcmp ( person->name, "PLAYER" ) != 0 )
		date.AdvanceMinute ( -( NumberGenerator::RandomNumber ( 10 ) * 1440 +
							NumberGenerator::RandomNumber ( 24 ) * 60 +
							NumberGenerator::RandomNumber ( 60 ) ) );
	message->Send ( &date );

}

void MailGenerator::GenerateSpam_ForFemale ( Person *person, bool infected )
{
}

char *MailGenerator::GenerateSpamString_ForMale ()
{

	char *result = new char [64];
	strcpy ( result, spamstrings.get ( NumberGenerator::RandomNumber ( spamstrings.size () ) ) );
	return result;

}

char *MailGenerator::GenerateSpamString_ForFemale ()
{

	return NULL;

}

Data *MailGenerator::GenerateRandomVirus ()
{

	int index = NumberGenerator::RandomNumber ( 6 );

	Data *virus = new Data ();
	virus->SetTitle ( viruses [index] );
	virus->SetDetails ( DATATYPE_PROGRAM, 2, 0, 0, 0, 1.0, 15 );
	return virus;

}
