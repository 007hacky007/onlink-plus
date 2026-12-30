/* Every file of the game: this mod's own from reconnected.dat, the others from the installed Uplink. */

#ifndef included_files_h
#define included_files_h

#include "zip.h"

namespace files
{

	struct File
	{
		std::string name;
		zip::Bytes data;
	};

	extern char const *const PACKAGE;  // the name of the file beside the program

	// Archives is the folder of Uplink's .dat files. A problem is said in plain words.
	std::vector<File> all ( std::string const &archives, std::string const &package, std::string &problem );

}

#endif
