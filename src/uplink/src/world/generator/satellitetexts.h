/*

  Satellite texts

	Names, pages, files and mails that have to do with satellites

  */

#ifndef _included_satellitetexts_h
#define _included_satellitetexts_h

#include <string>


class SatelliteTexts
{

public:

	static std::string SatelliteName ( int kind );				// One that no computer has
	static std::string PlaceName ( int kind, char const *company );
	static std::string FileName ( int kind );					// Of a file that lies in such a place
	static std::string BurnHeadline ( std::string const &name );
	static std::string BurnNews ( std::string const &name, std::string const &owner, int kind );
	static char const *Kind ( int kind );						// "relay satellite"
	static char const *PlaceKind ( int kind );					// "drilling platform"

};


#endif
