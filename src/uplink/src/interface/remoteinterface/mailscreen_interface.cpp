
#include <windows.h>
#include <GL/gl.h>

#include <stdio.h>
#include <string.h>

#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"

#include "interface/interface.h"

#include "game/game.h"

#include "world/world.h"
#include "world/computer/computer.h"
#include "world/computer/computerscreen/genericscreen.h"

#include "world/computer/recordbank.h"
#include "world/computer/security.h"
#include "world/person.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/connection.h"
#include "app/opengl_interface.h"
#include "app/miscutils.h"
#include "app/serialise.h"
#include "game/data/data.h"
#include "world/message.h"
#include "world/generator/mailgenerator.h"
#include "interface/scrollbox.h"
#include "interface/localinterface/localinterfacescreen.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/mailscreen_interface.h"

#include "mmgr.h"


MailScreenInterface::MailScreenInterface ()
{

	owner = NULL;
	nummessages = 0;
	baseoffset = 0;
	currentmessage = 0;

}

MailScreenInterface::~MailScreenInterface ()
{

}

void MailScreenInterface::BackClick ( EclButton *button )
{

	GenericScreen *gs = (GenericScreen *) game->GetInterface ()->GetRemoteInterface ()->GetComputerScreen ();
	game->GetInterface ()->GetRemoteInterface ()->RunScreen ( gs->nextpage, gs->GetComputer () );

}

void MailScreenInterface::ScrollChange ( char const *scrollname, int newindex )
{

	MailScreenInterface *thisint = (MailScreenInterface *) game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
	thisint->baseoffset = newindex;

	for ( size_t i = 0; i < thisint->nummessages; ++i ) {

		char name [64];
		UplinkSnprintf ( name, sizeof ( name ), "todo_message %d", (int) i );
		EclDirtyButton ( name );

	}

}

void MailScreenInterface::MailDraw ( EclButton *button, bool highlighted, bool clicked )
{

	MailScreenInterface *thisint = (MailScreenInterface *) game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();

	size_t index;
	sscanf ( button->name, "%*s %lu", &index );

	// The newest message is on top

	index = thisint->owner->messages.size () - index - 1 - thisint->baseoffset;
	Message *message = thisint->owner->messages.get ( index );

	if ( message ) {

		button_draw ( button, highlighted, clicked );

		glScissor ( button->x, screenh - ( button->y + button->height ), button->width, button->height );
		glEnable ( GL_SCISSOR_TEST );

		GciDrawText ( button->x + 5, button->y + 12, message->date.GetLongString (), HELVETICA_10 );
		GciDrawText ( button->x + 5, button->y + 24, message->GetSubject (), HELVETICA_10 );

		glDisable ( GL_SCISSOR_TEST );

	}

}

void MailScreenInterface::MailClick ( EclButton *button )
{

	MailScreenInterface *thisint = (MailScreenInterface *) game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();

	size_t index;
	sscanf ( button->name, "%*s %lu", &index );

	index += thisint->baseoffset;
	index = thisint->owner->messages.size () - index - 1;

	if ( !thisint->owner->messages.valid ( index ) ) return;

	Message *message = thisint->owner->messages.get ( index );

	if ( message ) {

		thisint->currentmessage = index;
		UpdateMailDisplay ( message );

	}

}

void MailScreenInterface::DeleteMailClick ( EclButton *button )
{

	MailScreenInterface *thisint = (MailScreenInterface *) game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();

	size_t index;
	sscanf ( button->name, "%*s %lu", &index );

	index = thisint->owner->messages.size () - 1 - thisint->baseoffset - index;

	if ( thisint->owner->messages.valid ( index ) ) {

		if ( index == thisint->currentmessage ) {
			UpdateMailDisplay ( NULL );
			thisint->currentmessage = thisint->owner->messages.size ();
		}

		thisint->owner->RemoveMessage ( index );

	}

}

void MailScreenInterface::UpdateMailDisplay ( Message *message )
{

	char const *body;

	if ( message ) {

		EclRegisterCaptionChange ( "mailscreen_mail_from_box", message->from );
		EclRegisterCaptionChange ( "mailscreen_mail_date_box", message->date.GetLongString () );
		EclRegisterCaptionChange ( "mailscreen_mail_subject_box", message->GetSubject () );
		body = message->GetBody ();

	}
	else {

		EclRegisterCaptionChange ( "mailscreen_mail_from_box", "" );
		EclRegisterCaptionChange ( "mailscreen_mail_date_box", "" );
		EclRegisterCaptionChange ( "mailscreen_mail_subject_box", "" );
		body = "";

	}

	EclRegisterCaptionChange ( "mailscreen_mail_display box", body, 1000 );
	update_stextbox ( "mailscreen_mail_display" );

}

void MailScreenInterface::Create ()
{

	if ( cs ) Create ( cs );
	else app->Output ( "MailScreenInterface::Create, tried to create when GenericScreen==NULL\n" );

}

void MailScreenInterface::Create ( ComputerScreen *newcs )
{

	UplinkAssert (newcs);
	cs = newcs;

	if ( !IsVisible () ) {

		int screenwidth = SX(440);
		int height = screenh;
		int listheight = height - 220;
		int bottom = height - 105;
		int panelwidth = LocalInterfaceScreen::panelwidth;
		int mailwidth = panelwidth - 20;

		Person *person = game->GetWorld ()->GetPerson ( newcs->GetComputer ()->companyname );
		owner = person;

		Computer *comp = cs->GetComputer ();

		if ( comp->generateEmails ) {

			if ( strcmp ( owner->name, "Miah Clayton" ) != 0 && strcmp ( owner->name, "Steven Noonan" ) != 0 )
				MailGenerator::GenerateMails ( comp );

			comp->SetGenerateMails ( false );

		}

		nummessages = min ( (size_t) listheight / 30, person->messages.size () );
		currentmessage = person->messages.size ();

		GenericScreen *gs = (GenericScreen *) newcs;

		RegisterButton ( 80, 60, 350, 25, gs->maintitle, "", "mailscreen_maintitle" );
		EclRegisterButtonCallbacks ( "mailscreen_maintitle", DrawMainTitle, NULL, NULL, NULL );
		RegisterButton ( 80, 80, 350, 20, gs->subtitle, "", "mailscreen_subtitle" );
		EclRegisterButtonCallbacks ( "mailscreen_subtitle", DrawSubTitle, NULL, NULL, NULL );

		CreateBackground ( 5, 105, screenwidth, height - 210, "mailscreen_background" );

		// Messages

		for ( size_t i = 0; i < nummessages; ++i ) {

			int y = 110 + i * 30;

			char name [128];
			UplinkSnprintf ( name, sizeof ( name ), "mailscreen_mail %d", (int) i );
			RegisterButton ( 10, y, mailwidth, 28, "", "Read this message", name );
			EclRegisterButtonCallbacks ( name, MailDraw, MailClick, button_click, button_highlight );

			char dname [64];
			UplinkSnprintf ( dname, sizeof ( dname ), "mailscreen_delete %d", (int) i );
			RegisterButton ( panelwidth - 23, y, 13, 13, " ", "Click to delete this email", dname );
			button_assignbitmaps ( dname, "close.png", "close_h.png", "close_c.png" );
			EclRegisterButtonCallbacks ( dname, imagebutton_draw, DeleteMailClick, button_click, button_highlight );

		}

		ScrollBox::CreateScrollBox ( "mailscreen_mail_scroll", panelwidth - 10, 110, 15, listheight, person->messages.size (), nummessages, 0, ScrollChange );

		// The message on show

		RegisterButton ( panelwidth + 10, 110, 60, 20, "From", "mailscreen_mail_from" );
		EclRegisterButtonCallback ( "mailscreen_mail_from", NULL );
		RegisterButton ( panelwidth + 70, 110, screenwidth - ( panelwidth + 75 ), 20, "", "mailscreen_mail_from_box" );
		EclRegisterButtonCallbacks ( "mailscreen_mail_from_box", textbutton_noclear_fullborder_draw, NULL, button_click, button_highlight );

		RegisterButton ( panelwidth + 10, 131, 60, 20, "Date:", "mailscreen_mail_date" );
		EclRegisterButtonCallback ( "mailscreen_mail_date", NULL );
		RegisterButton ( panelwidth + 70, 131, screenwidth - ( panelwidth + 75 ), 20, "", "mailscreen_mail_date_box" );
		EclRegisterButtonCallbacks ( "mailscreen_mail_date_box", textbutton_noclear_fullborder_draw, NULL, button_click, button_highlight );

		RegisterButton ( panelwidth + 10, 152, 60, 20, "Subject:", "mailscreen_mail_subject" );
		EclRegisterButtonCallback ( "mailscreen_mail_subject", NULL );
		RegisterButton ( panelwidth + 70, 152, screenwidth - ( panelwidth + 75 ), 20, "", "mailscreen_mail_subject_box" );
		EclRegisterButtonCallbacks ( "mailscreen_mail_subject_box", textbutton_noclear_fullborder_draw, NULL, button_click, button_highlight );

		create_stextbox ( panelwidth + 10, 173, screenwidth - ( panelwidth + 15 ), height - 288, "", "mailscreen_mail_display" );

		RegisterButton ( screenwidth - 65, bottom, 70, 15, "Back", "return to the previous page", "mailscreen_close" );
		EclRegisterButtonCallback ( "mailscreen_close", BackClick );

	}

}

void MailScreenInterface::Remove ()
{

	if ( IsVisible () ) {

		RemoteInterfaceScreen::Remove ();
		remove_stextbox ( "mailscreen_mail_display" );
		ScrollBox::RemoveScrollBox ( "mailscreen_mail_scroll" );

	}

}

void MailScreenInterface::Update ()
{

	int height = SY(375);
	int newmessages = min ( (size_t) ( height / 30 ), owner->messages.size () );

	if ( newmessages != nummessages ) {

		if ( newmessages < nummessages ) {

			while ( newmessages < nummessages ) {

				--nummessages;

				char name [128];
				UplinkSnprintf ( name, sizeof ( name ), "mailscreen_mail %d", nummessages );
				RemoveButton ( name );
				UplinkSnprintf ( name, sizeof ( name ), "mailscreen_delete %d", nummessages );
				RemoveButton ( name );

			}

		}
		else if ( newmessages > nummessages ) {

			int panelwidth = LocalInterfaceScreen::panelwidth;

			while ( nummessages < newmessages ) {

				char name [128];
				UplinkSnprintf ( name, sizeof ( name ), "mailscreen_mail %d", nummessages );
				RegisterButton ( 10, (int) nummessages * 30 + 95, panelwidth - 20, 28, "", "Read this message", name );
				EclRegisterButtonCallbacks ( name, MailDraw, MailClick, button_click, button_highlight );

				UplinkSnprintf ( name, sizeof ( name ), "mailscreen_delete %d", nummessages );
				RegisterButton ( panelwidth - 23, (int) nummessages * 30 + 95, 13, 13, " ", "Click to delete this email", name );
				button_assignbitmaps ( name, "close.png", "close_h.png", "close_c.png" );
				EclRegisterButtonCallbacks ( name, imagebutton_draw, DeleteMailClick, button_click, button_highlight );

				++nummessages;

			}

		}

	}

}

bool MailScreenInterface::IsVisible () const
{

	return ( EclGetButton ( "mailscreen_background" ) != NULL );

}

int MailScreenInterface::ScreenID () const
{

	return SCREEN_MAILSCREEN;

}

GenericScreen *MailScreenInterface::GetComputerScreen ()
{

	UplinkAssert (cs);
	return (GenericScreen *) cs;

}
