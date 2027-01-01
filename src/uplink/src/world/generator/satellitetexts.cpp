#include "stdafx.h"

#include <string.h>

#include <sstream>

#include "app/app.h"
#include "app/globals.h"

#include "game/game.h"

#include "world/world.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/satellites.h"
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

std::string SatelliteTexts::SatelliteName ( int kind )
{

	if ( kind == Satellites::LANTERN ) return "LANTERN";
	if ( kind == Satellites::NUMBERS ) return "Carrier 4625";

	char const *const *names = kind == Satellites::RELAY ? RELAYS : kind == Satellites::WEATHER ? WEATHER : COMMUNICATION;
	std::string word;
	do word = kind == Satellites::SPY ? "ARGUS" : names [NumberGenerator::RandomNumber ( NAMES )]; while ( WordTaken ( word ) );
	return word + "-" + (char) ( '1' + NumberGenerator::RandomNumber ( 9 ) );

}

std::string SatelliteTexts::PlaceName ( int kind, char const *company )
{

	if ( kind == Satellites::BUNKER ) return std::string ( "Data bunker 11" );
	char const *const *names = kind == Satellites::PLATFORM ? PLATFORMS : kind == Satellites::POLAR ? POLARS : SHIPS;
	std::string name;
	do name = names [NumberGenerator::RandomNumber ( NAMES )]; while ( Taken ( name ) );
	return name;

}

std::string SatelliteTexts::FileName ( int kind )
{

	static char const *const WORDS [4] [4] = {
		{ "drilling-log", "pressure", "measurement", "crew-list" },
		{ "ice-core", "weather", "expedition", "mail-archive" },
		{ "freight-paper", "course", "engine-log", "harbour" },
		{ "deposit", "ledger", "minutes", "contract" }
	};
	static char const *const ENDINGS [4] = { "log", "dat", "pap", "arc" };
	std::ostringstream name;
	name << WORDS [kind] [NumberGenerator::RandomNumber ( 4 )] << "-" << 100 + NumberGenerator::RandomNumber ( 900 ) << "." << ENDINGS [kind];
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
