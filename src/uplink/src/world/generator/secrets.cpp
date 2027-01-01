#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <sstream>
#include <vector>

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/diary.h"
#include "game/game.h"
#include "game/data/data.h"
#include "game/data/satellitedata.h"

#include "lib/synchronizer/dataformat.h"

#include "world/world.h"
#include "world/agent.h"
#include "world/message.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/recordbank.h"
#include "world/generator/filetexts.h"
#include "world/generator/freight.h"
#include "world/generator/jobs.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/orbits.h"
#include "world/generator/pictures.h"
#include "world/generator/prototypes.h"
#include "world/generator/satellites.h"
#include "world/generator/satellitetexts.h"
#include "world/generator/secrets.h"
#include "world/generator/worldgenerator.h"

#include "mmgr.h"

static char const *const HEAD = "ENTRY;";					// Then the kind of the hint, its note, and behind ~ the text
static char const *const LASTENTRY = "last_entry.txt";
static int const SPYSLOT = 7, LANTERNSLOT = 8;


Secrets &TheSecrets ()
{

	return game->GetWorld ()->plotgenerator.secrets;

}

static Player *Me ()
{

	return game->GetWorld ()->GetPlayer ();

}

static long Now ()
{

	return Orbits::Seconds ( &(game->GetWorld ()->date) );

}

static std::string Number ( long number )
{

	std::ostringstream text;
	text << number;
	return text.str ();

}

static std::string CodeOf ( Computer *comp )
{

	LogInRecord *admin = comp ? (LogInRecord *) comp->recordbank.GetRecordFromName ( RECORDBANK_ADMIN ) : NULL;
	return admin ? admin->getPassword () : "";

}

Secrets::Secrets ()
{

	filled = false;

}

void Secrets::Dirty ()
{

	game->GetWorld ()->plotgenerator.Dirty ();

}

// ============================================================================
// The number station


std::string Secrets::Digits ()
{

	static char const *const CARRIER = "CARRIER, A VOICE THAT READS DIGITS\n\n";
	Computer *spy = TheSatellites ().Comp ( SPYSLOT );
	std::string const code = CodeOf ( spy );
	std::string digits;
	char two [8];
	if ( code.empty () ) {
		for ( int i = 0; i < 10; ++i ) {
			UplinkSnprintf ( two, sizeof ( two ), "%02d ", NumberGenerator::RandomNumber ( 100 ) );
			digits += two;
		}
		return CARRIER + digits + "\n\nNobody seems to listen any more.";
	}
	for ( size_t i = 0; i < code.size (); ++i ) {
		int const letter = tolower ( (unsigned char) code [i] );
		UplinkSnprintf ( two, sizeof ( two ), "%02d ", letter >= 'a' && letter <= 'z' ? letter - 'a' + 1 : letter >= '0' && letter <= '9' ? letter - '0' + 30 : 99 );
		digits += two;
	}
	return CARRIER + digits + "\n\nTwo digits for each letter, and A is 01:\n" + code + "\n\nIt calls " + spy->name + ", " + spy->ip;

}

// ============================================================================
// Texts


std::string Secrets::Contents ( int kind, std::string const &note, std::string const &text )
{

	return HEAD + Number ( kind ) + ";" + note + "~" + text;

}

bool Secrets::IsText ( Data const *file )
{

	return file && file->contents && strncmp ( file->contents, HEAD, strlen ( HEAD ) ) == 0 && strchr ( file->contents, '~' );

}

std::string Secrets::TextOf ( Data const *file )
{

	return IsText ( file ) ? strchr ( file->contents, '~' ) + 1 : "";

}

int Secrets::Hint ( Data const *file, std::string &note ) const
{

	note = "";
	if ( !file || !file->contents || !FileTexts::Readable ( file ) ) return FileTexts::NOTHING;

	if ( IsText ( file ) ) {
		std::string const contents = file->contents + strlen ( HEAD );
		size_t const first = contents.find ( ';' ), end = contents.find ( '~' );
		if ( first == std::string::npos || first > end ) return FileTexts::NOTHING;
		note = contents.substr ( first + 1, end - first - 1 );
		return atoi ( contents.c_str () );
	}

	if ( SatelliteTexts::IsRecording ( file ) ) {
		std::string const text = SatelliteTexts::RecordingText ( file ), before = "and A is 01:\n", calls = "\n\nIt calls ";
		size_t const from = text.find ( before ), to = text.find ( calls );
		if ( from == std::string::npos || to == std::string::npos ) return FileTexts::NOTHING;
		std::string const code = text.substr ( from + before.size (), to - from - before.size () ), name = text.substr ( to + calls.size () );
		note = "From the number station\n" + name.substr ( 0, name.find ( ", " ) ) + "\n" + name.substr ( std::min ( name.size (), name.find ( ", " ) + 2 ) ) + "\nName: " + RECORDBANK_ADMIN + "\nCode: " + code;
		return FileTexts::LOGIN;
	}

	std::string const mark = Pictures::IsPicture ( file ) ? Pictures::MarkOf ( file ) : "";
	if ( mark.empty () ) return FileTexts::NOTHING;
	if ( mark [0] == 'L' ) {
		size_t const comma = mark.find ( ',' );
		if ( comma == std::string::npos ) return FileTexts::NOTHING;
		std::string const ip = mark.substr ( 1, comma - 1 );
		VLocation *vl = game->GetWorld ()->GetVLocation ( ip.c_str () );
		if ( !vl || !vl->GetComputer () ) return FileTexts::NOTHING;
		note = std::string ( "On a sheet of paper\n" ) + vl->GetComputer ()->name + "\n" + ip + "\nName: " + RECORDBANK_ADMIN + "\nCode: " + mark.substr ( comma + 1 );
		return FileTexts::LOGIN;
	}
	if ( mark [0] == 'S' && !tip.number.empty () && Pictures::TakenAt ( file ) == tip.picture && !Freight::Departed ( tip.number.c_str () ) ) {
		note = "A ship where none should be\nConsignment " + tip.number + ": " + Freight::Find ( tip.number.c_str () )->getFieldValue ( "Contents" ) + "\n" + tip.receiver + " in " + tip.city + "\nwould pay " +
			   Number ( tip.sum ) + "c to get it instead.\nAsk the " + COMPUTERNAME_FREIGHTDATABASE;
		return FileTexts::NOTE;
	}
	return FileTexts::NOTHING;

}

// ============================================================================
// Pictures of others


void Secrets::NewPictures ( int slot )
{

	Satellites const &satellites = TheSatellites ();
	Computer *comp = satellites.Comp ( slot );
	if ( !comp || !( Satellites::Controls ( slot ) & Satellites::CAMERA ) ) return;
	DataBank &bank = comp->databank;
	for ( size_t i = bank.GetDataSize (); i-- > 0; ) if ( Pictures::IsPicture ( bank.GetDataFile (i) ) ) bank.RemoveDataFile (i);

	int const detail = Satellites::Kind ( slot ) == Satellites::SPY ? 2 : 1;
	for ( int i = 0; i < 2; ++i ) {

		VLocation const *vl = WorldGenerator::GetRandomLocation ();
		long const taken = Now () - ( 1 + NumberGenerator::RandomNumber ( 20 ) ) * 50000L - i;
		float const x = vl->x + NumberGenerator::RandomNumber ( 20 ) - 10.0f, y = vl->y + NumberGenerator::RandomNumber ( 10 ) - 5.0f;
		std::string contents = Pictures::Contents ( x, y, detail, Pictures::NOTHING ), mark;
		int const drawn = NumberGenerator::RandomNumber ( 100 );

		if ( drawn < SECRET_PICTURE_CHANCE / 2 ) {

			// A platform, and somebody has left a sheet of paper outside

			std::vector <int> platforms;
			for ( int j = 0; j < (int) satellites.NumPlaces (); ++j ) if ( satellites.GetPlace ( j ).kind == Satellites::PLATFORM ) platforms.push_back ( j );
			if ( !platforms.empty () ) {
				Satellites::Place const &place = satellites.GetPlace ( platforms [NumberGenerator::RandomNumber ( (int) platforms.size () )] );
				contents = Pictures::Contents ( place.x + 1, place.y, detail, Pictures::PLATFORM, place.x, place.y );
				mark = "L" + place.ip + "," + CodeOf ( game->GetWorld ()->GetVLocation ( place.ip.c_str () )->GetComputer () );
			}
		}
		else if ( drawn < SECRET_PICTURE_CHANCE ) {

			// A ship, away from every harbour

			for ( int tries = 0; tries < 200 && mark.empty (); ++tries ) {
				int const sx = NumberGenerator::RandomNumber ( VIRTUAL_WIDTH ), sy = 30 + NumberGenerator::RandomNumber ( VIRTUAL_HEIGHT - 60 );
				bool water = true;
				for ( int j = 0; j < 25; ++j ) water = water && !WorldGenerator::IsLand ( sx + ( j % 5 - 2 ) * 2, sy + ( j / 5 - 2 ) * 2 );
				if ( !water ) continue;
				contents = Pictures::Contents ( sx + 1.0f, sy + 0.5f, detail, Pictures::SHIP, (float) sx, (float) sy );
				mark = "S";
			}
		}

		Data *file = new Data ();
		file->SetTitle ( Satellites::PictureTitle ( comp->name, taken ).c_str () );
		file->SetDetails ( DATATYPE_DATA, PICTURE_SIZE );
		file->SetContents ( ( contents + ";@" + Number ( taken ) + ( mark.empty () ? "" : ";#" + mark ) ).c_str () );
		if ( !bank.insert ( file ) ) file->Deleteme ( true );

	}

}

void Secrets::Opened ( Data const *file )
{

	if ( !Pictures::IsPicture ( file ) || Pictures::MarkOf ( file ) != "S" || !tip.number.empty () || Pictures::TakenAt ( file ) <= tip.picture ) return;

	// One that still waits and that nobody else has ordered

	Computer *comp = game->GetWorld ()->GetComputer ( COMPUTERNAME_FREIGHTDATABASE );
	std::vector <FreightRecord *> waiting;
	for ( size_t i = 0; comp && i < comp->recordbank.records.size (); ++i ) {
		Record *record = comp->recordbank.records.valid (i) ? comp->recordbank.records.get (i) : NULL;
		if ( record && record->GetOBJECTID () == OID_FREIGHTRECORD && !Freight::Departed ( record->getName () ) && !Jobs::InUse ( MISSION_SHIPPING, NULL, record->getName () ) ) waiting.push_back ( (FreightRecord *) record );
	}
	if ( waiting.empty () ) return;
	FreightRecord *record = waiting [NumberGenerator::RandomNumber ( (int) waiting.size () )];

	Tip found;
	found.number = record->getName ();
	found.picture = Pictures::TakenAt ( file );
	found.sum = 3000 + 500 * NumberGenerator::RandomNumber ( 7 );
	do found.receiver = WorldGenerator::GetRandomCompany ()->name; while ( found.receiver == record->getFieldValue ( "Receiver" ) );
	do found.city = Freight::RandomCity (); while ( found.city == record->getFieldValue ( "Destination" ) );
	Date departure;
	departure.SetDate ( &(game->GetWorld ()->date) );
	departure.AdvanceDay ( 5 );
	record->setDeparture ( &departure );
	{
		CrissCross::System::MutexHolder lock ( &m );
		tip = found;
	}
	Dirty ();
	Diary::Write ( "satellite", "a ship with consignment " + found.number );

}

void Secrets::CheckTip ()
{

	if ( tip.number.empty () ) return;
	FreightRecord *record = Freight::Find ( tip.number.c_str () );
	bool const done = record && tip.receiver == record->getFieldValue ( "Receiver" ) && tip.city == record->getFieldValue ( "Destination" );
	if ( !done && !Freight::Departed ( tip.number.c_str () ) ) return;
	std::string const receiver = tip.receiver, number = tip.number;
	int const sum = tip.sum;
	{
		CrissCross::System::MutexHolder lock ( &m );
		tip.number = "";
	}
	Dirty ();
	if ( !done ) return;

	Me ()->ChangeBalance ( sum, "Anonymous benefactor" );
	Message *message = new Message ();
	message->SetTo ( "PLAYER" );
	message->SetFrom ( "Anonymous" );
	message->SetSubject ( "A gift from the sea" );
	message->SetBody ( ( "Consignment " + number + " comes to " + receiver + " now, and nobody there knows why.\n\nWe do not ask how you have heard of it. " + Number ( sum ) + " credits are yours." ).c_str () );
	message->Send ();

}

// ============================================================================
// LANTERN


void Secrets::Fill ()
{

	Computer *comp = TheSatellites ().Comp ( LANTERNSLOT );
	if ( filled || !comp ) return;

	// Agents from the ranking, with their own names

	std::vector <std::string> handles;
	for ( int i = 0; i < 100 && handles.size () < 3; ++i ) {
		Agent const *agent = WorldGenerator::GetRandomAgent ();
		if ( agent && *agent->handle && agent != Me () && std::find ( handles.begin (), handles.end (), agent->handle ) == handles.end () ) handles.push_back ( agent->handle );
	}
	while ( handles.size () < 3 ) handles.push_back ( "nobody" );

	static char const *const TITLES [] = { "first_light.txt", "rules.txt", "goodbye.txt" };
	std::string const texts [] = {
		"It answers! Eleven years up there and nobody has sent it a word, and it still answers.\n\nWe call it LANTERN now. It is ours as long as we do not tell Uplink.\n\n" + handles [0],
		"1. Never leave anything here that has your name in it.\n2. There is room for 10 GigaQuads. Take what you need, leave what you can.\n3. No police and no thief has ever come up here. Keep it like that.\n\n" + handles [1],
		"They have taken my gateway this morning. The files that I had left up here were all that I still had in the evening.\n\nTo whoever reads this: get yourself a dish.\n\n" + handles [2]
	};

	DataBank &bank = comp->databank;
	bank.setSize ( LANTERN_ROOM + 4 );
	for ( int i = 0; i < 4; ++i ) {
		Data *file = new Data ();
		file->SetTitle ( i < 3 ? TITLES [i] : LASTENTRY );
		file->SetDetails ( DATATYPE_DATA, 1 );
		file->SetContents ( Contents ( FileTexts::NOTHING, "", i < 3 ? texts [i] : "This is where we write down what is worth a visit.\n\nThere is nothing today. Look again when people know your name." ).c_str () );
		if ( !bank.insert ( file ) ) file->Deleteme ( true );
	}
	{
		CrissCross::System::MutexHolder lock ( &m );
		filled = true;
	}
	Dirty ();

}

void Secrets::LastEntry ()
{

	// Until they have found that one.  When somebody else was faster there is another one

	Prototypes const &prototypes = game->GetWorld ()->plotgenerator.prototypes;
	Computer *comp = TheSatellites ().Comp ( LANTERNSLOT );
	if ( !comp || ( !told.empty () && ( told == "*" || !prototypes.Where ( told.c_str () ).empty () ) ) ) return;
	if ( !told.empty () && Prototypes::Owned ( told.c_str () ) ) {
		{
			CrissCross::System::MutexHolder lock ( &m );
			told = "*";																// They had it, so this secret is over
		}
		Dirty ();
		return;
	}

	Data *file = NULL;
	for ( size_t i = 0; i < comp->databank.GetDataSize (); ++i ) {
		Data *other = comp->databank.GetDataFile (i);
		if ( other && strcmp ( other->title, LASTENTRY ) == 0 && IsText ( other ) ) file = other;
	}
	std::string title, where;
	if ( !file || !prototypes.Hint ( title, where, true ) ) return;
	file->SetContents ( Contents ( FileTexts::PROTOTYPE, "Prototype\n" + title + "\nat " + where,
								   "This is where we write down what is worth a visit.\n\n" + where + ": they have a program there that no shop sells. It is called " + title +
								   ", and it is encrypted.\n\nI am too old for this. Take it, and say hello to the LANTERN." ).c_str () );
	{
		CrissCross::System::MutexHolder lock ( &m );
		told = title;
	}
	Dirty ();

}

void Secrets::Daily ()
{

	Fill ();
	LastEntry ();

}

void Secrets::Update ()
{

	CheckTip ();

}

// ============================================================================
// Number;receiver;city;sum;picture;filled;told


void Secrets::Load ( DataFormat *data )
{

	char const *text = data->getData ( "secrets" );
	std::istringstream line ( text ? text : "" );
	std::vector <std::string> fields;
	std::string field;
	while ( std::getline ( line, field, ';' ) ) fields.push_back ( field );
	if ( fields.size () < 6 ) return;
	tip.number = fields [0];
	tip.receiver = fields [1];
	tip.city = fields [2];
	tip.sum = atoi ( fields [3].c_str () );
	tip.picture = atol ( fields [4].c_str () );
	filled = fields [5] == "1";
	told = fields.size () > 6 ? fields [6] : "";

}

void Secrets::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );
	std::ostringstream text;
	text << tip.number << ";" << tip.receiver << ";" << tip.city << ";" << tip.sum << ";" << tip.picture << ";" << filled << ";" << told;
	data->insert ( "secrets", text.str ().c_str (), DataFormat::TYPE_STRING );

}
