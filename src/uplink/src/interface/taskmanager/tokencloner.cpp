
#include <stdio.h>
#include <string.h>

#include "vanbakel.h"
#include "eclipse.h"
#include "gucci.h"
#include "soundgarden.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/player.h"
#include "world/connection.h"
#include "world/computer/computer.h"
#include "world/computer/computerscreen/tokenscreen.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/tokens.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/tokenscreen_interface.h"
#include "interface/taskmanager/tokencloner.h"

#include "mmgr.h"

static int const WIDTH = 188;
static int const ROW = 13;


TokenCloner::TokenCloner () : WindowTask ( "tokencloner", "Token Cloner", WIDTH )
{

	step = 0;
	lastupdate = 0;

}

void TokenCloner::CreateParts ()
{

	int const needed = Tokens::CodesNeeded ( version );
	int y = ROW;

	for ( int i = 0; i < needed; ++i ) {
		AddPart ( "code", i, 0, y, WIDTH, ROW, "", "The codes that were heard" );
		EclRegisterButtonCallbacks ( PartName ( "code", i ).c_str (), PanelDraw, NULL, NULL, NULL );
		y += ROW;
	}

	AddPart ( "next", 0, 0, y, WIDTH - 50, 15, "Next: ------", "The code that comes next" );
	EclRegisterButtonCallbacks ( PartName ( "next" ).c_str (), PanelDraw, NULL, NULL, NULL );
	AddPart ( "use", 0, WIDTH - 50, y, 50, 15, "Use now", "Try it with one code less" );
	EclRegisterButtonCallback ( PartName ( "use" ).c_str (), UseClick );
	y += 15;

	AddPart ( "border", 0, 0, y, WIDTH, 15, "", "" );
	EclRegisterButtonCallbacks ( PartName ( "border" ).c_str (), BorderDraw, NULL, NULL, NULL );
	AddPart ( "progress", 0, 0, y + 1, 0, 13, "Select a token lock", "Shows how many codes were heard" );
	EclRegisterButtonCallbacks ( PartName ( "progress" ).c_str (), ProgressDraw, NULL, NULL, NULL );

}

TokenScreenInterface *TokenCloner::Lock () const
{

	RemoteInterfaceScreen *screen = game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
	if ( ip.empty () || !screen || screen->ScreenID () != SCREEN_TOKENSCREEN ) return NULL;

	TokenScreenInterface *lock = (TokenScreenInterface *) screen;
	return ip == lock->GetComputerScreen ()->GetComputer ()->ip ? lock : NULL;

}

void TokenCloner::SetTarget ( UplinkObject *uo, char const *uos, int uoi )
{

	if ( !uo || uo->GetOBJECTID () != OID_TOKENSCREEN || !ip.empty () ) return;

	Computer *comp = ((ComputerScreen *) uo)->GetComputer ();
	UplinkAssert (comp);

	ip = comp->ip;
	step = Tokens::Step ( &(game->GetWorld ()->date) );
	codes.clear ();

	EclButton *button = EclGetButton ( uos );
	UplinkAssert (button);
	MoveTo ( button->x, button->y + button->height + 130, 1000 );	// Below the buttons of the screens behind the lock

	if ( comp->security.IsRunning_Monitor () )
		game->GetWorld ()->GetPlayer ()->GetConnection ()->BeginTrace ();

	SetText ( "progress", 0, "Listening..." );
	ShowCodes ();

}

void TokenCloner::ShowCodes ()
{

	Tokens const &tokens = game->GetWorld ()->plotgenerator.tokens;
	int const needed = Tokens::CodesNeeded ( version );
	int const heard = tokens.Heard ( ip.c_str () );
	int const before = heard - (int) codes.size ();

	for ( int i = 0; i < needed; ++i ) {
		char text [64] = "";
		if ( i < before ) UplinkSnprintf ( text, sizeof ( text ), "Code %d:  heard before", i + 1 );
		else if ( i < heard ) UplinkSnprintf ( text, sizeof ( text ), "Code %d:  %s", i + 1, codes [i - before].c_str () );
		SetText ( "code", i, text );
	}

	// More digits stand still with every code

	std::string next = Tokens::CodeAt ( ip.c_str (), step + 1 );
	int const known = std::min ( heard, needed ) * (int) next.size () / needed;
	for ( size_t i = known; i < next.size (); ++i ) next [i] = (char) ( '0' + NumberGenerator::RandomNumber ( 10 ) );
	SetText ( "next", 0, ( "Next: " + next ).c_str () );

	SetWidth ( "progress", 0, WIDTH * std::min ( heard, needed ) / needed );

}

void TokenCloner::Finish ()
{

	TokenScreenInterface *lock = Lock ();
	UplinkAssert (lock);

	SetWidth ( "progress", 0, WIDTH );
	SetText ( "progress", 0, "Finished." );
	ip = "";
	SgPlaySound ( "sounds/runsoftware.wav", true );
	lock->Open ();

}

void TokenCloner::UseClick ( EclButton *button )
{

	((TokenCloner *) FromButton ( button ))->UseNow ();

}

void TokenCloner::UseNow ()
{

	TokenScreenInterface *lock = Lock ();
	Tokens &tokens = game->GetWorld ()->plotgenerator.tokens;

	if ( !lock || tokens.Heard ( ip.c_str () ) < Tokens::CodesNeeded ( version ) - 1 ) {
		SetText ( "progress", 0, lock ? "Not enough codes" : "Select a token lock" );
		return;
	}

	if ( NumberGenerator::RandomNumber ( 100 ) < 50 ) {
		Finish ();
		return;
	}

	// Wrong.  The lock begins again, and somebody may look

	tokens.Forget ( ip.c_str () );
	codes.clear ();
	SetText ( "progress", 0, "Wrong code" );
	ShowCodes ();

	if ( lock->GetComputerScreen ()->GetComputer ()->security.IsRunning_Monitor () )
		game->GetWorld ()->GetPlayer ()->GetConnection ()->BeginTrace ();

}

void TokenCloner::Tick ( int n )
{

	if ( ip.empty () || !IsInterfaceVisible () ) return;

	if ( !Lock () ) {
		ip = "";
		SetText ( "progress", 0, "Select a token lock" );
		return;
	}

	Tokens &tokens = game->GetWorld ()->plotgenerator.tokens;
	int const needed = Tokens::CodesNeeded ( version );

	// A code counts when it was shown to its end

	long long const now = Tokens::Step ( &(game->GetWorld ()->date) );
	if ( now != step ) {
		int const heard = tokens.Heard ( ip.c_str () );
		tokens.Hear ( ip.c_str () );
		if ( tokens.Heard ( ip.c_str () ) > heard ) codes.push_back ( Tokens::CodeAt ( ip.c_str (), step ) );
		step = now;
		SetText ( "progress", 0, "Listening..." );
		ShowCodes ();
	}

	if ( tokens.Heard ( ip.c_str () ) >= needed ) {
		Finish ();
		return;
	}

	if ( EclGetAccurateTime () > lastupdate + 75 ) {
		ShowCodes ();
		lastupdate = (int) EclGetAccurateTime ();
	}

}
