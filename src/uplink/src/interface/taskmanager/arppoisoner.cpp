#include <stdio.h>
#include <string.h>

#include <algorithm>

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
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/lancomputer.h"
#include "world/computer/lanmonitor.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/highsecurityscreen.h"
#include "world/computer/computerscreen/menuscreen.h"
#include "world/computer/computerscreen/passwordscreen.h"

#include "interface/taskmanager/arppoisoner.h"

#include "mmgr.h"


static int const WIDTH = 188;
static int const ROW = 15;


int ArpPoisoner::Seconds ( float version, bool guard )
{

	int const seconds = version >= 3.0f ? 90 : version >= 2.0f ? 60 : 40;
	return guard ? seconds / 2 : seconds;

}

ArpPoisoner::ArpPoisoner () : WindowTask ( "arppoisoner", "ARP Poisoner", WIDTH )
{

	state = IDLE;
	system = -1;
	ticksdone = 0.0f;
	known = false;

}

void ArpPoisoner::CreateParts ()
{

	AddPart ( "border", 0, 0, 13, WIDTH, ROW, "", "" );
	EclRegisterButtonCallbacks ( PartName ( "border" ).c_str (), BorderDraw, BorderClick, button_click, button_highlight );

	AddPart ( "progress", 0, 0, 14, WIDTH, ROW - 2, "Select target system", "Shows how long the link stays open" );
	EclRegisterButtonCallbacks ( PartName ( "progress" ).c_str (), ProgressDraw, BorderClick, button_click, button_highlight );

	AddPart ( "password", 0, 0, 13 + ROW, WIDTH, ROW, "", "What came over the link" );
	EclRegisterButtonCallbacks ( PartName ( "password" ).c_str (), PanelDraw, NULL, NULL, NULL );

}

LanComputer *ArpPoisoner::Network () const
{

	Player *player = game->GetWorld ()->GetPlayer ();
	if ( !player->IsConnected () || ip != player->remotehost ) return NULL;

	Computer *comp = player->GetRemoteHost ()->GetComputer ();
	UplinkAssert ( comp );
	return comp->GetOBJECTID () == OID_LANCOMPUTER ? (LanComputer *) comp : NULL;

}

void ArpPoisoner::Stop ( char const *text )
{

	state = IDLE;
	SetWidth ( "progress", 0, WIDTH );
	SetText ( "progress", 0, text );

}

void ArpPoisoner::SetTarget ( UplinkObject *uo, char const *uos, int uoi )
{

	/*

		uo  : LanComputer object
		uos : Name of button representing system
		uoi : index of system in lan computer

		*/

	if ( state != IDLE || !uo || uo->GetOBJECTID () != OID_LANCOMPUTER ) return;

	LanComputer *comp = (LanComputer *) uo;
	if ( !comp->systems.valid ( uoi ) ) return;

	EclButton *button = EclGetButton ( uos );
	UplinkAssert ( button );
	MoveTo ( button->x - 20, button->y + button->height + 5, 300 );

	if ( LanMonitor::poisoned != -1 ) {
		Stop ( "One link at a time" );
		return;
	}
	if ( !LanMonitor::IsInConnection ( uoi ) ) {
		Stop ( "No way to this system" );
		return;
	}

	ip = comp->ip;
	system = uoi;
	ticksdone = 0.0f;
	known = false;
	state = POISONING;
	SetText ( "progress", 0, "Poisoning..." );
	SetText ( "password", 0, "" );

}

// Behind the first screen of a system, maybe with other locks beside it

char const *ArpPoisoner::Password ( LanComputer *comp, int system )
{

	int index = comp->systems.get ( system )->screenIndex;

	for ( int i = 0; i < 4 && index != -1 && comp->screens.valid ( index ); ++i ) {

		ComputerScreen *screen = comp->screens.get ( index );

		if ( screen->GetOBJECTID () == OID_PASSWORDSCREEN ) return ( (PasswordScreen *) screen )->password;

		if ( screen->GetOBJECTID () == OID_HIGHSECURITYSCREEN ) {
			LList <MenuScreenOption *> &locks = ( (HighSecurityScreen *) screen )->systems;
			for ( size_t j = 0; j < locks.size (); ++j ) {
				int const page = locks.valid (j) ? locks.get (j)->nextpage : -1;
				if ( comp->screens.valid ( page ) && comp->screens.get ( page )->GetOBJECTID () == OID_PASSWORDSCREEN )
					return ( (PasswordScreen *) comp->screens.get ( page ) )->password;
			}
		}

		index = screen->nextpage;

	}

	return NULL;

}

void ArpPoisoner::FindPassword ( LanComputer *comp )
{

	char const *password = Password ( comp, system );
	if ( !password ) {
		SetText ( "password", 0, "No password here" );
		return;
	}

	game->GetWorld ()->GetPlayer ()->GiveOrRemoveCode ( comp->ip, "Unused", password );
	SetText ( "password", 0, ( std::string ( "Password: " ) + password ).c_str () );
	SgPlaySound ( "sounds/runsoftware.wav", true );

}

void ArpPoisoner::Tick ( int n )
{

	if ( state == IDLE || !IsInterfaceVisible () ) return;

	LanComputer *comp = Network ();
	if ( !comp || !comp->systems.valid ( system ) ) {
		Stop ( "Select target system" );
		return;
	}

	bool const guard = LanMonitor::HasArpGuard ( comp );

	if ( state == POISONING ) {

		ticksdone += n;
		SetWidth ( "progress", 0, std::min ( WIDTH, (int) ( WIDTH * ticksdone / TICKSREQUIRED_SPOOFLANSYSTEM ) ) );
		if ( ticksdone < TICKSREQUIRED_SPOOFLANSYSTEM ) return;

		if ( version < comp->systems.get ( system )->security ) {
			Stop ( "Failed" );
			return;
		}
		LanMonitor::Poison ( system, Seconds ( version, guard ) );
		state = OPEN;

	}

	// The time is counted there, it goes on when this program is closed

	if ( LanMonitor::poisoned != system ) {
		Stop ( "Link lost" );
		return;
	}

	int const left = LanMonitor::PoisonSeconds (), all = Seconds ( version, guard );
	char text [64];
	UplinkSnprintf ( text, sizeof ( text ), guard ? "Link open: %d s, ARP Guard" : "Link open: %d s", left );
	SetWidth ( "progress", 0, std::min ( WIDTH, WIDTH * left / all ) );
	SetText ( "progress", 0, text );

	if ( !known && all - left >= ARP_PASSWORDSECONDS ) {
		known = true;
		FindPassword ( comp );
	}

}
