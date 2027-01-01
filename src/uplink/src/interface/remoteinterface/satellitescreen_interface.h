/*

  Satellite screen interface

	What somebody can do in a satellite after the login.  Its controls are on
	the left, and the time until it sets is always in sight

  */

#ifndef _included_satellitescreeninterface_h
#define _included_satellitescreeninterface_h

#include <string>
#include <vector>

#include "world/computer/computerscreen/genericscreen.h"

#include "interface/remoteinterface/remoteinterfacescreen.h"


class SatelliteScreenInterface : public RemoteInterfaceScreen
{

protected:

	int control;											// That is shown, a bit as in Satellites
	std::vector <std::string> parts;						// Its buttons
	std::string answer;										// To the last click, why it did not work
	int lastupdate;

protected:

	int Slot () const;
	static SatelliteScreenInterface *Shown ();

	void Show ( int newcontrol );
	void Hide ();
	void AddPart ( std::string const &name, int x, int y, int w, int h, char const *caption, char const *tooltip,
				   void (*draw) (EclButton *, bool, bool), void (*click) (EclButton *) );
	void SetText ( std::string const &name, std::string const &text );
	void UpdatePlaces ();
	void UpdateTexts ();

	static void TabDraw     ( EclButton *button, bool highlighted, bool clicked );
	static void TabClick    ( EclButton *button );
	static void PanelDraw   ( EclButton *button, bool highlighted, bool clicked );
	static void TextDraw    ( EclButton *button, bool highlighted, bool clicked );
	static void SetsDraw    ( EclButton *button, bool highlighted, bool clicked );
	static void MapDraw     ( EclButton *button, bool highlighted, bool clicked );
	static void MapClick    ( EclButton *button );
	static void PlaceDraw   ( EclButton *button, bool highlighted, bool clicked );
	static void PlaceClick  ( EclButton *button );
	static void PictureDraw ( EclButton *button, bool highlighted, bool clicked );
	static void TakeClick   ( EclButton *button );
	static void OrbitClick  ( EclButton *button );
	static void BurnClick   ( EclButton *button );
	static void BurnYes     ( EclButton *button );
	static void PowerDraw   ( EclButton *button, bool highlighted, bool clicked );
	static void PowerClick  ( EclButton *button );
	static void CloseClick  ( EclButton *button );

public:

	SatelliteScreenInterface ();

	void Create ( ComputerScreen *newcs );
	void Remove ();
	void Update ();
	bool IsVisible () const;

	bool EscapeKeyPressed ();

	int ScreenID () const;
	GenericScreen *GetComputerScreen () const;

};


#endif
