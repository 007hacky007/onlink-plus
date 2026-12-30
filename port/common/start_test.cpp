/* start [FOLDER]: only the start of the game, for the tests */

#include <cstdio>
#include <cstdlib>
#include <cstring>

char *PortStart ( char **savepath );

int main ( int argc, char **argv )
{

	char *savepath = NULL;
	if ( argc > 1 ) {
		savepath = new char [strlen ( argv [1] ) + 1];
		strcpy ( savepath, argv [1] );
	}

	char *path = PortStart ( &savepath );
	printf ( "%s\n%s\n", path, savepath );
	free ( path );
	delete [] savepath;
	return 0;

}
