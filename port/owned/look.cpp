/* look FOLDER, or look --search REMEMBERED: the check by itself, for the tests */

#include "owned.h"

#include <cstdio>
#include <cstring>

int main ( int argc, char **argv )
{

	if ( argc < 2 ) return 2;

	owned::Found found = argc == 3 && strcmp ( argv [1], "--search" ) == 0 ? owned::search ( argv [2] )
																		   : owned::look ( argv [1] );

	puts ( found.problem.empty () ? found.folder.c_str () : found.problem.c_str () );
	return found.problem.empty () ? 0 : 1;

}
