#include <ctype.h>
#include <string.h>

#include <algorithm>
#include <vector>

#include "vanbakel.h"
#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/data/data.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"

#include "world/world.h"
#include "world/connection.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/computer/logbank.h"
#include "world/generator/relations.h"

#include "interface/taskmanager/mimic.h"

#include "mmgr.h"

static int const WIDTH = 210;
static int const ROW = 15;
static char const MARK [] = "MIMIC ";


Mimic::Mimic () : WindowTask ( "mimic", "Mimic", WIDTH )
{

	source = NULL;
	sourceindex = -1;
	bounceid = 0;
	marking = false;

}

bool Mimic::Blamed ( AccessLog const *log, std::string &company )
{

	if ( !log || !log->data3 || strncmp ( log->data3, MARK, strlen ( MARK ) ) != 0 ) return false;
	company = log->data3 + strlen ( MARK );
	return game->GetWorld ()->GetCompany ( company.c_str () ) != NULL;

}

void Mimic::CreateParts ()
{

	int y = 13;
	AddPart ( "status", 0, 0, y, WIDTH, ROW, "Select a connection log", "The log that is going to be changed" );
	EclRegisterButtonCallbacks ( PartName ( "status" ).c_str (), PanelDraw, NULL, NULL, NULL );
	y += ROW;
	AddPart ( "name", 0, 0, y, WIDTH, ROW, "", "Type the beginning of a company's name" );
	EclRegisterButtonCallbacks ( PartName ( "name" ).c_str (), text_draw, NULL, button_click, button_highlight );
	EclMakeButtonEditable ( PartName ( "name" ).c_str () );
	y += ROW;
	AddPart ( "company", 0, 0, y, WIDTH, ROW, "", "Whom they are going to blame" );
	EclRegisterButtonCallbacks ( PartName ( "company" ).c_str (), PanelDraw, NULL, NULL, NULL );
	y += ROW;
	AddPart ( "mark", 0, 0, y, WIDTH, ROW, "Blame them", "Write this name into the log" );
	EclRegisterButtonCallback ( PartName ( "mark" ).c_str (), MarkClick );
	y += ROW;
	AddPart ( "bar", 0, 0, y, 0, 5, "", "Shows the progress" );
	EclRegisterButtonCallbacks ( PartName ( "bar" ).c_str (), ProgressDraw, NULL, NULL, NULL );

}

void Mimic::Stop ( char const *text )
{

	source = NULL;
	marking = false;
	SetText ( "status", 0, text );
	SetWidth ( "bar", 0, 0 );

}

static std::string Lower ( std::string text )
{

	for ( size_t i = 0; i < text.size (); ++i ) text [i] = (char) tolower ( (unsigned char) text [i] );
	return text;

}

void Mimic::Choose ()
{

	std::vector <std::string> names;
	if ( typed.empty () ) {

		// Without a wish somebody whom the player knows to be their rival

		std::vector <std::string> const rivals = Relations::Rivals ( game->GetWorld ()->GetCompany ( victim.c_str () ) );
		for ( size_t i = 0; i < rivals.size (); ++i ) if ( Relations::Knows ( victim, rivals [i] ) ) names.push_back ( rivals [i] );

	}
	else {

		DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
		for ( size_t i = 0; i < all->size (); ++i )
			if ( all->valid (i) && victim != all->get (i)->name && Relations::Ordinary ( all->get (i) ) &&
				 Lower ( all->get (i)->name ).compare ( 0, typed.size (), Lower ( typed ) ) == 0 ) names.push_back ( all->get (i)->name );
		delete all;

	}

	scapegoat = names.empty () ? "" : *std::min_element ( names.begin (), names.end () );
	SetText ( "company", 0, !scapegoat.empty () ? scapegoat.c_str () : typed.empty () ? "Type a name above" : "No such company" );

}

void Mimic::SetTarget ( UplinkObject *uo, char const *uos, int uoi )
{

	if ( marking || !uo || uo->GetOBJECTID () != OID_LOGBANK ) return;

	Player *player = game->GetWorld ()->GetPlayer ();
	LogBank *bank = (LogBank *) uo;
	AccessLog const *log = uoi >= 0 && bank->logs.valid (uoi) ? bank->logs.get (uoi) : NULL;
	Computer *comp = player->IsConnected () ? player->GetRemoteHost ()->GetComputer () : NULL;
	std::string company;

	if ( !comp || bank != &(comp->logbank) )		Stop ( "Only for logs on a server" );
	else if ( !log || log->TYPE == LOG_TYPE_DELETED )	Stop ( "There is no log" );
	else if ( log->TYPE != LOG_TYPE_CONNECTIONOPENED )	Stop ( "Take the log of a connection" );		// The one that looks suspicious later
	else if ( Blamed ( log, company ) )				Stop ( "They blame somebody already" );
	else if ( log->data3 && *log->data3 )			Stop ( "No room for a name" );
	else {

		source = bank;
		sourceindex = uoi;
		bounceid = player->GetConnection ()->bounceid;
		victim = comp->companyname;
		SetText ( "status", 0, ( "Log of " + victim ).c_str () );
		Choose ();

	}

}

void Mimic::MarkClick ( EclButton *button )
{

	Mimic *task = (Mimic *) FromButton ( button );
	if ( !task->source || task->marking || task->scapegoat.empty () ) return;

	Player *player = game->GetWorld ()->GetPlayer ();
	if ( !player->IsConnected () ) return;
	Computer *comp = player->GetRemoteHost ()->GetComputer ();
	if ( comp->security.IsRunning_Sentry () ) {
		task->Stop ( "A sentry guards the logs" );
		return;
	}

	task->marking = true;
	task->progress = 0;
	task->numticksrequired = TICKSREQUIRED_LOGMODIFIER;
	if ( comp->security.IsRunning_Monitor () ) player->GetConnection ()->BeginTrace ();

}

void Mimic::Tick ( int n )
{

	if ( !IsInterfaceVisible () || !source ) return;

	Player *player = game->GetWorld ()->GetPlayer ();
	if ( !player->IsConnected () || player->GetConnection ()->bounceid != bounceid ) {
		Stop ( "Connection lost" );
		return;
	}

	if ( !marking ) {
		EclButton const *name = EclGetButton ( PartName ( "name" ).c_str () );
		if ( name && typed != name->caption ) {
			typed = name->caption;
			Choose ();
		}
		return;
	}

	progress += n;
	SetWidth ( "bar", 0, (int) std::min ( (float) WIDTH, WIDTH * (float) progress / numticksrequired ) );
	if ( progress < numticksrequired ) return;

	AccessLog *log = source->logs.valid ( sourceindex ) ? source->logs.get ( sourceindex ) : NULL;
	if ( !log || log->TYPE == LOG_TYPE_DELETED ) {
		Stop ( "The log is gone" );
		return;
	}
	log->SetData3 ( ( MARK + scapegoat ).c_str () );
	Stop ( "Done. Select the next log" );

}
