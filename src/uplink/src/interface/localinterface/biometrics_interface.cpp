#ifdef WIN32
#include <windows.h>
#endif

#include <stdio.h>
#include <string.h>

#include "eclipse.h"
#include "vanbakel.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/person.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/generator/retina.h"

#include "interface/interface.h"
#include "interface/localinterface/biometrics_interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/taskmanager/taskmanager.h"

#include "mmgr.h"


static DataBank &Memory ()
{

	return game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;

}


BiometricsInterface::BiometricsInterface ()
	: RowsInterface ( "biometrics", "BIOMETRICS",
					  "You have no samples yet.\n\n"
					  "Retina samples are in the\nmedical records.  Voices are\nrecorded by a Voice Analyser\nwhile a phone is answered.",
					  "Click to use this" )
{
}

Person *BiometricsInterface::Speaker ( Data const *data )
{

	// "Number of the phone, name", as the Voice Analyser writes it

	if ( !data || !data->title || data->TYPE != DATATYPE_DATA ) return NULL;
	char ip [SIZE_VLOCATION_IP] = "";
	sscanf ( data->title, "%23s", ip );
	VLocation *phone = game->GetWorld ()->GetVLocation ( ip );
	Computer *comp = phone ? phone->GetComputer () : NULL;
	return comp && comp->TYPE == COMPUTER_TYPE_VOICEPHONESYSTEM ? game->GetWorld ()->GetPerson ( comp->companyname ) : NULL;

}

void BiometricsInterface::Add ( int kind, Person const *person, std::string const &details )
{

	Item item;
	item.kind = kind;
	item.person = person->name;
	items.push_back ( item );

	char picture [64];
	UplinkSnprintf ( picture, sizeof ( picture ), "records/photo%d.png", person->photoindex );
	Row row;
	row.title = person->name;
	row.details = details;
	row.picture = picture;
	rows.push_back ( row );

}

void BiometricsInterface::Read ()
{

	items.clear ();
	DataBank &memory = Memory ();

	for ( size_t i = 0; i < memory.GetDataSize (); ++i ) {
		Data *data = memory.GetDataFile (i);
		Person *person = Retina::IsSample ( data ) ? game->GetWorld ()->GetPerson ( data->contents ) : NULL;
		if ( person ) Add ( SAMPLE, person, "Retina sample, no time limit" );
	}

	std::vector <std::string> const people = game->GetWorld ()->plotgenerator.retina.Printed ();
	for ( size_t i = 0; i < people.size (); ++i ) {
		Person *person = game->GetWorld ()->GetPerson ( people [i].c_str () );
		if ( !person ) continue;
		int const days = game->GetWorld ()->plotgenerator.retina.PrintDays ( person );
		char details [64];
		UplinkSnprintf ( details, sizeof ( details ), "Printed eye, %d %s left", days, days == 1 ? "day" : "days" );
		Add ( PRINT, person, details );
	}

	for ( size_t i = 0; i < memory.GetDataSize (); ++i ) {
		Person *person = Speaker ( memory.GetDataFile (i) );
		if ( person ) Add ( VOICE, person, "Voice recording, no time limit" );
	}

}

int BiometricsInterface::File ( Item const &item )
{

	DataBank &memory = Memory ();
	for ( int i = 0; i < memory.GetSize (); ++i ) {
		Data *data = memory.get (i);
		if ( !data ) continue;
		if ( item.kind == VOICE ) {
			Person *person = Speaker ( data );
			if ( person && item.person == person->name ) return i;
		}
		else if ( Retina::IsSample ( data ) && item.person == data->contents ) return i;
	}
	return -1;

}

void BiometricsInterface::Click ( int index, char const *buttonname )
{

	Item const item = items [index];
	int const file = File ( item );
	if ( file == -1 ) {
		create_msgbox ( "Biometrics", "The print is still good, but the\nprinter needs the sample as well" );
		return;
	}

	// The best one that the player has

	char const *const program = item.kind == VOICE ? "Voice_Analyser" : "Retina_Printer";
	float version = 0.0f;
	DataBank &memory = Memory ();
	for ( size_t i = 0; i < memory.GetDataSize (); ++i ) {
		Data *data = memory.GetDataFile (i);
		if ( data && data->TYPE == DATATYPE_PROGRAM && strcmp ( data->title, program ) == 0 && data->version > version ) version = data->version;
	}
	if ( version == 0.0f || ( item.kind == VOICE && version < 2.0f ) ) {
		create_msgbox ( "Biometrics", item.kind == VOICE ? "You need a Voice Analyser of\nversion 2 to play a file" : "You need a Retina Printer to\nuse this sample" );
		return;
	}

	// It says by itself why it does not start

	int const running = SvbNumTasks ();
	TaskManager *tasks = game->GetInterface ()->GetTaskManager ();
	tasks->RunSoftware ( program, version );
	if ( SvbNumTasks () > running ) tasks->SetProgramTarget ( &memory, buttonname, file );

}

int BiometricsInterface::ScreenID () const
{

	return SCREEN_BIOMETRICS;

}
