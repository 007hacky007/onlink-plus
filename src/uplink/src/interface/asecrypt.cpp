#include <string.h>

#include "eclipse.h"
#include "gucci.h"

#include "app/globals.h"

#include "game/game.h"

#include "interface/asecrypt.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"

#include "world/computer/computer.h"
#include "world/computer/computerscreen/computerscreen.h"

#include "mmgr.h"


char encoding_buffer [512];


char const *AseCrypt ( char const *text, unsigned char key )
{

	char const *letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz?!01-[]()*; @$%^&-_+={}:/.";

	Computer *comp = game->GetInterface ()->GetRemoteInterface ()->GetComputerScreen ()->GetComputer ();

	if ( comp->security.IsRunning_Encryption () && game->GetInterface ()->GetRemoteInterface ()->security_level < 2 ) {

		size_t length = strlen ( text );
		unsigned char *work = new unsigned char [length + 1];
		memcpy ( work, text, length );

		// Changes eight times a second

		int step = (int) ( EclGetAccurateTime () / 125.0 ) * 8;

		key ^= step % 255;

		for ( unsigned int i = 0; i < length; ++i )
			work [i] ^= key;

		char *result = new char [(int) length + 1];

		for ( int i = 0; i < (int) length; ++i )
			result [i] = letters [work [i] % strlen ( letters )];

		result [(int) length] = '\0';

		UplinkStrncpy ( encoding_buffer, result, sizeof ( encoding_buffer ) );

		delete [] work;
		return result;

	}

	return text;

}

void AseEclRegisterButton ( int x, int y, int width, int height, char const *caption, char const *tooltip, char const *name )
{

	EclRegisterButton ( x, y, width, height, AseCrypt ( caption, x ^ y ), AseCrypt ( tooltip, x ^ y ), name );

}

void Ase2EclRegisterButton ( int x, int y, int width, int height, char const *caption, char const *tooltip, char const *name )
{

	EclRegisterButton ( x, y, width, height, caption, AseCrypt ( tooltip, x ^ y ), name );

}

void AseGciDrawText ( int x, int y, char const *text )
{

	GciDrawText ( x, y, AseCrypt ( text, x ^ y ) );

}

void AseGciDrawText ( int x, int y, char const *text, int STYLE )
{

	GciDrawText ( x, y, AseCrypt ( text, x ^ y ), STYLE );

}
