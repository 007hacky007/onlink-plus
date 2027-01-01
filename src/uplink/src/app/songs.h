/*

  Songs

	Which music there is, whose it is, and where the file of a song lies.
	An option "playlist_NAME" is the place of that song in the list, 0 = off.
	Songs of the player, from the folder "music" beside the agents, have
	their whole file name and " (user)" behind it

  */

#ifndef _included_songs_h
#define _included_songs_h

#include <string>
#include <vector>


class Songs
{

public:

	static std::vector <std::string> Files ();							// "music/tira.ogg", everything that comes with the game
	static std::vector <std::string> UserFiles ();						// "tira.ogg", in the folder of the player
	static std::vector <std::string> Names ( bool ours, bool uplinks );	// Of the game, in the order of the list

	static std::string File ( std::string const &name );				// Of an option.  Empty = it is not there
	static std::string Name ( std::string const &file );				// "music/tira.ogg" is "tira"
	static std::string Title ( std::string const &file );				// With the musician, as far as it is ours
	static std::string Credit ( std::string const &file );				// Musician, licence and address

	static void TakeOver ();											// Options of earlier versions, and the first list
	static void MakeList ();											// Out of the options into the playlist "main"

};

#endif
