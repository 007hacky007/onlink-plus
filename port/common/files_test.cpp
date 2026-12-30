/* files UPLINK PACKAGE OUT: writes every file that the game would get, for the tests */

#include "files.h"
#include "owned.h"

#include <cstdio>
#include <filesystem>
#include <fstream>

int main ( int argc, char **argv )
{

	if ( argc != 4 ) return 2;
	owned::Found uplink = owned::look ( argv [1] );
	std::string problem = uplink.problem;
	std::vector<files::File> found;
	if ( problem.empty () ) found = files::all ( uplink.archives, argv [2], problem );
	if ( !problem.empty () ) {
		printf ( "%s\n", problem.c_str () );
		return 1;
	}
	for ( files::File const &file : found ) {
		std::filesystem::path path = std::filesystem::path ( argv [3] ) / file.name;
		std::filesystem::create_directories ( path.parent_path () );
		std::ofstream ( path, std::ios::binary ).write ( (char const *) file.data.data (), (std::streamsize) file.data.size () );
		printf ( "%s\n", file.name.c_str () );
	}
	return 0;

}
