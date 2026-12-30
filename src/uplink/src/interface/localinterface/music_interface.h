#ifndef _included_musicinterface_h
#define _included_musicinterface_h

/*

	Music List: the songs of the playlist, and what plays now

  */

#include <time.h>

#include "interface/localinterface/localinterfacescreen.h"

// ============================================================================


class MusicInterface : public LocalInterfaceScreen
{

protected:

	time_t lastupdate;
	static int baseoffset;

protected:

	static int NumRows ();								// How many songs fit

	static void TitleClick	  ( EclButton *button );
	static void SongDraw	  ( EclButton *button, bool highlighted, bool clicked );
	static void SongClick	  ( EclButton *button );
	static void PreviousClick ( EclButton *button );
	static void NextClick	  ( EclButton *button );
	static void StopClick	  ( EclButton *button );
	static void VolumeDraw	  ( EclButton *button, bool highlighted, bool clicked );
	static void VolumeClick   ( EclButton *button );
	static void ScrollChange  ( char const *scrollname, int newindex );

	static void Refresh ();

public:

	MusicInterface ();
	~MusicInterface ();

	void Create ();
	void Remove ();
	void Update ();
	bool IsVisible () const;

	int ScreenID () const;

};

#endif
