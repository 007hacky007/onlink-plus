/* Takes the place of the program's start in a test: deletes a profile whose last
   game stopped while it saved. */
#include "stdafx.h"

#include <stdio.h>
#include <unistd.h>

#include <string>

#include "filesys.h"

#include "app/app.h"
#include "app/globals.h"

static bool Exists ( char const *filename )
{

	return access ( filename, F_OK ) == 0;

}

int main ()
{

	app = new App ();
	app->Set ( "/game/", NULL );

	std::string const users = std::string ( app->GetApplicationSupportPath () ) + "users/";
	TFileSysCreateDirectory ( users.c_str () );
	std::string const file = users + "neo.db";
	std::string const journal = file + "-journal";
	fclose ( fopen ( file.c_str (), "w" ) );
	fclose ( fopen ( journal.c_str (), "w" ) );

	app->RetireGame ( "neo" );
	printf ( "\nprofile %d, journal %d\n", Exists ( file.c_str () ), Exists ( journal.c_str () ) );
	fflush ( stdout );
	_exit ( 0 );

}
