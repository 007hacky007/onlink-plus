/*

  Satellite texts

	Names, pages, files and mails that have to do with satellites

  */

#ifndef _included_satellitetexts_h
#define _included_satellitetexts_h

#include <string>

class Data;


class SatelliteTexts
{

public:

	static std::string SatelliteName ( int kind, std::string const &before = "" );	// One that no computer has, and not the one before
	static std::string PlaceName ( int kind, char const *company );
	static std::string FileName ( int kind, bool falsify = false );		// Of a file that lies in such a place, or of one that somebody could want to have falsified
	static std::string PlaceText ( Data const *data );			// What stands in such a file, empty = another file
	static void Falsify ( Data *data );							// Makes it the false version
	static char const *FalsifyJob ( int kind );					// Description of the job
	static std::string Recording ( int slot );					// Contents of a file, what this satellite sends now
	static bool IsRecording ( Data const *data );
	static std::string RecordedFrom ( Data const *data );		// Address of the satellite
	static long RecordedAt ( Data const *data );
	static std::string RecordingText ( Data const *data );
	static std::string BurnHeadline ( std::string const &name );
	static std::string BurnNews ( std::string const &name, std::string const &owner, int kind );
	static char const *Kind ( int kind );						// "relay satellite"
	static char const *PlaceKind ( int kind );					// "drilling platform"

};


#endif
