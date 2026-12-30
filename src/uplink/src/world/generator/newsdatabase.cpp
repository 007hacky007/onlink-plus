
#include "stdafx.h"

#include <string.h>

#include <string>
#include <vector>

#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/person.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/company/companyuplink.h"
#include "world/company/news.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/securitysystem.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/computer/computerscreen/highsecurityscreen.h"
#include "world/computer/computerscreen/logscreen.h"
#include "world/computer/computerscreen/menuscreen.h"
#include "world/computer/computerscreen/messagescreen.h"
#include "world/computer/computerscreen/retinascreen.h"
#include "world/computer/computerscreen/useridscreen.h"
#include "world/generator/freight.h"
#include "world/generator/newsdatabase.h"
#include "world/generator/sniffers.h"

#include "interface/remoteinterface/remoteinterface.h"

#include "mmgr.h"


static CompanyUplink *Uplink ()
{

	CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	UplinkAssert ( uplink );
	return uplink;

}

static int IndexOf ( News const *story )
{

	LList <News *> &news = Uplink ()->news;
	for ( size_t i = 0; i < news.size (); ++i )
		if ( news.valid (i) && news.get (i) == story ) return (int) i;
	return -1;

}

static bool IsPersonal ( News const *story )
{

	return story->NEWSTYPE == NEWS_TYPE_ARREST || story->NEWSTYPE == NEWS_TYPE_RELEASED;

}

static Computer *Subject ( News const *story )
{

	VLocation *place = game->GetWorld ()->GetVLocation ( story->data1 );
	return place ? place->GetComputer () : NULL;

}

static bool Contains ( News const *story, char const *name )
{

	return *name && ( strstr ( story->headline, name ) || strstr ( story->GetDetails (), name ) );

}


std::string NewsDatabase::Stamp ( News const *story )
{

	return Sniffers::Stamp ( &(story->date) );

}

News *NewsDatabase::Find ( char const *headline, char const *stamp )
{

	LList <News *> &news = Uplink ()->news;
	for ( size_t i = 0; i < news.size (); ++i )
		if ( news.valid (i) && strncmp ( news.get (i)->headline, headline, strlen ( headline ) ) == 0 && Stamp ( news.get (i) ) == stamp )
			return news.get (i);
	return NULL;

}

bool NewsDatabase::CanBeEdited ( News const *story )
{

	if ( !story || !story->GetDetails () || story->NEWSTYPE == NEWS_TYPE_NONE ) return false;
	if ( story->NEWSTYPE == NEWS_TYPE_PLANTED ) return true;

	if ( IsPersonal ( story ) ) {
		Person *person = game->GetWorld ()->GetPerson ( story->data1 );
		return !person || person->istargetable;
	}

	// Computers of a plot are not for other missions.  One that is gone was not of a plot

	Computer *comp = Subject ( story );
	return !comp || comp->istargetable || strcmp ( comp->companyname, "Government" ) == 0;

}

std::string NewsDatabase::NameIn ( News const *story )
{

	if ( !story || !story->GetDetails () || story->NEWSTYPE == NEWS_TYPE_NONE || story->NEWSTYPE == NEWS_TYPE_PLANTED ) return "";

	World *world = game->GetWorld ();
	bool const personal = IsPersonal ( story );

	Computer *comp = personal ? NULL : Subject ( story );
	char const *first = personal ? story->data1 : comp ? comp->companyname : "";
	if ( Contains ( story, first ) && strcmp ( first, "Government" ) != 0 && strcmp ( first, "Uplink" ) != 0 ) return first;

	// Changed before.  The longest one, some names are a part of others

	std::string found;
	DArray <char const *> *names = personal ? world->people.ConvertIndexToDArray () : world->companies.ConvertIndexToDArray ();
	for ( size_t i = 0; i < names->size (); ++i )
		if ( names->valid (i) && strlen ( names->get (i) ) > found.size () && strcmp ( names->get (i), "Government" ) != 0 &&
			 strcmp ( names->get (i), "Uplink" ) != 0 && Contains ( story, names->get (i) ) ) found = names->get (i);
	delete names;
	return found;

}

bool NewsDatabase::Withdraw ( News *story )
{

	int const index = IndexOf ( story );
	if ( index == -1 || !CanBeEdited ( story ) ) return false;
	Uplink ()->DeleteNews ( index );
	return true;

}

std::string NewsDatabase::Replaced ( std::string text, std::string const &from, std::string const &to )
{

	for ( size_t at = text.find ( from ); !from.empty () && at != std::string::npos; at = text.find ( from, at + to.size () ) )
		text.replace ( at, from.size (), to );
	return text;

}

bool NewsDatabase::ChangeName ( News *story, char const *newname )
{

	if ( IndexOf ( story ) == -1 || !CanBeEdited ( story ) ) return false;

	std::string const oldname = NameIn ( story );
	World *world = game->GetWorld ();
	bool const known = IsPersonal ( story ) ? world->GetPerson ( newname ) != NULL : world->GetCompany ( newname ) != NULL;
	if ( oldname.empty () || oldname == newname || !known ) return false;

	std::string const headline = Replaced ( story->headline, oldname, newname );
	std::string const details = Replaced ( story->GetDetails (), oldname, newname );
	if ( headline.size () >= SIZE_NEWS_HEADLINE ) return false;

	// Its data still say what has happened, other missions look there

	story->SetHeadline ( headline.c_str () );
	story->SetDetails ( details.c_str () );
	story->Dirty ();
	return true;

}


// ============================================================================
// Stories in files


Data *NewsDatabase::MakeFile ( char const *title, char const *headline, char const *text )
{

	UplinkAssert ( strlen ( headline ) < SIZE_NEWS_HEADLINE );
	Data *data = new Data ();
	data->SetTitle ( title );
	data->SetDetails ( DATATYPE_DATA, 1, 0, 0, 0, 1.0f, SOFTWARETYPE_NONE, ( std::string ( headline ) + "\n" + text ).c_str () );
	return data;

}

bool NewsDatabase::IsStory ( Data const *data )
{

	return data && data->TYPE == DATATYPE_DATA && data->contents && strncmp ( data->title, "story_", 6 ) == 0 && strchr ( data->contents, '\n' ) &&
		   !data->encrypted && !data->compressed;

}

std::string NewsDatabase::Headline ( Data const *data )
{

	std::string const text = data->contents;
	return text.substr ( 0, text.find ( '\n' ) );

}

bool NewsDatabase::Submit ( Data const *story )
{

	if ( !IsStory ( story ) ) return false;

	std::string const headline = Headline ( story );
	std::string const text = std::string ( story->contents ).substr ( headline.size () + 1 );

	LList <News *> &news = Uplink ()->news;
	for ( size_t i = 0; i < news.size (); ++i )
		if ( news.valid (i) && headline == news.get (i)->headline && text == news.get (i)->GetDetails () ) return false;

	News *added = new News ();
	added->SetHeadline ( headline.c_str () );
	added->SetDetails ( text.c_str () );
	added->SetData ( NEWS_TYPE_PLANTED );
	Uplink ()->CreateNews ( added );
	return true;

}


// ============================================================================
// The computer


void generateNewsDatabaseScreens ( Computer *comp )
{

	UplinkAssert ( comp );

	char const *title = COMPUTERNAME_NEWSDATABASE;

	MessageScreen *welcome = new MessageScreen ();
	welcome->SetMainTitle ( title );
	welcome->SetSubTitle ( "Welcome" );
	welcome->SetTextMessage ( "What stands here is read by every newspaper of the world.\n\n"
							  "The archive of the last month is open to everybody.\n"
							  "Only the editor on duty publishes, corrects and withdraws stories.\n" );
	welcome->SetButtonMessage ( "Continue" );
	welcome->SetNextPage ( 1 );
	comp->AddComputerScreen ( welcome, 0 );

	MenuScreen *menu = new MenuScreen ();
	menu->SetMainTitle ( title );
	menu->SetSubTitle ( "Main Menu" );
	menu->AddOption ( "Read the news", "The stories of the last month", 2, 10 );
	menu->AddOption ( "Editors", "For the editor on duty", 3, 10 );
	menu->AddOption ( "Edit the news", "Change, withdraw and submit stories", 6, 1 );
	menu->AddOption ( "View Logs", "View the access logs on this system", 7, 1 );
	comp->AddComputerScreen ( menu, 1 );

	GenericScreen *news = new GenericScreen ();
	news->SetMainTitle ( title );
	news->SetSubTitle ( "News" );
	news->SetNextPage ( 1 );
	news->SetScreenType ( SCREEN_NEWSSCREEN );
	comp->AddComputerScreen ( news, 2 );

	HighSecurityScreen *security = new HighSecurityScreen ();
	security->SetMainTitle ( title );
	security->SetSubTitle ( "Authorisation required" );
	security->AddSystem ( "UserID / password verification", 4 );
	security->AddSystem ( "Retina Scanner", 5 );
	security->SetNextPage ( 1 );
	comp->AddComputerScreen ( security, 3 );

	UserIDScreen *login = new UserIDScreen ();
	login->SetMainTitle ( title );
	login->SetSubTitle ( "Log in" );
	login->SetDifficulty ( HACKDIFFICULTY_NEWSDATABASE );
	login->SetNextPage ( 3 );
	comp->AddComputerScreen ( login, 4 );

	RetinaScreen *scanner = new RetinaScreen ();
	scanner->SetMainTitle ( title );
	scanner->SetSubTitle ( "Retina scan required" );
	scanner->SetNextPage ( 3 );
	comp->AddComputerScreen ( scanner, 5 );

	GenericScreen *edit = new GenericScreen ();
	edit->SetMainTitle ( title );
	edit->SetSubTitle ( "Edit the news" );
	edit->SetNextPage ( 1 );
	edit->SetScreenType ( SCREEN_NEWSEDITSCREEN );
	comp->AddComputerScreen ( edit, 6 );

	LogScreen *logs = new LogScreen ();
	logs->SetTarget ( LOGSCREEN_TARGET_ACCESSLOGS );
	logs->SetMainTitle ( title );
	logs->SetSubTitle ( "Access logs" );
	logs->SetNextPage ( 1 );
	comp->AddComputerScreen ( logs, 7 );

}

void NewsDatabase::Ensure ()
{

	Computer *comp = game->GetWorld ()->GetComputer ( COMPUTERNAME_NEWSDATABASE );
	if ( comp ) {
		if ( !comp->routelimit ) comp->SetRouteLimit ( ROUTELIMIT_NEWS );
		return;
	}

	comp = CreatePublicDatabase ( COMPUTERNAME_NEWSDATABASE, IP_NEWSDATABASE, TRACESPEED_NEWSDATABASE );
	comp->security.AddSystem ( SECURITY_TYPE_PROXY, 3 );
	comp->security.AddSystem ( SECURITY_TYPE_FIREWALL, 3 );
	comp->security.AddSystem ( SECURITY_TYPE_MONITOR, 3 );
	comp->SetRouteLimit ( ROUTELIMIT_NEWS );
	generateNewsDatabaseScreens ( comp );

}

