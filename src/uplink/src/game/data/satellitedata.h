/*

  Satellite data

	All numbers about satellites: orbits, stations, prices, speeds and jobs

  */

#ifndef _included_satellitedata_h
#define _included_satellitedata_h

// ============================================================================
// Orbits

#define NUM_SATELLITES			10						// Relay 0-3, weather 4 and 5, communication 6, spy 7, LANTERN 8, number station 9
#define NUM_STATIONS			6
#define NUM_PLACES				7

#define SATELLITE_RADIUS		75						// Of the circle, in units of the world map
#define SATELLITE_LEAST_PASS	240						// Seconds.  Shorter passes are not worth the way
#define SATELLITE_WAIT_HOURS	8						// The next good one is never further away
#define ORBIT_DAYS				3						// That a changed orbit stays changed
#define ORBIT_MOST_MINUTES		20
#define ORBIT_MOVE_SECONDS		3600					// Until all of the change is there

struct OrbitDef
{
	int period;											// Seconds for one way across the map
	int direction;										// 1 = to the right, -1 = to the left
	float middle, height;								// Of the wave line
	float offset;										// Part of a round
};

struct StationDef
{
	char const *city;
	int x, y;
};

extern OrbitDef const SATELLITE_ORBITS [NUM_SATELLITES];
extern int const SATELLITE_HOLD [3];					// Percent of the circle that each version of the SDR_Tuner holds
extern StationDef const SATELLITE_STATIONS [NUM_STATIONS];				// On the first map
extern StationDef const SATELLITE_STATIONS_DEFCON [NUM_STATIONS];		// On the two others


#endif
