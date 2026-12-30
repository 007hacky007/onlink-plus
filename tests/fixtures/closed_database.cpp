/* Takes the place of the program's start in a test: saves a change to a database
   that is not open, while two others are. */
#include "stdafx.h"

#include <stdio.h>
#include <unistd.h>

#include "app/app.h"
#include "app/globals.h"
#include "world/date.h"

int main ()
{

	app = new App ();
	app->Set ( "/game/", NULL );

	app->sync.open ( "/home/player/first", true, PLUGIN_SQLITE );
	size_t second = app->sync.open ( "/home/player/second", true, PLUGIN_SQLITE );
	app->sync.open ( "/home/player/third", true, PLUGIN_SQLITE );
	app->sync.close ( second, true );

	Date *date = new Date ();
#ifdef REMOVE
	app->sync.removeObject ( 7, date );
#else
	app->sync.addObject ( 7, date );
#endif

	puts ( "the program goes on" );
	fflush ( stdout );
	_exit ( 0 );

}
