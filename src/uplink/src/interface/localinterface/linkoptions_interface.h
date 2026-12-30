/*

  Link Options Interface

	Colours of the links that the player highlights
	and of the links in missions

  */

#ifndef _included_linkoptionsinterface_h
#define _included_linkoptionsinterface_h


#include "interface/localinterface/localinterfacescreen.h"


class LinkOptionsInterface : public LocalInterfaceScreen
{

protected:

	int colour [3];									// Red, green and blue of the preview

protected:

	static void TitleClick      ( EclButton *button );
	static void ChangeClick     ( EclButton *button );
	static void CommitClick     ( EclButton *button );
	static void SetMissionClick ( EclButton *button );

	static void MiniTitleDraw ( EclButton *button, bool highlighted, bool clicked );
	static void SavedColour   ( EclButton *button, bool highlighted, bool clicked );
	static void MissionColour ( EclButton *button, bool highlighted, bool clicked );
	static void NewColour     ( EclButton *button, bool highlighted, bool clicked );

	static void UpdateValues ();

public:

	LinkOptionsInterface ();
	~LinkOptionsInterface ();

	void Create ();
	void Remove ();
	void Update ();
	bool IsVisible () const;

	int ScreenID () const;

};

#endif
