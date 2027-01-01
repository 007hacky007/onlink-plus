/*

  Dish cities

	A dish stands in a city, not beside the gateway.  The list of the cities
	lies over the hardware shop, and the purchase happens with a click in it

  */

#ifndef _included_dishcities_h
#define _included_dishcities_h

#include "eclipse.h"

class Sale;


class DishCities
{

protected:

	static void RowDraw   ( EclButton *button, bool highlighted, bool clicked );
	static void RowClick  ( EclButton *button );
	static void BackClick ( EclButton *button );

public:

	static bool IsDish ( char const *hardware );			// Needs a city
	static void Show ( Sale *sale );						// NULL = the one that is there moves
	static void Hide ();
	static bool Visible ();

};


#endif
