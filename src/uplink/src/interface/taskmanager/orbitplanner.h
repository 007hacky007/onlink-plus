/*

  Orbit planner

	When a place without a cable, or a satellite, can be reached, and from
	where.  Also for every city where a dish can stand.  A click on a pass
	marks it, and the clock goes back to normal before it begins

  */

#ifndef _included_orbitplanner_h
#define _included_orbitplanner_h

#include <string>
#include <vector>

#include "interface/taskmanager/windowtask.h"

#include "world/generator/orbits.h"


class OrbitPlanner : public WindowTask
{

public:

	struct Row
	{
		int receiver;										// A station or the dish, as in Satellites.  In the other list a city
		int count;											// Passes in a day, for a city
		Orbits::Pass pass;
	};

protected:

	int target;												// Place, or NUM_PLACES + satellite
	bool cities;
	std::vector <Row> rows;
	long planned;											// Second of the game

protected:

	void CreateParts ();
	void Plan ();
	void Choose ( int step );
	std::string TargetName () const;
	static std::vector <int> Targets ();

	static std::vector <Row> Passes ( int target, size_t most );		// Each one from the station that has it longest
	static std::vector <Row> Cities ( int target );

	static void StepClick ( EclButton *button );
	static void ModeClick ( EclButton *button );
	static void RowClick  ( EclButton *button );
	static void RowDraw   ( EclButton *button, bool highlighted, bool clicked );

public:

	OrbitPlanner ();

	void Tick ( int n );

};


#endif
