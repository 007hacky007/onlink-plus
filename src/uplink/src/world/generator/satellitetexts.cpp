#include "stdafx.h"

#include <string.h>

#include <sstream>

#include "app/app.h"
#include "app/globals.h"

#include "game/game.h"

#include "world/world.h"
#include "world/generator/numbergenerator.h"
#include "world/computer/databank.h"
#include "world/generator/satellites.h"
#include "world/generator/secrets.h"
#include "world/generator/satellitetexts.h"

#include "mmgr.h"

static int const NAMES = 8;

static char const *const RELAYS [NAMES] = { "KESTREL", "HERON", "PETREL", "OSPREY", "MARTIN", "PLOVER", "CURLEW", "TERN" };
static char const *const WEATHER [NAMES] = { "CIRRUS", "NIMBUS", "STRATUS", "ZEPHYR", "MISTRAL", "SIROCCO", "MONSOON", "HALO" };
static char const *const COMMUNICATION [NAMES] = { "COURIER", "HERALD", "ENVOY", "TRIBUNE", "SIGNAL", "COMPASS", "ECHO", "BEACON" };

static char const *const PLATFORMS [NAMES] = { "North Ridge", "Deep Anchor", "Black Shoal", "Cold Harbour", "Long Reach", "Grey Bank", "Iron Tide", "Far Horizon" };
static char const *const POLARS [NAMES] = { "Station Borealis", "Station White Bay", "Station Long Night", "Station Ice Edge", "Station Pole Star", "Station Blue Glacier", "Station Snow Hill", "Station Cape Frost" };
static char const *const SHIPS [NAMES] = { "MV Northern Trader", "MV Blue Meridian", "MV Lady Agnes", "MV Ocean Courier", "MV Silver Wake", "MV Pacific Lantern", "MV Star of Lima", "MV Evening Tide" };


static bool Taken ( std::string const &name )
{

	return game->GetWorld ()->GetComputer ( name.c_str () ) != NULL;

}

static bool WordTaken ( std::string const &word )							// No two with the same one
{

	for ( char number = '1'; number <= '9'; ++number ) if ( Taken ( word + "-" + number ) ) return true;
	return false;

}

std::string SatelliteTexts::SatelliteName ( int kind, std::string const &before )
{

	if ( kind == Satellites::LANTERN ) return "LANTERN";
	if ( kind == Satellites::NUMBERS ) return "Carrier 4625";

	char const *const *names = kind == Satellites::RELAY ? RELAYS : kind == Satellites::WEATHER ? WEATHER : COMMUNICATION;
	std::string word;
	do word = kind == Satellites::SPY ? "ARGUS" : names [NumberGenerator::RandomNumber ( NAMES )]; while ( WordTaken ( word ) );
	std::string name;
	do name = word + "-" + (char) ( '1' + NumberGenerator::RandomNumber ( 9 ) ); while ( name == before );
	return name;

}

std::string SatelliteTexts::PlaceName ( int kind, char const *company )
{

	if ( kind == Satellites::BUNKER ) return std::string ( "Data bunker 11" );
	char const *const *names = kind == Satellites::PLATFORM ? PLATFORMS : kind == Satellites::POLAR ? POLARS : SHIPS;
	std::string name;
	do name = names [NumberGenerator::RandomNumber ( NAMES )]; while ( Taken ( name ) );
	return name;

}

static int const KINDS = 4, WORDSEACH = 4;

static char const *const WORDS [KINDS] [WORDSEACH] = {						// Those that can be falsified first
	{ "drilling-log", "pressure", "measurement", "crew-list" },
	{ "ice-core", "weather", "expedition", "mail-archive" },
	{ "freight-paper", "course", "engine-log", "harbour" },
	{ "deposit", "ledger", "contract", "minutes" }
};
static int const FALSIFIED [KINDS] = { 3, 2, 3, 3 };
static char const *const FALSE_MARK = "FALSIFIED";

// What stands in them, two of each, and what stands in the false ones.  {n} is a small number, {m} one of three digits

static char const *const PLACETEXTS [KINDS] [WORDSEACH] [2] = {
	{ { "Drilled {n} metres today, {n} more than yesterday. The drill makes a new sound, and nobody likes it.",
		"Depth {m} metres. The drill is stuck again. We turn the music down and listen for an hour." },
	  { "Pressure at the well: {m} bar. At noon it was lower, at night it was higher, and we slept badly.",
		"Pressure {m} bar and rising since breakfast. The red lamp is on. The lamp behind the red lamp is not." },
	  { "Measured at the north leg: {n} cm more rust than in spring. Measured twice, because nobody wanted to believe it.",
		"We measure the waves every hour. The highest of the night had {n} metres and took a chair with it." },
	  { "Crew on board: {n}{n}. Two are ill, one is in love, and the cook wants to go home.",
		"The crew of the next shift comes on day {n}. Send somebody who can play chess." } },
	{ { "Ice core {m}, {n}00 metres deep. The air in it is older than any company that would like to buy it.",
		"Core {m} broke on the way up. The lower part shows {n} warm summers that are in no other core." },
	  { "Wind {n}0 km/h, temperature minus {n}{n}. The instrument on the roof has gone to look for the other instrument.",
		"Clear night, hardly any wind, minus {n}1. We saw a satellite, and it was not on our list." },
	  { "Expedition, day {m}: {n} km towards the coast. The dogs are fine and ask for more fish.",
		"Plan of the expedition: {n} people, two sledges, one map. The map is from the last century." },
	  { "{m} letters that could not be sent, because the line was down. Most of them begin with an excuse.",
		"Old letters of the station. Number {m} is from somebody who was never here." } },
	{ { "Container {m}: machine parts\nContainer {m}b: also machine parts, but they move\nPlease do not open either of them.",
		"{m} containers on board, {n} without a paper. The captain says that they came with the ship." },
	  { "New course {m} degrees since midnight. We go around the storm, and around a customs boat.",
		"We have left the planned course for {n} hours. There is nothing to see there, and nobody saw it." },
	  { "Engine {n}: {m} turns a minute. Oil is fine, heat is fine, the noise is not.",
		"Engine log: stopped for {n} hours, reason unknown. Started again, reason unknown as well." },
	  { "The harbour takes {m} credits a night. For {n}0 more nobody asks what is on board.",
		"Next harbour in {n} days. The agent there will bring fruit, fuel and new numbers for the ship." } },
	{ { "Deposit {m}: one box, {n} kilograms. The owner comes once a year and always alone.",
		"Deposit {m} has not been paid for {n} years. We do not open it. We have moved it further down." },
	  { "Ledger, page {m}: paid in {n}00000 credits, paid out nothing. The name is in the other ledger.",
		"Ledger of the lower floor. {n} accounts without an owner, and all of them are growing." },
	  { "Contract {m}: we keep what we were given, for {n}0 years, and we do not ask what it is.",
		"Contract {m}, signed by both sides. One of the two signatures belongs to a company that does not exist." },
	  { "Minutes of meeting {m}: {n} guests, no names. Nothing was written down, except this.",
		"Minutes: it was decided to dig {n} metres deeper. Nobody asked what for." } }
};

static char const *const FALSETEXTS [KINDS] [WORDSEACH - 1] = {
	{ "Drilled 0 metres today. The drill works well, there is just nothing down there. We recommend to sell the field.",
	  "Pressure at the well: 40 bar. It was 40 bar on every single day, also on the day without an instrument.",
	  "All values measured are within the limits. The limits were measured afterwards." },
	{ "Ice core {m} shows that it has always been exactly as warm as last year. No further questions.",
	  "Sunny, no wind, plus 21 degrees. The whole winter has been like that, and nobody needs a new forecast.", "" },
	{ "Container {m}: teddy bears\nContainer {m}b: more teddy bears\nAll papers complete.",
	  "The ship was on its planned course the whole time. {n} islands can confirm it.",
	  "Engine {n} ran without a break for the whole week. The ship cannot have stopped anywhere." },
	{ "Deposit {m}: empty. It was empty when it was brought, and the owner was very kind about it.",
	  "Ledger, page {m}: paid out everything, with a receipt. The balance has always been 0.",
	  "Contract {m} ends today, as both sides have wished for a long time." }
};

std::string SatelliteTexts::PlaceText ( Data const *data )
{

	if ( !data || data->TYPE != DATATYPE_DATA ) return "";
	std::string const title = data->title;
	size_t const dash = title.rfind ( '-' );
	if ( dash == std::string::npos ) return "";
	int const number = atoi ( title.c_str () + dash + 1 );
	for ( int kind = 0; kind < KINDS; ++kind )
		for ( int i = 0; i < WORDSEACH; ++i ) {
			if ( title.compare ( 0, dash, WORDS [kind] [i] ) != 0 ) continue;
			bool const falsified = i < FALSIFIED [kind] && data->contents && strcmp ( data->contents, FALSE_MARK ) == 0;
			std::string text = falsified ? FALSETEXTS [kind] [i] : PLACETEXTS [kind] [i] [number % 2];
			char digits [16];
			for ( size_t at = text.find ( '{' ); at != std::string::npos; at = text.find ( '{' ) ) {
				UplinkSnprintf ( digits, sizeof ( digits ), "%d", text [at + 1] == 'm' ? number : 2 + number / 2 % 7 );
				text.replace ( at, 3, digits );
			}
			return text;
		}
	return "";

}

void SatelliteTexts::Falsify ( Data *data )
{

	UplinkAssert ( data );
	data->SetContents ( FALSE_MARK );

}

char const *SatelliteTexts::FalsifyJob ( int kind )
{

	return kind == Satellites::SHIP ? "Falsify the papers of a ship" : kind == Satellites::BUNKER ? "Falsify a document in a data bunker" : "Falsify the measurements of a remote station";

}

std::string SatelliteTexts::FileName ( int kind, bool falsify )
{

	static char const *const ENDINGS [KINDS] = { "log", "dat", "pap", "arc" };
	std::ostringstream name;
	name << WORDS [kind] [NumberGenerator::RandomNumber ( falsify ? FALSIFIED [kind] : WORDSEACH )] << "-" << 100 + NumberGenerator::RandomNumber ( 900 ) << "." << ENDINGS [kind];
	return name.str ();

}

char const *SatelliteTexts::Kind ( int kind )
{

	static char const *const KINDS [] = { "relay satellite", "weather satellite", "communication satellite", "government satellite", "old satellite", "carrier signal" };
	return KINDS [kind];

}

char const *SatelliteTexts::PlaceKind ( int kind )
{

	static char const *const KINDS [] = { "drilling platform", "polar station", "ship", "data bunker" };
	return KINDS [kind];

}

std::string SatelliteTexts::BurnHeadline ( std::string const &name )
{

	return "Satellite " + name + " burns up";

}

std::string SatelliteTexts::BurnNews ( std::string const &name, std::string const &owner, int kind )
{

	return std::string ( "The " ) + Kind ( kind ) + " " + name + " has left its orbit and burned up in the atmosphere. People on two continents have made a wish.\n\n"
		   "Its owner " + ( owner == "Government" ? "does not want to say what it was for" : owner + " speaks of a command that nobody in the company has sent" ) + ". "
		   "Engineers say that a satellite does not fall by itself, and that somebody must have had the command key.\n\n"
		   "A replacement has been ordered. Until it is up there, the others have more to do.";

}

// ============================================================================
// Recordings: DOWNLINK;address;second;text


static char const *const HEAD = "DOWNLINK;";

static std::string Number ( int from, int count )
{

	std::ostringstream text;
	text << from + NumberGenerator::RandomNumber ( count );
	return text.str ();

}

static std::string Pick ( char const *const *texts, int count )
{

	return texts [NumberGenerator::RandomNumber ( count )];

}

static std::string PlaceOfSomebody ( std::string const &except )
{

	Satellites const &satellites = TheSatellites ();
	std::vector <std::string> known;
	for ( int i = 0; i < (int) satellites.NumPlaces (); ++i ) if ( satellites.GetPlace ( i ).known && satellites.PlaceName ( i ) != except ) known.push_back ( satellites.PlaceName ( i ) );
	return known.empty () ? "nobody" : known [NumberGenerator::RandomNumber ( (int) known.size () )];

}

std::string SatelliteTexts::Recording ( int slot )
{

	static char const *const CALLS [] = {
		"Shift change done, 3 people stay longer. Send coffee, we mean it.",
		"Supply boat is late again. Nobody here is surprised.",
		"Pump two is back. The noise is not a fault, the noise is Erik.",
		"Please repeat the last table, a third of it came twice.",
		"The cook has won the chess cup. Morale is mixed.",
		"We have counted the barrels three times and got four results."
	};
	static char const *const WORDS [] = {
		"Front moves east, pressure falls by evening.",
		"Clouds over the whole northern picture, next try in one round.",
		"Ice border 12 km further south than last week.",
		"Storm warning for all ships, details in the next block."
	};
	static char const *const LETTERS [] = {
		"Minutes of the board: no decision, but a long one.",
		"The new logo costs more than the old building.",
		"Travel office: all flights of the 12th are booked twice.",
		"Legal says we may say it, if nobody asks who said it.",
		"Payroll run finished. Four people got the salary of one, one of them called."
	};
	Satellites const &satellites = TheSatellites ();
	std::string const name = satellites.Name ( slot ), first = PlaceOfSomebody ( "" );
	std::ostringstream text;
	text << HEAD << satellites.Get ( slot ).ip << ";" << Orbits::Seconds ( &(game->GetWorld ()->date) ) << ";";
	switch ( Satellites::Kind ( slot ) ) {
		case Satellites::RELAY:
			text << name << ", VOICE AND DATA, BLOCK " << Number ( 100, 900 ) << "\n\n" << first << ":\n" << Pick ( CALLS, 6 ) << "\n\n" << PlaceOfSomebody ( first ) << ":\n" << Pick ( CALLS, 6 );
			break;
		case Satellites::WEATHER:
			text << name << ", WEATHER BLOCK " << Number ( 100, 900 ) << "\n\nTemperature " << Number ( -20, 50 ) << ", wind " << Number ( 2, 80 ) << " km/h, pressure " << Number ( 960, 90 ) << "\n" << Pick ( WORDS, 4 );
			break;
		case Satellites::COMMUNICATION:
			text << name << ", COMPANY MAIL, BLOCK " << Number ( 100, 900 ) << "\n\n" << Pick ( LETTERS, 5 ) << "\n\n" << Pick ( LETTERS, 5 );
			break;
		case Satellites::SPY:
			text << name << ", ENCRYPTED, BLOCK " << Number ( 100, 900 ) << "\n\nOnly the header can be read: one picture, sharper than anything on the market, for somebody without a name.";
			break;
		case Satellites::LANTERN:
			text << name << ", BEACON\n\nI am still here. I am still here. Battery " << Number ( 31, 9 ) << " percent. I am still here.";
			break;
		default:
			text << Secrets::Digits ();
	}
	return text.str ();

}

static std::string Field ( Data const *data, int number )		// The last one is the whole rest
{

	if ( !SatelliteTexts::IsRecording ( data ) ) return "";
	std::string rest = data->contents + strlen ( HEAD );
	for ( int i = 0; i < number; ++i ) {
		size_t const at = rest.find ( ';' );
		if ( at == std::string::npos ) return "";
		rest = rest.substr ( at + 1 );
	}
	return number < 2 ? rest.substr ( 0, rest.find ( ';' ) ) : rest;

}

bool SatelliteTexts::IsRecording ( Data const *data )
{

	return data && data->contents && strncmp ( data->contents, HEAD, strlen ( HEAD ) ) == 0;

}

std::string SatelliteTexts::RecordedFrom ( Data const *data )
{

	return Field ( data, 0 );

}

long SatelliteTexts::RecordedAt ( Data const *data )
{

	return atol ( Field ( data, 1 ).c_str () );

}

std::string SatelliteTexts::RecordingText ( Data const *data )
{

	return Field ( data, 2 );

}
