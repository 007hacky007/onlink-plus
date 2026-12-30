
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
#include "world/connection.h"
#include "world/person.h"
#include "world/player.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/computerscreen/retinascreen.h"
#include "world/generator/retina.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/retinascreen_interface.h"
#include "interface/taskmanager/retinaprinter.h"

#include "mmgr.h"

static int const WIDTH = RetinaScreenInterface::STRIP_WIDTH;
static int const ROW = 13;
static int const BUTTONWIDTH = 40;


RetinaPrinter::RetinaPrinter () : WindowTask ( "retinaprinter", "Retina Printer", WIDTH )
{

	progress = 0;
	required = 0;
	slices = 0;

}

void RetinaPrinter::CreateParts ()
{

	int y = ROW;

	AddPart ( "sample", 0, 0, y, WIDTH, ROW + 2, "", "Whose eye it prints" );
	EclRegisterButtonCallbacks ( PartName ( "sample" ).c_str (), PanelDraw, NULL, NULL, NULL );
	y += ROW + 2;

	AddPart ( "image", 0, 0, y, WIDTH, RetinaScreenInterface::STRIP_HEIGHT, "", "The part of the eye that is printed already" );
	EclRegisterButtonCallbacks ( PartName ( "image" ).c_str (), ImageDraw, NULL, NULL, NULL );
	y += RetinaScreenInterface::STRIP_HEIGHT;

	AddPart ( "border", 0, 0, y, WIDTH - BUTTONWIDTH, 15, "", "" );
	EclRegisterButtonCallbacks ( PartName ( "border" ).c_str (), BorderDraw, NULL, NULL, NULL );
	AddPart ( "progress", 0, 0, y + 1, 0, 13, "Select a retina sample", "Shows the progress of the print" );
	EclRegisterButtonCallbacks ( PartName ( "progress" ).c_str (), ProgressDraw, NULL, NULL, NULL );
	AddPart ( "print", 0, WIDTH - BUTTONWIDTH, y, BUTTONWIDTH, 15, "Print", "Print the sample on the scanner that you see" );
	EclRegisterButtonCallback ( PartName ( "print" ).c_str (), PrintClick );

	SetText ( "sample", 0, person.empty () ? "No sample" : person.c_str () );

}

void RetinaPrinter::ImageDraw ( EclButton *button, bool highlighted, bool clicked )
{

	RetinaScreenInterface::DrawScan ( button, ((RetinaPrinter *) FromButton ( button ))->slices );

}

void RetinaPrinter::PrintClick ( EclButton *button )
{

	((RetinaPrinter *) FromButton ( button ))->Start ();

}

RetinaScreenInterface *RetinaPrinter::Scanner () const
{

	RemoteInterfaceScreen *screen = game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
	return screen && screen->ScreenID () == SCREEN_RETINASCREEN ? (RetinaScreenInterface *) screen : NULL;

}

void RetinaPrinter::ShowSlices ( int newslices )
{

	if ( newslices == slices ) return;
	slices = newslices;
	EclDirtyButton ( PartName ( "image" ).c_str () );

}

void RetinaPrinter::LoadSample ( Person const *newperson )
{

	person = newperson->name;
	ShowSlices ( 0 );

	char filename [64];
	UplinkSnprintf ( filename, sizeof ( filename ), "records/retina%d.png", newperson->eyeindex );
	std::string const image = PartName ( "image" );
	button_assignbitmap ( image.c_str (), filename );
	EclRegisterButtonCallbacks ( image.c_str (), ImageDraw, NULL, NULL, NULL );

	SetText ( "sample", 0, person.c_str () );
	SetWidth ( "progress", 0, 0 );
	SetText ( "progress", 0, "Select a scanner" );

}

void RetinaPrinter::SetTarget ( UplinkObject *uo, char const *uos, int uoi )
{

	if ( !uo || !ip.empty () ) return;

	if ( uo->GetOBJECTID () == OID_DATABANK ) {

		DataBank *bank = (DataBank *) uo;
		Data *data = bank->get ( uoi );
		Person *found = Retina::IsSample ( data ) ? game->GetWorld ()->GetPerson ( data->contents ) : NULL;

		if ( !found )										SetText ( "progress", 0, "Not a retina sample" );
		else if ( data->encrypted || data->compressed )		SetText ( "progress", 0, "Cannot read this file" );
		else												LoadSample ( found );

	}
	else if ( uo->GetOBJECTID () == OID_RETINASCREEN ) {

		EclButton *button = EclGetButton ( uos );
		UplinkAssert (button);
		MoveTo ( button->x, button->y + button->height + 80, 1000 );		// Below the text of the scanner
		Start ();

	}

}

void RetinaPrinter::Start ()
{

	if ( !ip.empty () ) return;

	Person *found = person.empty () ? NULL : game->GetWorld ()->GetPerson ( person.c_str () );
	RetinaScreenInterface *scanner = Scanner ();
	if ( !found || !scanner ) {
		SetText ( "progress", 0, found ? "Select a scanner" : "Select a retina sample" );
		return;
	}

	ip = scanner->GetComputerScreen ()->GetComputer ()->ip;
	progress = 0;
	required = (int) ( TICKSREQUIRED_PRINTRETINA / Retina::Speed ( version ) + 0.5f );
	if ( version >= 2.0f && game->GetWorld ()->plotgenerator.retina.HasPrint ( found ) ) progress = required;	// Printed some days ago

	SetText ( "progress", 0, "Printing..." );

}

void RetinaPrinter::Finish ()
{

	RetinaScreenInterface *scanner = Scanner ();
	UplinkAssert (scanner);
	Retina &retina = game->GetWorld ()->plotgenerator.retina;
	Person *printed = game->GetWorld ()->GetPerson ( person.c_str () );
	ip = "";

	if ( version >= 2.0f && printed && !retina.HasPrint ( printed ) ) retina.KeepPrint ( printed );

	if ( printed && printed == retina.OnDuty () ) {
		SetText ( "progress", 0, "Finished." );
		SgPlaySound ( "sounds/runsoftware.wav", true );
		scanner->Open ();
		return;
	}

	SetText ( "progress", 0, "Access denied" );
	SgPlaySound ( "sounds/failure.wav", true );
	scanner->ShowPrint ( 0, 0 );
	if ( scanner->GetComputerScreen ()->GetComputer ()->security.IsRunning_Monitor () )
		game->GetWorld ()->GetPlayer ()->GetConnection ()->BeginTrace ();

}

void RetinaPrinter::Tick ( int n )
{

	if ( ip.empty () || !IsInterfaceVisible () ) return;

	RetinaScreenInterface *scanner = Scanner ();
	Person *printed = game->GetWorld ()->GetPerson ( person.c_str () );
	if ( !printed || !scanner || ip != scanner->GetComputerScreen ()->GetComputer ()->ip ) {
		ip = "";
		ShowSlices ( 0 );
		SetWidth ( "progress", 0, 0 );
		SetText ( "progress", 0, "Select a scanner" );
		return;
	}

	progress = std::min ( progress + n, required );
	SetWidth ( "progress", 0, (int) ( (float) ( WIDTH - BUTTONWIDTH ) * progress / required ) );

	int const newslices = (int) ( (float) RetinaScreenInterface::NUM_SLICES * progress / required );
	ShowSlices ( newslices );
	scanner->ShowPrint ( printed->eyeindex, newslices );

	if ( progress >= required ) Finish ();

}

