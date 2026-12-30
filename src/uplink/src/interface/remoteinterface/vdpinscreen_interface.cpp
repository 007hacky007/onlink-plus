
#include <stdio.h>
#include <string.h>

#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/opengl_interface.h"

#include "game/game.h"

#include "options/options.h"

#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/gateway.h"
#include "world/computer/recordbank.h"
#include "world/computer/computerscreen/vdpinscreen.h"
#include "world/generator/puzzle.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/vdpinscreen_interface.h"

#include "mmgr.h"


unsigned char VdpinScreenInterface::LightsStats [25];
int VdpinScreenInterface::HackDiff;
bool VdpinScreenInterface::Hacked;
bool VdpinScreenInterface::Enabled;
bool VdpinScreenInterface::GridLocked;


VdpinScreenInterface::VdpinScreenInterface ()
{

	Hacked = false;
	GridLocked = false;
	Enabled = true;
	memset ( LightsStats, 0, sizeof ( LightsStats ) );

}

VdpinScreenInterface::~VdpinScreenInterface ()
{

}

void VdpinScreenInterface::StartForce ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	UplinkAssert (player);

	for ( int i = 0; i < 25; ++i ) {

		if ( HackDiff >= 500 )
			LightsStats [i] = rand () % 4;

		else if ( HackDiff >= 250 )
			LightsStats [i] = rand () % 3;

		else
			LightsStats [i] = rand () % 2;

	}

}

void VdpinScreenInterface::Force ()
{

	memset ( LightsStats, 0, sizeof ( LightsStats ) );
	UpdateGrid ();

}

void VdpinScreenInterface::ProceedClick ( EclButton *button )
{

	RemoteInterfaceScreen *ris = game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
	UplinkAssert (ris);

	if ( GridLocked ) {

		VdpinScreen *cs = ((VdpinScreenInterface *) ris)->GetComputerScreen ();
		UplinkAssert (cs);

		game->GetInterface ()->GetRemoteInterface ()->SetSecurity ( "Admin", 1 );

		if ( cs->nextpage != -1 )
			game->GetInterface ()->GetRemoteInterface ()->RunScreen ( cs->nextpage );

	}

}

void VdpinScreenInterface::UpdateGrid ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	UplinkAssert (player);

	int total = 0;
	char name [7];
	name [6] = 0;
	memcpy ( name, "light", 5 );

	for ( int i = 0; i < 25; ++i ) {

		name [5] = i;
		total += LightsStats [i];

		if ( Hacked ) {

			if ( LightsStats [i] == 1 )
				button_assignbitmaps ( name, "vdpin/light2.png", "vdpin/light2_h.png", "vdpin/light2_c.png" );

			else if ( LightsStats [i] == 2 )
				button_assignbitmaps ( name, "vdpin/light3.png", "vdpin/light3_h.png", "vdpin/light3_c.png" );

			else if ( LightsStats [i] == 3 )
				button_assignbitmaps ( name, "vdpin/light4.png", "vdpin/light4_h.png", "vdpin/light4_c.png" );

			else
				button_assignbitmaps ( name, "vdpin/light1.png", "vdpin/light1_h.png", "vdpin/light1_c.png" );

		}

	}

	if ( total == 0 ) {

		// All lights are out

		GridLocked = true;
		EclRemoveButton ( "vdpin_status" );
		EclRegisterButton ( 310, 510, 75, 15, "", "", "vdpin_status" );
		button_assignbitmaps ( "vdpin_status", "vdpin/lightpass_off.png", "vdpin/lightpass_off.png", "vdpin/lightpass_off.png" );

	}

}

void VdpinScreenInterface::LightClick ( EclButton *button )
{

	if ( GridLocked || !Enabled ) return;

	Player *player = game->GetWorld ()->GetPlayer ();
	UplinkAssert (player);
	RemoteInterfaceScreen *ris = game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
	UplinkAssert (ris);

	char name [7];
	name [6] = 0;
	memcpy ( name, "light", 5 );

	for ( int i = 0; i < 25; ++i ) {

		name [5] = i;

		if ( strcmp ( button->name, name ) == 0 ) {
			VDPIN::clickTile ( LightsStats, i, HackDiff );
			break;
		}

	}

	UpdateGrid ();

}

void VdpinScreenInterface::Create ( ComputerScreen *newcs )
{

	Player *player = game->GetWorld ()->GetPlayer ();
	UplinkAssert (player);
	UplinkAssert (newcs);
	cs = newcs;

	if ( !IsVisible () ) {

		// The code belongs to the computer

		Computer *comp = player->GetRemoteHost ()->GetComputer ();
		comp->Generate ();

		LogInRecord *rec = (LogInRecord *) comp->recordbank.GetRecordFromName ( "vdpin" );
		VDPIN::setGrid ( LightsStats, rec->getPassword (), rec->getSecurity () );
		HackDiff = rec->getSecurity ();

		// Somebody who sees the lights is traced

		Hacked = player->GetGateway ( GATEWAYSTATUS_SOFTWARE )->SYSActive ( SYSUPGRADE_VDPINVIEW );

		if ( Hacked && comp->security.IsRunning_Monitor () ) {

			player->GetConnection ()->BeginTrace ();
			comp->SetGenerateSecurity ( true );

		}

		EclRegisterButton ( 80, 60, 350, 25, GetComputerScreen ()->maintitle, "", "VdpinScreen_maintitle" );
		EclRegisterButtonCallbacks ( "VdpinScreen_maintitle", DrawMainTitle, NULL, NULL, NULL );
		EclRegisterButton ( 80, 80, 350, 20, GetComputerScreen ()->subtitle, "", "VdpinScreen_subtitle" );
		EclRegisterButtonCallbacks ( "VdpinScreen_subtitle", DrawSubTitle, NULL, NULL, NULL );

		EclRegisterButton ( 200, 510, 150, 15, "", "", "vdpinscreen_attempt_count" );
		EclRegisterButtonCallbacks ( "vdpinscreen_attempt_count", text_draw, NULL, NULL, NULL );

		EclRegisterButton ( 408, 510, 80, 15, "Proceed", "Click here when done", "VdpinScreen_proceed" );
		button_assignbitmaps ( "VdpinScreen_proceed", "proceed.png", "proceed_h.png", "proceed_c.png" );
		EclRegisterButtonCallback ( "VdpinScreen_proceed", ProceedClick );

		// The letters leave out the Q

		char name [7];
	name [6] = 0;
	memcpy ( name, "light", 5 );

		int i = 0;
		for ( int x = 0; x < 5; ++x ) {
			for ( int y = 0; y < 5; ++y ) {
				name [5] = i;
				char letter [2];
				letter [1] = 0;
				letter [0] = 'A' + i;
				if ( (unsigned char) letter [0] >= 'Q' ) ++letter [0];

				EclRegisterImageButton ( 200 + x * 60, 200 + y * 60, 50, 50, letter, "", name );

				if ( Hacked ) {

					if ( LightsStats [i] == 1 )
						button_assignbitmaps ( name, "vdpin/light2.png", "vdpin/light2_h.png", "vdpin/light2_c.png" );

					else if ( LightsStats [i] == 2 )
						button_assignbitmaps ( name, "vdpin/light3.png", "vdpin/light3_h.png", "vdpin/light3_c.png" );

					else if ( LightsStats [i] == 3 )
						button_assignbitmaps ( name, "vdpin/light4.png", "vdpin/light4_h.png", "vdpin/light4_c.png" );

					else
						button_assignbitmaps ( name, "vdpin/light1.png", "vdpin/light1_h.png", "vdpin/light1_c.png" );

				}
				EclRegisterButtonCallback ( name, LightClick );
				++i;
			}
		}

		EclRegisterButton ( 190, 190, 310, 310, "", "", "IceLightsPanel" );
		button_assignbitmaps ( "IceLightsPanel", "vdpin/lightback.png", "vdpin/lightback.png", "vdpin/lightback.png" );
		EclButtonSendToBack ( "IceLightsPanel" );

		EclRegisterButton ( 310, 510, 75, 15, "", "", "vdpin_status" );
		button_assignbitmaps ( "vdpin_status", "vdpin/lightpass_on.png", "vdpin/lightpass_on.png", "vdpin/lightpass_on.png" );

	}

}

void VdpinScreenInterface::Remove ()
{

	if ( IsVisible () ) {

		EclRemoveButton ( "VdpinScreen_maintitle" );
		EclRemoveButton ( "VdpinScreen_subtitle" );
		EclRemoveButton ( "vdpinscreen_attempt_count" );
		EclRemoveButton ( "VdpinScreen_bypass" );
		EclRemoveButton ( "VdpinScreen_proceed" );
		EclRemoveButton ( "IceLightsPanel" );
		EclRemoveButton ( "vdpin_status" );

		char name [7];
	name [6] = 0;
	memcpy ( name, "light", 5 );

		for ( int i = 0; i < 25; ++i ) {

			name [5] = i;
			EclRemoveButton ( name );

		}

	}

}

void VdpinScreenInterface::Update ()
{

	// The program that shows the lights may start later

	if ( !Hacked ) {

		Player *player = game->GetWorld ()->GetPlayer ();
		UplinkAssert (player);

		if ( player->GetGateway ( GATEWAYSTATUS_SOFTWARE )->SYSActive ( SYSUPGRADE_VDPINVIEW ) ) {

			Computer *comp = player->GetRemoteHost ()->GetComputer ();
			Hacked = true;

			if ( !player->GetConnection ()->TraceInProgress () && comp->security.IsRunning_Monitor () ) {

				player->GetConnection ()->BeginTrace ();
				comp->SetGenerateSecurity ( true );

			}

			UpdateGrid ();

		}

	}

}

bool VdpinScreenInterface::IsVisible ()
{

	return ( EclGetButton ( "VdpinScreen_maintitle" ) != NULL );

}

void VdpinScreenInterface::Enable ()
{

	Enabled = true;

}

void VdpinScreenInterface::Disable ()
{

	Enabled = false;

}

VdpinScreen *VdpinScreenInterface::GetComputerScreen ()
{

	UplinkAssert (cs);
	return (VdpinScreen *) cs;

}

int VdpinScreenInterface::ScreenID () const
{

	return SCREEN_VDPINSCREEN;

}
