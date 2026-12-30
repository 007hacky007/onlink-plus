
/*

  Job check

	Plays the new jobs and their tools in a test build, and tells about
	the people in the databases.  Builds for players leave it out

  */

#ifndef MOD_PORT

#include <stdio.h>
#include <string.h>

#include <map>
#include <set>

#include "eclipse.h"
#include "gucci.h"
#include "soundgarden.h"
#include "vanbakel.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/person.h"
#include "world/player.h"

#include "mmgr.h"


static void Faces ()
{

	// How the people of this new world share the pictures

	std::map <int, int> shared;
	int most = 0, none = 0, wrong = 0;

	DArray <Person *> *people = game->GetWorld ()->people.ConvertToDArray ();
	for ( size_t i = 0; i < people->size (); ++i ) {

		if ( !people->valid ( i ) ) continue;
		Person *person = people->get ( i );
		if ( person == game->GetWorld ()->GetPlayer () || person->photoindex >= 1000 ) continue;

		int const photo = person->photoindex;
		if ( photo == 0 ) { ++none; continue; }
		if ( ++shared [photo] > most ) most = shared [photo];
		if ( person->female != ( ( photo > 25 && photo <= 50 ) || photo > 200 ) ) ++wrong;

	}
	delete people;

	std::set <int> men, women;
	Person::ShufflePhotos ();
	for ( int i = 0; i < 57; ++i ) men.insert ( Person::DealPhoto ( false, 20 + i % 50 ) );
	for ( int i = 0; i < 53; ++i ) women.insert ( Person::DealPhoto ( true, 20 + i % 50 ) );

	printf ( "Driver: check faces men %d of 57, women %d of 53, most %d, none %d, wrong %d\n",
			 (int) men.size (), (int) women.size (), most, none, wrong );

}


void JobCheck ( char const *what, char const *step )
{

	if ( strcmp ( what, "faces" ) == 0 )			Faces ();
	else											printf ( "Driver: check new %s %s is unknown\n", what, step );

}

#endif
