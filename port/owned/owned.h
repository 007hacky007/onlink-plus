/*
 * Is Uplink installed on this computer?
 *
 * The licence of Uplink's source allows a changed game only when it runs beside a
 * copy of Uplink that was bought from Introversion Software or one of its
 * distributors. The game asks this before it opens a window, and the launcher
 * before it starts the game. Nothing switches it off.
 *
 * It reads three of Uplink's archives and compares the names of the files in them and
 * the checksums of their contents, and looks for the program and for world.dat, which
 * the free demo does not have. It cannot know who paid for the copy.
 */

#ifndef included_owned_h
#define included_owned_h

#include <string>
#include <vector>

namespace owned
{

	struct Found
	{
		std::string folder;    // UTF-8
		std::string problem;   // empty when Uplink is there
		std::string archives;  // the folder of its .dat files
	};

	extern char const *const MESSAGE;  // what the player reads when there is none

	Found look ( std::string const &folder );        // in this folder, or a Mac application in it
	Found search ( std::string const &remembered );  // in that one, then in the usual places
	std::vector<std::string> usual_places ();

}

#endif
