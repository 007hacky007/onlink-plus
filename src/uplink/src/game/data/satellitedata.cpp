#include "game/data/satellitedata.h"

// tests/test_orbits.py plays 60 days with every change of these lines

OrbitDef const SATELLITE_ORBITS [NUM_SATELLITES] = {

	//	Period	Way		Middle	Height	Offset
	{	2400,	1,		150,	95,		0.00f	},			// Relays
	{	2340,	-1,		150,	110,	0.37f	},
	{	2460,	1,		135,	80,		0.74f	},
	{	2520,	-1,		165,	100,	0.11f	},
	{	2490,	1,		145,	100,	0.19f	},			// Weather and mapping
	{	2500,	-1,		155,	95,		0.06f	},
	{	2500,	1,		145,	100,	0.37f	},			// Communication
	{	2310,	-1,		150,	105,	0.59f	},			// Spy satellite
	{	2550,	1,		145,	95,		0.96f	},			// LANTERN
	{	2490,	-1,		155,	100,	0.33f	}			// Number station

};

int const SATELLITE_HOLD [3] = { 80, 90, 100 };

StationDef const SATELLITE_STATIONS [NUM_STATIONS] = {
	{ "Reykjavik",	260,	53 },
	{ "Nairobi",	362,	180 },
	{ "Lima",		158,	190 },
	{ "Perth",		490,	245 },
	{ "Anchorage",	58,		72 },
	{ "Mumbai",		415,	140 }
};

StationDef const SATELLITE_STATIONS_DEFCON [NUM_STATIONS] = {
	{ "Reykjavik",	268,	55 },
	{ "Nairobi",	357,	162 },
	{ "Lima",		172,	186 },
	{ "Perth",		489,	219 },
	{ "Anchorage",	40,		47 },
	{ "Mumbai",		424,	130 }
};

int const TUNER_LOCK [3] = { 12, 8, 5 };
int const LINK_SPEED [3] = { 100, 200, 300 };
float const LINK_BOOST [3] = { 1.25f, 1.5f, 1.8f };
int const SCRAMBLER_SECONDS [2] = { 40, 80 };
int const RECORDING_SECONDS [2] = { 240, 120 };

SatelliteJobDef const SATELLITE_JOBS [6] = {

	{ 5, 5, 1300 },										// Listen in
	{ 6, 6, 2350 },										// Picture from above
	{ 6, 6, 1400 },										// Fetch a file
	{ 6, 7, 1250 },										// Falsify measurements
	{ 7, 7, 2600 },										// Look away
	{ 8, 9, 3000 }										// Bring it down

};
