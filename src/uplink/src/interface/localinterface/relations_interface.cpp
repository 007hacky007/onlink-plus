#ifdef WIN32
#include <windows.h>
#endif

#include <algorithm>

#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"

#include "world/world.h"
#include "world/company/company.h"
#include "world/generator/relations.h"

#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/relations_interface.h"

#include "mmgr.h"

static int const WIDEST = 180;


RelationsInterface::RelationsInterface ()
	: RowsInterface ( "relations", "RELATIONS",
					  "No company thinks anything\nspecial of you.\n\n"
					  "Work for the same people more\noften, and they will remember.\nThey also remember break-ins\nthat lead back to you.",
					  "Click to see the partners and rivals of this company" )
{
}

static bool Better ( Company const *a, Company const *b )
{

	return a->opinion != b->opinion ? a->opinion > b->opinion : strcmp ( a->name, b->name ) < 0;

}

void RelationsInterface::Read ()
{

	Relations const &relations = game->GetWorld ()->plotgenerator.relations;
	std::vector <Company *> companies;
	DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i )
		if ( all->valid (i) && ( Relations::Level ( all->get (i) ) != Relations::NEUTRAL || relations.Blacklisted ( all->get (i) ) ) ) companies.push_back ( all->get (i) );
	delete all;
	std::sort ( companies.begin (), companies.end (), Better );

	for ( size_t i = 0; i < companies.size (); ++i ) {
		Row row;
		row.title = companies [i]->name;
		row.details = Relations::Word ( Relations::Level ( companies [i] ) );
		if ( relations.Blacklisted ( companies [i] ) ) row.details += ", you are on a blacklist";
		rows.push_back ( row );
	}

}

// The message box has 195 pixels and five lines

static std::string Cut ( std::string const &text )
{

	std::string cut = text;
	while ( GciTextWidth ( ( cut == text ? text : cut + "..." ).c_str () ) > WIDEST ) cut.erase ( cut.size () - 1 );
	return cut == text ? text : cut + "...";

}

void RelationsInterface::Click ( int index, char const *buttonname )
{

	std::string const name = rows [index].title;
	Company *company = game->GetWorld ()->GetCompany ( name.c_str () );
	std::vector <std::string> const partners = Relations::Partners ( company ), rivals = Relations::Rivals ( company );

	std::string text;
	for ( size_t i = 0; i < partners.size (); ++i ) text += Cut ( "Partner: " + partners [i] ) + "\n";
	for ( size_t i = 0; i < rivals.size (); ++i )
		text += Cut ( "Rival: " + ( Relations::Knows ( name, rivals [i] ) ? rivals [i] : "not known to you" ) ) + "\n";
	create_msgbox ( Cut ( name ).c_str (), text.c_str () );

}

int RelationsInterface::ScreenID () const
{

	return SCREEN_RELATIONS;

}
