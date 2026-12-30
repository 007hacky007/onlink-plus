#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>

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

#include "options/options.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/connection.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/computer/recordbank.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/sniffers.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"

#include "interface/taskmanager/packetsniffer.h"

#include "mmgr.h"


static int const WIDTH = 270;
static int const ROW = 13;
static int const NUM_LINES = 8;
static int const BAR = 80;
static float const TICKS = 600.0f;						// As long as a Backdoor takes


static Sniffers &Posts ()
{

	return game->GetWorld ()->plotgenerator.sniffers;

}


PacketSniffer::PacketSniffer () : WindowTask ( "packetsniffer", "Packet Sniffer", WIDTH )
{

	messageend = 0;
	nextline = 0;
	installing = false;
	bounceid = 0;
	ticksdone = 0.0f;

	// The known access codes of a login screen stay free

	if ( app->GetOptions ()->GetOptionValue ( "graphics_screenheight" ) >= 700 ) top = 480;

}

Computer *PacketSniffer::Place ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	if ( !player->IsConnected () ) return NULL;
	Computer *comp = player->GetRemoteHost ()->GetComputer ();
	UplinkAssert ( comp );
	return Sniffers::Possible ( comp, -1 ) ? comp : NULL;

}

std::string PacketSniffer::View () const
{

	Computer *comp = Place ();
	if ( comp ) return std::string ( comp->ip ) + ( Posts ().Find ( comp->ip, -1 ) ? " +" : " -" );

	std::string text = "list";
	for ( size_t i = 0; i < Posts ().Count (); ++i ) text += " " + Posts ().Get (i)->ip;
	return text;

}

void PacketSniffer::CreateParts ()
{

	view = View ();
	Computer *comp = Place ();
	if ( !comp ) {
		CreateList ();
		return;
	}

	int y = ROW;
	for ( int i = 0; i < NUM_LINES; ++i ) {
		AddPart ( "line", i, 0, y, WIDTH, ROW, "", "The traffic of this system" );
		EclRegisterButtonCallbacks ( PartName ( "line", i ).c_str (), LineDraw, NULL, NULL, NULL );
		y += ROW;
	}

	AddPart ( "border", 0, 0, y, WIDTH, 15, "", "" );
	EclRegisterButtonCallbacks ( PartName ( "border" ).c_str (), BorderDraw, NULL, NULL, NULL );
	AddPart ( "progress", 0, 0, y + 1, 0, 13, "", "" );
	EclRegisterButtonCallbacks ( PartName ( "progress" ).c_str (), ProgressDraw, NULL, NULL, NULL );
	y += 15;

	bool const installed = Posts ().Find ( comp->ip, -1 ) != NULL;
	int const buttons = installed ? 120 : 60;
	AddPart ( "status", 0, 0, y, WIDTH - buttons, 15, "", "" );
	EclRegisterButtonCallbacks ( PartName ( "status" ).c_str (), PanelDraw, NULL, NULL, NULL );

	if ( installed ) {
		AddPart ( "collect", 0, WIDTH - 120, y, 60, 15, "Collect", "Copy the captured traffic into your memory" );
		EclRegisterButtonCallback ( PartName ( "collect" ).c_str (), CollectClick );
		AddPart ( "remove", 0, WIDTH - 60, y, 60, 15, "Remove", "Remove the sniffer and what it has captured" );
		EclRegisterButtonCallback ( PartName ( "remove" ).c_str (), RemoveClick );
	}
	else {
		AddPart ( "go", 0, WIDTH - 60, y, 60, 15, "Install", "Leave a sniffer on this system" );
		EclRegisterButtonCallback ( PartName ( "go" ).c_str (), InstallClick );
	}

}

void PacketSniffer::CreateList ()
{

	int y = ROW;

	for ( size_t i = 0; i < Posts ().Count (); ++i ) {
		AddPart ( "post", (int) i, 0, y, WIDTH - BAR, 15, "", "Your sniffer and what it has captured so far" );
		EclRegisterButtonCallbacks ( PartName ( "post", (int) i ).c_str (), PanelDraw, NULL, NULL, NULL );
		AddPart ( "barborder", (int) i, WIDTH - BAR, y, BAR, 15, "", "" );
		EclRegisterButtonCallbacks ( PartName ( "barborder", (int) i ).c_str (), BorderDraw, NULL, NULL, NULL );
		AddPart ( "bar", (int) i, WIDTH - BAR, y + 1, 0, 13, "Suspicion", "When it is full, the sniffer is found" );
		EclRegisterButtonCallbacks ( PartName ( "bar", (int) i ).c_str (), ProgressDraw, NULL, NULL, NULL );
		y += 15;
	}

	AddPart ( "status", 0, 0, y, WIDTH, 15, "", "" );
	EclRegisterButtonCallbacks ( PartName ( "status" ).c_str (), PanelDraw, NULL, NULL, NULL );

}

void PacketSniffer::LineDraw ( EclButton *button, bool highlighted, bool clicked )
{

	int number = 0;
	PacketSniffer *task = (PacketSniffer *) FromButton ( button, &number );

	glBegin ( GL_QUADS );
		glColor3ub ( 0, 0, 0 );
		glVertex2i ( button->x, button->y );
		glVertex2i ( button->x + button->width, button->y );
		glVertex2i ( button->x + button->width, button->y + button->height );
		glVertex2i ( button->x, button->y + button->height );
	glEnd ();

	int const colour = number < (int) task->lines.size () ? task->lines [number].colour : 0;
	if ( colour == 2 )		glColor4f ( 1.0f, 1.0f, 0.2f, 1.0f );
	else if ( colour == 1 )	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );
	else					glColor4f ( 0.45f, 0.45f, 0.5f, 1.0f );
	GciDrawText ( button->x + 5, button->y + button->height / 2 + 3, button->caption, HELVETICA_10 );

}

void PacketSniffer::Say ( char const *text )
{

	message = text;
	messageend = (int) EclGetAccurateTime () + 4000;
	SetText ( "status", 0, text );

}

void PacketSniffer::ShowState ()
{

	char text [128];
	Computer *comp = Place ();

	if ( !comp ) {

		for ( size_t i = 0; i < Posts ().Count (); ++i ) {
			Sniffers::Post const *post = Posts ().Get (i);
			VLocation *vl = game->GetWorld ()->GetVLocation ( post->ip.c_str () );
			UplinkSnprintf ( text, sizeof ( text ), "%d GQ  %s", post->days, vl && vl->GetComputer () ? vl->GetComputer ()->name : post->ip.c_str () );
			if ( strlen ( text ) > 34 ) strcpy ( text + 31, "..." );
			SetText ( "post", (int) i, text );
			SetWidth ( "bar", (int) i, std::min ( BAR, (int) ( BAR * post->suspicion / 100 ) ) );
		}
		UplinkSnprintf ( text, sizeof ( text ), Posts ().Count () ? "%d of %d sniffers" : "No sniffers yet", (int) Posts ().Count (), SNIFFER_MAXPOSTS );

	}
	else {

		Sniffers::Post const *post = Posts ().Find ( comp->ip, -1 );
		if ( installing )	UplinkSafeStrcpy ( text, "Installing..." )
		else if ( !post )	UplinkSnprintf ( text, sizeof ( text ), "Detector level %d", Sniffers::Detector ( comp ) );
		else				UplinkSnprintf ( text, sizeof ( text ), "Collecting, %d GQ", post->days );

		if ( post ) {
			SetWidth ( "progress", 0, std::min ( WIDTH, (int) ( WIDTH * post->suspicion / 100 ) ) );
			SetText ( "progress", 0, "Suspicion" );
		}

	}

	SetText ( "status", 0, (int) EclGetAccurateTime () < messageend ? message.c_str () : text );

}

void PacketSniffer::AddLine ( std::string const &text, int colour )
{

	Line line;
	line.text = text;
	line.colour = colour;
	lines.push_back ( line );
	if ( lines.size () > (size_t) NUM_LINES ) lines.erase ( lines.begin () );

	for ( size_t i = 0; i < lines.size (); ++i ) {
		SetText ( "line", (int) i, lines [i].text.c_str () );
		EclDirtyButton ( PartName ( "line", (int) i ).c_str () );
	}

}

// Mostly noise.  Now and then something that somebody could use

void PacketSniffer::Traffic ()
{

	static char const *const KINDS [] = { "SYN", "ACK", "PSH", "FIN", "UDP", "ARP" };

	Computer *comp = Place ();
	UplinkAssert ( comp );
	int const now = (int) EclGetAccurateTime ();
	if ( now < nextline ) return;
	nextline = now + 150 + NumberGenerator::RandomNumber ( 250 );

	char text [128];

	if ( NumberGenerator::RandomNumber ( 9 ) == 0 ) {

		std::vector <std::string> words;
		Company *company = game->GetWorld ()->GetCompany ( comp->companyname );
		if ( company ) {
			words.push_back ( std::string ( "To: " ) + company->boss );
			words.push_back ( std::string ( "From: " ) + company->administrator );
		}
		for ( int i = comp->recordbank.FindNextRecord ( OID_LOGINRECORD ); i != -1; i = comp->recordbank.FindNextRecord ( OID_LOGINRECORD, i ) )
			words.push_back ( std::string ( "USER " ) + ( (LogInRecord *) comp->recordbank.GetRecord ( i ) )->getName () );
		if ( !words.empty () ) {
			AddLine ( words [NumberGenerator::RandomNumber ( (int) words.size () )], 1 );
			nextline = now + 1000;
			return;
		}

	}

	UplinkSnprintf ( text, sizeof ( text ), "%s  ", KINDS [NumberGenerator::RandomNumber ( 6 )] );
	std::string line = text;
	for ( int i = 0; i < 8; ++i ) {
		UplinkSnprintf ( text, sizeof ( text ), "%04X ", NumberGenerator::RandomNumber ( 0x10000 ) );
		line += text;
	}
	AddLine ( line, 0 );

}

void PacketSniffer::InstallClick ( EclButton *button )
{

	( (PacketSniffer *) FromButton ( button ) )->Install ();

}

void PacketSniffer::CollectClick ( EclButton *button )
{

	( (PacketSniffer *) FromButton ( button ) )->Collect ();

}

void PacketSniffer::RemoveClick ( EclButton *button )
{

	( (PacketSniffer *) FromButton ( button ) )->RemovePost ();

}

void PacketSniffer::Install ()
{

	Computer *comp = Place ();
	if ( installing || !comp ) return;

	if ( game->GetInterface ()->GetRemoteInterface ()->security_level != 1 ) {
		Say ( "Error: Not admin" );
		return;
	}

	Connection *connection = game->GetWorld ()->GetPlayer ()->GetConnection ();
	installing = true;
	bounceid = connection->bounceid;
	ticksdone = 0.0f;
	if ( comp->security.IsRunning_Monitor () ) connection->BeginTrace ();
	SgPlaySound ( "sounds/runsoftware.wav", true );

}

void PacketSniffer::Collect ()
{

	Computer *comp = Place ();
	if ( !comp ) return;
	if ( game->GetInterface ()->GetRemoteInterface ()->security_level != 1 ) {
		Say ( "Error: Not admin" );
		return;
	}

	std::string login;
	char const *problem = Posts ().Collect ( comp->ip, -1, login );
	Say ( problem ? problem : "Copied to memory" );
	if ( problem || login.empty () ) return;

	AddLine ( login, 2 );
	nextline = (int) EclGetAccurateTime () + 6000;			// Time to read it

}

void PacketSniffer::RemovePost ()
{

	Computer *comp = Place ();
	if ( !comp ) return;
	if ( game->GetInterface ()->GetRemoteInterface ()->security_level != 1 ) {
		Say ( "Error: Not admin" );
		return;
	}
	Posts ().Remove ( comp->ip, -1 );
	Say ( "Removed" );

}

void PacketSniffer::Tick ( int n )
{

	if ( !IsInterfaceVisible () ) return;

	Computer *comp = Place ();
	Connection *connection = game->GetWorld ()->GetPlayer ()->GetConnection ();

	if ( installing ) {

		if ( !comp || (unsigned long) connection->bounceid != bounceid ) installing = false;
		else {
			ticksdone += n;
			SetWidth ( "progress", 0, std::min ( WIDTH, (int) ( WIDTH * ticksdone / TICKS ) ) );
			if ( ticksdone >= TICKS ) {
				installing = false;
				char const *problem = Posts ().Install ( comp, -1, version );
				if ( problem ) Say ( problem );
				SetWidth ( "progress", 0, 0 );
			}
		}

	}

	// Another place, or a sniffer more or less

	if ( view != View () ) {
		if ( !comp ) lines.clear ();
		RemoveInterface ();
		CreateInterface ();
		for ( size_t i = 0; i < lines.size (); ++i ) SetText ( "line", (int) i, lines [i].text.c_str () );
	}

	if ( comp && Posts ().Find ( comp->ip, -1 ) ) Traffic ();
	ShowState ();

}
