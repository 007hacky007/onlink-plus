/*

  Satellite map

	The satellites on the world map: a dot that moves, with the circle of
	what it reaches.  Only for somebody who has an SDR_Tuner.
	They are not among the places with a fixed label

  */

#ifndef _included_satellitemap_h
#define _included_satellitemap_h

#include "eclipse.h"


class SatelliteMap
{

protected:

	static void Click ( EclButton *button );
	static void Draw  ( EclButton *button, bool highlighted, bool clicked );

public:

	static bool Shows ( int slot );						// Unlisted ones after they were locked once
	static void Update ();								// Moves the buttons of the large map, and removes them when it is closed
	static void DrawLarge ();							// Circles, names and stations
	static void DrawSmall ( EclButton const *map );		// Dots

};


#endif
