
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/opengl_interface.h"

#include "game/game.h"

#include "options/options.h"
#include "app/miscutils.h"

#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/gateway.h"
#include "world/computer/recordbank.h"
#include "world/computer/computerscreen/vsecscreen.h"
#include "world/generator/puzzle.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/vsecscreen_interface.h"

#include "mmgr.h"


static char const *statusMap [] = { "vdpin/off.png", "vdpin/on.png", "vdpin/lock.png" };
static char lName [7] = "light";				// The sixth character is the number of the light

unsigned char VsecScreenInterface::LightsStats [16];
unsigned char VsecScreenInterface::LockLights [16] = { 2, 0, 0, 2,
													   0, 2, 2, 0,
													   0, 2, 2, 0,
													   2, 0, 0, 2 };
int VsecScreenInterface::HackDiff;
int VsecScreenInterface::type = 1;
int VsecScreenInterface::puzzle;
int VsecScreenInterface::attempts;
int VsecScreenInterface::codeAttempt;
bool VsecScreenInterface::Hacked;
bool VsecScreenInterface::IsReverseLocked;
bool VsecScreenInterface::IsSemiLocked;
bool VsecScreenInterface::AllowedLock;
bool VsecScreenInterface::GridLocked;
bool VsecScreenInterface::Enabled;


VsecScreenInterface::VsecScreenInterface ()
{

	codeAttempt = 0;
	attempts = 0;
	AllowedLock = false;
	GridLocked = false;
	IsSemiLocked = false;
	IsReverseLocked = false;
	Enabled = true;

}

VsecScreenInterface::~VsecScreenInterface ()
{

}

void VsecScreenInterface::MiniTitleDraw ( EclButton *button, bool highlighted, bool clicked )
{

	SetColour ( "TitleText" );
	GciDrawText ( button->x + 10, button->y + 10, button->caption, HELVETICA_18 );

}

void VsecScreenInterface::ProceedClick ( EclButton *button )
{

	RemoteInterfaceScreen *ris = game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
	UplinkAssert (ris);

	if ( GridLocked && AllowedLock ) {

		attempts = 0;
		VsecScreen *cs = ((VsecScreenInterface *) ris)->GetComputerScreen ();

		game->GetInterface ()->GetRemoteInterface ()->SetSecurity ( "Admin", 1 );

		if ( cs->nextpage != -1 )
			game->GetInterface ()->GetRemoteInterface ()->RunScreen ( cs->nextpage );

	}

}

void VsecScreenInterface::Reset ()
{

	VSEC::setGrid ( LightsStats, puzzle );
	attempts = 0;

	for ( int i = 0; i < 16; ++i ) {

		lName [5] = i;
		if ( Hacked ) button_assignbitmap ( lName, statusMap [LightsStats [i]] );

	}

}

void VsecScreenInterface::Seal ()
{

	for ( int i = 0; i < 16; ++i ) {

		lName [5] = i;
		LightsStats [i] = LockLights [i];
		if ( Hacked ) button_assignbitmap ( lName, statusMap [LightsStats [i]] );

	}

	GridLocked = true;
	button_assignbitmap ( "vsec_status", "vdpin/sealed.png" );

	// The computer remembers it for ten minutes

	Computer *comp = game->GetWorld ()->GetPlayer ()->GetRemoteHost ()->GetComputer ();
	comp->RunTSR ( 4 );
	comp->LoadTSR ();
	comp->SetLockdown ( 10, 0, 0 );

}

void VsecScreenInterface::SetEnabled ( bool newenabled )
{

	Enabled = newenabled;
	if ( Enabled && IsVisible () ) UpdateGrid ();				// Instead of the flicker

}

void VsecScreenInterface::Flicker ()
{

	for ( int i = 0; i < 16; ++i ) {

		lName [5] = i;
		button_assignbitmap ( lName, statusMap [rand () % 2] );

	}

}

void VsecScreenInterface::Open ()
{

	if ( GridLocked ) return;

	memset ( LightsStats, 0, sizeof ( LightsStats ) );
	UpdateGrid ();

}

void VsecScreenInterface::UpdateGrid ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	UplinkAssert (player);

	if ( GridLocked ) return;

	int total = 0;

	for ( int i = 0; i < 16; ++i ) {

		lName [5] = i;
		total += LightsStats [i];
		if ( Hacked ) button_assignbitmap ( lName, statusMap [LightsStats [i]] );

	}

	if ( total == 0 ) {

		AllowedLock = true;
		GridLocked = true;
		button_assignbitmap ( "vsec_status", "vdpin/disarmed.png" );

	}
	else if ( attempts > VSEC::getNumClicks ( HackDiff, type ) ) {

		// Too many clicks. The third time it seals itself

		EclButton *b = EclGetButton ( "vsecscreen_attempt_count" );
		UplinkAssert (b);

		++codeAttempt;

		if ( codeAttempt >= 3 ) {

			b->SetCaption ( "" );
			Seal ();

		}
		else {

			char caption [64];
			UplinkSnprintf ( caption, sizeof ( caption ), "%d attempts left", 3 - codeAttempt );
			b->SetCaption ( caption );
			Reset ();

		}

	}

}

void VsecScreenInterface::LightClick ( int index )
{

	Player *player = game->GetWorld ()->GetPlayer ();
	UplinkAssert (player);

	// Version 2 only takes clicks on lights that are on, in version 3 they cost more


	if ( !IsSemiLocked || LightsStats [index] == 1 ) {

		++attempts;
		if ( IsReverseLocked && LightsStats [index] ) attempts *= 32;

		VSEC::clickTile ( LightsStats, index );

	}

}

void VsecScreenInterface::LightClick ( EclButton *button )
{

	if ( GridLocked || !Enabled ) return;

	for ( int i = 0; i < 16; ++i ) {

		lName [5] = i;

		if ( strcmp ( button->name, lName ) == 0 ) {
			LightClick ( i );
			break;
		}

	}

	UpdateGrid ();

}

void VsecScreenInterface::Create ( ComputerScreen *newcs )
{

	UplinkAssert (newcs);
	cs = newcs;

	if ( !IsVisible () ) {

		Player *player = game->GetWorld ()->GetPlayer ();
		UplinkAssert (player);

		Hacked = player->GetGateway ( GATEWAYSTATUS_SOFTWARE )->SYSActive ( SYSUPGRADE_VDPINVIEW );

		Computer *comp = player->GetRemoteHost ()->GetComputer ();
		char const *status = "vdpin/armed.png";

		if ( comp->iTSR & 4 ) {

			for ( int i = 0; i < 16; ++i )
				LightsStats [i] = LockLights [i];

			GridLocked = true;
			status = "vdpin/sealed.png";

		}

		// The puzzle belongs to the computer

		comp->Generate ();
		LogInRecord *rec = (LogInRecord *) comp->recordbank.GetRecordFromName ( "vsec" );
		sscanf ( rec->getPassword (), "%d", &puzzle );

		// In a world from before it can need more clicks than there are now

		VsecScreen *vs = GetComputerScreen ();

		if ( vs->type == 1 && !VSEC::solvePattern ( puzzle, 1, vs->difficulty ) ) {
			VSEC::generateRecord ( comp );
			sscanf ( rec->getPassword (), "%d", &puzzle );
		}

		VSEC::setGrid ( LightsStats, puzzle );

		HackDiff = vs->difficulty;
		type = vs->type;

		if ( type == 3 ) IsReverseLocked = true;
		else if ( type == 2 ) IsSemiLocked = true;

		// Somebody who sees the lights is traced

		if ( Hacked && comp->security.IsRunning_Monitor () ) {

			player->GetConnection ()->BeginTrace ();
			comp->SetGenerateSecurity ( true );

		}

		EclRegisterButton ( 80, 60, 350, 25, GetComputerScreen ()->maintitle, "", "vsecscreen_maintitle" );
		EclRegisterButtonCallbacks ( "vsecscreen_maintitle", DrawMainTitle, NULL, NULL, NULL );
		EclRegisterButton ( 80, 80, 350, 20, GetComputerScreen ()->subtitle, "", "vsecscreen_subtitle" );
		EclRegisterButtonCallbacks ( "vsecscreen_subtitle", DrawSubTitle, NULL, NULL, NULL );

		EclRegisterButton ( 116, 510, 150, 15, "", "", "vsecscreen_attempt_count" );
		EclRegisterButtonCallbacks ( "vsecscreen_attempt_count", text_draw, NULL, NULL, NULL );

		EclRegisterButton ( 380, 510, 80, 15, "Proceed", "Click here when done", "vsecscreen_proceed" );
		button_assignbitmaps ( "vsecscreen_proceed", "proceed.png", "proceed_h.png", "proceed_c.png" );
		EclRegisterButtonCallback ( "vsecscreen_proceed", ProceedClick );

		if ( type == 1 ) EclRegisterButton ( 370, 135, 80, 20, "v1.0", "", "vsecscreen_version" );
		if ( type == 2 ) EclRegisterButton ( 370, 135, 80, 20, "v2.0", "", "vsecscreen_version" );
		if ( type == 3 ) EclRegisterButton ( 370, 135, 80, 20, "v3.0", "", "vsecscreen_version" );
		EclRegisterButtonCallbacks ( "vsecscreen_version", MiniTitleDraw, NULL, NULL, NULL );

		int i = 0;
		for ( int x = 0; x < 4; ++x ) {
			for ( int y = 0; y < 4; ++y ) {
				lName [5] = i;
				char number [2] = "0";
				number [0] = i < 10 ? '0' + i : 'A' + i - 10;

				EclRegisterImageButton ( 116 + x * 80, 173 + y * 80, 70, 70, number, "", lName );
				if ( Hacked ) button_assignbitmap ( lName, statusMap [LightsStats [i]] );
				EclRegisterButtonCallback ( lName, LightClick );
				++i;
			}
		}

		EclRegisterButton ( 100, 156, 344, 344, "", "", "KyuuLightsPanel" );
		button_assignbitmap ( "KyuuLightsPanel", "vdpin/vsecback.png" );
		EclButtonSendToBack ( "KyuuLightsPanel" );

		EclRegisterButton ( 181, 130, 182, 24, "", "", "vsec_status" );
		button_assignbitmap ( "vsec_status", status );

		UpdateGrid ();

	}

}

void VsecScreenInterface::Remove ()
{

	if ( IsVisible () ) {

		EclRemoveButton ( "vsecscreen_maintitle" );
		EclRemoveButton ( "vsecscreen_subtitle" );
		EclRemoveButton ( "vsecscreen_version" );
		EclRemoveButton ( "vsecscreen_attempt_count" );
		EclRemoveButton ( "vsecscreen_bypass" );
		EclRemoveButton ( "vsecscreen_proceed" );
		EclRemoveButton ( "KyuuLightsPanel" );
		EclRemoveButton ( "vsec_status" );

		for ( int i = 0; i < 16; ++i ) {

			lName [5] = i;
			EclRemoveButton ( lName );

		}

	}

}

bool VsecScreenInterface::IsVisible ()
{

	return ( EclGetButton ( "vsecscreen_maintitle" ) != NULL );

}

bool VsecScreenInterface::ReturnKeyPressed ()
{

	ProceedClick ( NULL );
	return true;

}

VsecScreen *VsecScreenInterface::GetComputerScreen ()
{

	UplinkAssert (cs);
	return (VsecScreen *) cs;

}

int VsecScreenInterface::ScreenID () const
{

	return SCREEN_VSECSCREEN;

}
