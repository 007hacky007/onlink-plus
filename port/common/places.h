/* Where the mod keeps its files. The game and the launcher share this. Paths are UTF-8. */

#ifndef included_places_h
#define included_places_h

#include <string>

namespace places
{

	std::string data_folder ();                         // with a slash at the end, made when missing
	std::string program_folder ();                      // the folder of the running program, the same way
	std::string first_line ( std::string const &file );  // empty when there is none
	std::string package ();                             // the file with the files of this mod
	bool exists ( std::string const &file );

	extern char const *const NAME;                       // of the game, as it is shown
	extern char const *const UPLINK;                     // in the data folder: where Uplink is

}

#endif
