
/*

  Audio Options Screen
	Sound settings and the choice of the music

  */


#ifndef _included_audiooptionsinterface_h
#define _included_audiooptionsinterface_h

#include "eclipse.h"

#include "mainmenu/mainmenuscreen.h"

class AudioOptionsInterface : public MainMenuScreen
{

protected:

	char optionTYPE [16];

	static LList <char *> *coreSongs;							// Songs of the game, eg music/serenity.uni
	static DArray <char *> *userSongs;							// Files in the music folder of the user
	static int songcount;										// Songs switched on

protected:

	static void ApplyClick ( EclButton *button );
	static void ReturnToMainMenuClick ( EclButton *button );

	static void ToggleBoxDraw ( EclButton *button, bool highlighted, bool clicked );
	static void ToggleBoxClick ( EclButton *button );

	static void ChangeVolume ( EclButton *button );

	static void SongToggleClick ( EclButton *button );
	static void SongPresetClick ( EclButton *button );

	static LList <char *> *ListCoreSongs ();
	static DArray <char *> *ListUserSongs ();
	void activeSongs ();										// Counts the songs that are switched on

	void CreatePlaylistButtons ();

public:

	AudioOptionsInterface ();
	~AudioOptionsInterface ();

	void SetOptionTYPE ( char const *newtype );						// eg SOUND
	bool ChangeOptionValue ( char const *option, int newvalue );

	void Create ();
	void Remove ();
	void Update ();
	bool IsVisible () const;

	int  ScreenID () const;		

};


#endif

