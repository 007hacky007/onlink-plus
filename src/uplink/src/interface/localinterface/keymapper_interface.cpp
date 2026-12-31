#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>

#include <stdio.h>
#include <string.h>

#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/opengl_interface.h"
#include "app/serialise.h"

#include "game/game.h"

#include "options/options.h"

#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/hud_interface.h"
#include "interface/localinterface/keymapper_interface.h"

#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/gateway.h"
#include "world/computer/recordbank.h"
#include "world/scheduler/uplinkevent.h"

#include "mmgr.h"


int KeyMapperInterface::waiting_title = -1;
bool KeyMapperInterface::modifiers [3] = { true, false, false };
int KeyMapperInterface::pageindex = 0;
bool KeyMapperInterface::update = false;
bool KeyMapperInterface::dontThaw = false;
char KeyMapperInterface::waiting_info [64];


KeyMapperInterface::~KeyMapperInterface ()
{
}

void KeyMapperInterface::TitleClick ( EclButton *button )
{

	game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_NONE );

}

// A button can be away again when its last program is gone

static char const *HudName ( char const *action )
{

	EclButton *button = EclGetButton ( action );
	return button ? button->caption : action;

}

void KeyMapperInterface::SetModifier ( EclButton *button )
{

	int index;
	sscanf ( button->name, "%*s %d", &index );

	modifiers [index] = !modifiers [index];

	// Shift alone is not enough

	if ( !modifiers [0] && !modifiers [1] ) {
		modifiers [2] = false;
		modifiers [0] = true;
	}

	update = true;

}

void KeyMapperInterface::SetRemap ( EclButton *button )
{

	int index;
	sscanf ( button->name, "%*s %d", &index );

	char name [32];
	UplinkSnprintf ( name, sizeof ( name ), "keymapper_key %d", index );

	if ( EclGetButton ( name )->caption [0] != '<' ) {

		game->GetInterface ()->GetLocalInterface ()->GetHUD ()->SetFreeze ( true );

		waiting_title = index;
		strncpy ( waiting_info, name, sizeof ( waiting_info ) );

		EclRegisterButton ( screenw - panelwidth, SY(300) - 18 + paneltop - ( pageindex == 0 ? 34 : 51 ), panelwidth / 2 - 3, 15, "Unset", "Unset this binding", "keymapper_unset" );
		EclRegisterButtonCallback ( "keymapper_unset", SetMapping );

		EclRegisterButton ( screenw - panelwidth + panelwidth / 2, SY(300) - 18 + paneltop - ( pageindex == 0 ? 34 : 51 ), panelwidth / 2 - 6, 15, "Cancel", "Cancel the binding", "keymapper_cancel" );
		EclRegisterButtonCallback ( "keymapper_cancel", SetMapping );

		EclRegisterButton ( screenw - panelwidth, SY(300) - 18 + paneltop - ( pageindex == 0 ? 17 : 34 ), panelwidth / 2 - 3, 15, "**SCREENSHOT", "Set to be the screenshot key", "keymapper_setscreenshot" );
		EclRegisterButtonCallback ( "keymapper_setscreenshot", SetMapping );

		EclRegisterButton ( screenw - panelwidth + panelwidth / 2, SY(300) - 18 + paneltop - ( pageindex == 0 ? 17 : 34 ), panelwidth / 2 - 6, 15, "**EXIT", "Set to be the exit key", "keymapper_setexit" );
		EclRegisterButtonCallback ( "keymapper_setexit", SetMapping );

		update = true;

	}

}

void KeyMapperInterface::Create_FunctionInterface ( EclButton *button )
{

	pageindex = 0;

	HUDInterface *hud = game->GetInterface ()->GetLocalInterface ()->GetHUD ();
	if ( hud->IsFrozen () ) hud->SetFreeze ( false );

	RecordBank *recordbank = &game->GetWorld ()->GetPlayer ()->gateways.get (0)->recordbank;

	for ( int i = 0; i < 13; i++ ) {

		char titlename [64];
		char keyname [64];
		UplinkSnprintf ( titlename, sizeof ( titlename ), "keymapper_key_title %d", i );
		UplinkSnprintf ( keyname, sizeof ( keyname ), "keymapper_key %d", i );

		char caption [8];
		UplinkSnprintf ( caption, sizeof ( caption ), "F%d", i );

		char action [64];
		ShortcutRecord *rec = (ShortcutRecord *) recordbank->GetRecordFromName ( caption );

		if ( rec ) {
			UplinkAssert (rec->GetOBJECTID() == OID_SHORTCUTRECORD);
			UplinkSnprintf ( action, sizeof ( action ), "%s", rec->getAction () );
		}
		else strcpy ( action, "Unused" );

		if ( action [0] == 'h' )
			UplinkSnprintf ( action, sizeof ( action ), "Launch HUD: %s", HudName ( action ) );

		else if ( action [0] >= '0' && action [0] <= '9' )
			UplinkSnprintf ( action, sizeof ( action ), "Connect: %s", game->GetWorld ()->GetVLocation ( action )->computer );

		EclButton *title = EclGetButton ( titlename );

		if ( title ) {

			title->SetCaption ( caption );
			EclGetButton ( keyname )->SetCaption ( action );

		}
		else {

			EclRegisterButton ( screenw - panelwidth, paneltop + 30 + i * 20, 95, 15, caption, titlename );
			EclRegisterButtonCallback ( titlename, SetRemap );

			EclRegisterButton ( screenw - panelwidth + 100, paneltop + 30 + i * 20, panelwidth - 107, 15, action, keyname );
			EclRegisterButtonCallbacks ( keyname, text_draw, NULL, NULL, NULL );

		}

	}

	update = true;

}

void KeyMapperInterface::ShowPage ( EclButton *button )
{

	sscanf ( button->name, "%*s %d", &pageindex );

	HUDInterface *hud = game->GetInterface ()->GetLocalInterface ()->GetHUD ();
	if ( hud->IsFrozen () && !dontThaw ) hud->SetFreeze ( false );

	RecordBank *recordbank = &game->GetWorld ()->GetPlayer ()->gateways.get (0)->recordbank;

	int offset = 0;
	if ( pageindex == 2 ) offset = 13;

	for ( int i = 0; i < 13; i++ ) {

		char key [32];
		key [0] = '\0';
		if ( modifiers [0] ) strcat ( key, "Ctrl+" );
		if ( modifiers [1] ) strcat ( key, "Alt+" );
		if ( modifiers [2] ) strcat ( key, "Shift+" );

		char letter [4];
		sprintf ( letter, "%c", i + 'A' + offset );
		strcat ( key, letter );

		char titlename [64];
		char keyname [64];
		char action [64];
		ShortcutRecord *grec = (ShortcutRecord *) recordbank->GetRecordFromName ( key );

		if ( grec ) {
			UplinkAssert (grec->GetOBJECTID() == OID_SHORTCUTRECORD);
			UplinkSnprintf ( action, sizeof ( action ), "%s", grec->getAction () );
		}
		else strcpy ( action, "Unused" );

		UplinkSnprintf ( titlename, sizeof ( titlename ), "keymapper_key_title %d", i );
		UplinkSnprintf ( keyname, sizeof ( keyname ), "keymapper_key %d", i );

		if ( action [0] == 'h' )
			UplinkSnprintf ( action, sizeof ( action ), "Launch HUD: %s", HudName ( action ) );

		else if ( action [0] >= '0' && action [0] <= '9' )
			UplinkSnprintf ( action, sizeof ( action ), "Connect: %s", game->GetWorld ()->GetVLocation ( action )->computer );

		EclButton *title = EclGetButton ( titlename );

		if ( title ) {

			title->SetCaption ( key );
			EclGetButton ( keyname )->SetCaption ( action );

		}
		else {

			EclRegisterButton ( screenw - panelwidth, paneltop + 30 + i * 20, 95, 15, key, titlename );
			EclRegisterButtonCallback ( titlename, SetRemap );

			EclRegisterButton ( screenw - panelwidth + 100, paneltop + 30 + i * 20, panelwidth - 187, 15, action, keyname );
			EclRegisterButtonCallbacks ( keyname, text_draw, NULL, NULL, NULL );

		}

	}

	update = true;
	dontThaw = false;

}

void KeyMapperInterface::SetMapping ( char const *action )
{

	char key [32];

	if ( pageindex == 0 )
		UplinkSnprintf ( key, sizeof ( key ), "F%d", waiting_title );

	else {

		key [0] = '\0';
		if ( modifiers [0] ) strcat ( key, "Ctrl+" );
		if ( modifiers [1] ) strcat ( key, "Alt+" );
		if ( modifiers [2] ) strcat ( key, "Shift+" );

		char letter [4];
		sprintf ( letter, "%c", ( pageindex == 1 ? 'A' : 'N' ) + waiting_title );
		strcat ( key, letter );

	}

	ShortcutRecord *rec = (ShortcutRecord *) game->GetWorld ()->GetPlayer ()->gateways.get (0)->recordbank.GetRecordFromName ( key );

	if ( rec ) {

		if ( strcmp ( "Unused", action ) == 0 )
			game->GetWorld ()->GetPlayer ()->gateways.get (0)->recordbank.RemoveRecord ( key );
		else
			rec->setAction ( action );

	}
	else if ( strcmp ( "Unused", action ) != 0 )
		game->GetWorld ()->GetPlayer ()->gateways.get (0)->recordbank.AddRecordSorted ( new ShortcutRecord ( key, action ) );

	game->GetInterface ()->GetLocalInterface ()->GetHUD ()->SetFreeze ( false );

	char caption [64];

	if ( action [0] == 'h' )
		UplinkSnprintf ( caption, sizeof ( caption ), "Launch HUD: %s", HudName ( action ) );

	else if ( action [0] >= '0' && action [0] <= '9' )
		UplinkSnprintf ( caption, sizeof ( caption ), "Connect: %s", game->GetWorld ()->GetVLocation ( action )->computer );

	else
		UplinkSnprintf ( caption, sizeof ( caption ), "%s", action );

	EclRegisterCaptionChange ( waiting_info, caption );

	EclRemoveButton ( "keymapper_unset" );
	EclRemoveButton ( "keymapper_cancel" );
	EclRemoveButton ( "keymapper_setscreenshot" );
	EclRemoveButton ( "keymapper_setexit" );

}

void KeyMapperInterface::SetMapping ( EclButton *button )
{

	if ( strcmp ( button->name, "keymapper_unset" ) == 0 )
		SetMapping ( "Unused" );

	else if ( strcmp ( button->name, "keymapper_cancel" ) == 0 ) {

		game->GetInterface ()->GetLocalInterface ()->GetHUD ()->SetFreeze ( false );

		EclRemoveButton ( "keymapper_unset" );
		EclRemoveButton ( "keymapper_cancel" );
		EclRemoveButton ( "keymapper_setscreenshot" );
		EclRemoveButton ( "keymapper_setexit" );

	}
	else
		SetMapping ( button->caption );

}

void KeyMapperInterface::Create ()
{

	if ( !IsVisible () ) {

		LocalInterfaceScreen::Create ();

		EclRegisterButton ( screenw - panelwidth, paneltop + 3, panelwidth - 7, 15, "Keyboard Mapper", "Remove the key mapper screen", "keymapper_title" );
		EclRegisterButtonCallback ( "keymapper_title", TitleClick );

		EclRegisterButton ( screenw - panelwidth, paneltop + 300, panelwidth - 7, 200,
							"You may use this interface to map the keys on your system to specific hooks. "
							"Click a function to map the key to a program, HUD application, or remote connection.\n\n"
							"Remote connection shortcuts will use your saved connection path.", "keymapper_text" );
		EclRegisterButtonCallbacks ( "keymapper_text", text_draw, NULL, NULL, NULL );

		Create_FunctionInterface ( NULL );

		EclRegisterButton ( screenw - panelwidth - 1, SY(300) - 18 + paneltop, panelwidth / 3 - 5, 15, "F1-F12", "Show function key mappings", "keymapper_functions" );
		EclRegisterButtonCallback ( "keymapper_functions", Create_FunctionInterface );

		EclRegisterButton ( screenw - panelwidth + panelwidth / 3 - 1, SY(300) - 18 + paneltop, panelwidth / 3 - 5, 15, "A-M", "Show A - M mappings", "keymapper_page 1" );
		EclRegisterButtonCallback ( "keymapper_page 1", ShowPage );

		EclRegisterButton ( screenw - panelwidth + panelwidth / 3 * 2 - 1, SY(300) - 18 + paneltop, panelwidth / 3 - 5, 15, "N-Z", "Show N - Z mappings", "keymapper_page 2" );
		EclRegisterButtonCallback ( "keymapper_page 2", ShowPage );

	}

}

void KeyMapperInterface::Remove ()
{

	if ( IsVisible () ) {

		HUDInterface *hud = game->GetInterface ()->GetLocalInterface ()->GetHUD ();
		if ( hud->IsFrozen () ) hud->SetFreeze ( false );

		LocalInterfaceScreen::Remove ();

		EclRemoveButton ( "keymapper_title" );
		EclRemoveButton ( "keymapper_text" );
		EclRemoveButton ( "keymapper_functions" );
		EclRemoveButton ( "keymapper_page 1" );
		EclRemoveButton ( "keymapper_page 2" );
		EclRemoveButton ( "keymapper_mod 0" );
		EclRemoveButton ( "keymapper_mod 1" );
		EclRemoveButton ( "keymapper_mod 2" );

		EclRemoveButton ( "keymapper_unset" );
		EclRemoveButton ( "keymapper_cancel" );
		EclRemoveButton ( "keymapper_setscreenshot" );
		EclRemoveButton ( "keymapper_setexit" );

		for ( int i = 0; i < 13; i++ ) {

			char titlename [64];
			char keyname [64];
			UplinkSnprintf ( titlename, sizeof ( titlename ), "keymapper_key_title %d", i );
			UplinkSnprintf ( keyname, sizeof ( keyname ), "keymapper_key %d", i );

			EclRemoveButton ( titlename );
			EclRemoveButton ( keyname );

		}

	}

}

void KeyMapperInterface::Update ()
{

	if ( update ) {

		if ( EclGetButton ( "keymapper_mod 0" ) && pageindex == 0 ) {

			EclRemoveButton ( "keymapper_mod 0" );
			EclRemoveButton ( "keymapper_mod 1" );
			EclRemoveButton ( "keymapper_mod 2" );

		}
		else if ( !EclGetButton ( "keymapper_mod 0" ) && pageindex != 0 ) {

			char ctrl [8];
			if ( modifiers [0] ) strcpy ( ctrl, "!CTRL!" );
			else strcpy ( ctrl, "Ctrl" );
			char alt [8];
			if ( modifiers [1] ) strcpy ( alt, "!ALT!" );
			else strcpy ( alt, "Alt" );
			char shift [8];
			if ( modifiers [2] ) strcpy ( shift, "!SHIFT!" );
			else strcpy ( shift, "Shift" );

			EclRegisterButton ( screenw - panelwidth - 1, SY(300) - 35 + paneltop, panelwidth / 3 - 5, 15, ctrl, "Use Ctrl Key", "keymapper_mod 0" );
			EclRegisterButtonCallback ( "keymapper_mod 0", SetModifier );

			EclRegisterButton ( screenw - panelwidth + panelwidth / 3 - 1, SY(300) - 35 + paneltop, panelwidth / 3 - 5, 15, alt, "Use Alt Key", "keymapper_mod 1" );
			EclRegisterButtonCallback ( "keymapper_mod 1", SetModifier );

			EclRegisterButton ( screenw - panelwidth + panelwidth / 3 * 2 - 1, SY(300) - 35 + paneltop, panelwidth / 3 - 5, 15, shift, "Use Shift Key", "keymapper_mod 2" );
			EclRegisterButtonCallback ( "keymapper_mod 2", SetModifier );

		}
		else if ( EclGetButton ( "keymapper_mod 0" ) ) {

			char ctrl [8];
			if ( modifiers [0] ) strcpy ( ctrl, "!CTRL!" );
			else strcpy ( ctrl, "Ctrl" );
			char alt [8];
			if ( modifiers [1] ) strcpy ( alt, "!ALT!" );
			else strcpy ( alt, "Alt" );
			char shift [8];
			if ( modifiers [2] ) strcpy ( shift, "!SHIFT!" );
			else strcpy ( shift, "Shift" );

			EclRegisterCaptionChange ( "keymapper_mod 0", ctrl );
			EclRegisterCaptionChange ( "keymapper_mod 1", alt );
			EclRegisterCaptionChange ( "keymapper_mod 2", shift );

			dontThaw = true;

			char name [32];
			UplinkSnprintf ( name, sizeof ( name ), "keymapper_page %i", pageindex );
			ShowPage ( EclGetButton ( name ) );

		}

	}

	update = false;

}

bool KeyMapperInterface::IsVisible () const
{

	return ( EclGetButton ( "keymapper_title" ) != NULL );

}

int KeyMapperInterface::ScreenID () const
{

	return SCREEN_KEYMAPPER;

}
