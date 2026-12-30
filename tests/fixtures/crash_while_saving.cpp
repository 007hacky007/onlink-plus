/* Takes the place of the program's start in a test: the game stops in the middle of
   saving. What was saved before has to be there. */
#include "stdafx.h"

#include <stdio.h>
#include <unistd.h>

#include <string>

#include "app/app.h"
#include "app/globals.h"
#include "lib/synchronizer/dataformat.h"
#include "lib/synchronizer/plugin/sqlite_plugin.h"

static int const ROWS = 3000;

// Changes all rows and adds more, as much as a large saved game

static void Write ( Plugin *plugin, char letter, bool more )
{

	std::string const text ( 2000, letter );
	for ( int i = 1; i <= ( more ? 2 * ROWS : ROWS ); ++i ) {
		DataFormat *data = new DataFormat ( "message", letter == 'a' || i > ROWS ? 0 : i );
		data->insert ( "body", text.c_str (), DataFormat::TYPE_STRING );
		plugin->insertObject ( data, false );
		delete data;
	}

}

int main ()
{

	app = new App ();
	app->Set ( "/game/", NULL );

	Plugin *plugin = Plugin::newPlugin ( PLUGIN_SQLITE );
	if ( !plugin->open ( "/home/player/save", true ) ) return 1;

	plugin->prepare ();
	Write ( plugin, 'a', false );
	plugin->finalize ();

	plugin->prepare ();
	Write ( plugin, 'b', true );

	puts ( "the program stops" );
	fflush ( stdout );
	_exit ( 3 );

}
