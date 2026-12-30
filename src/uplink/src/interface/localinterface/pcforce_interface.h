#ifndef _included_pcforceinterface_h
#define _included_pcforceinterface_h

/*

	PC Force: breaks into the screens of a server and searches for its passwords

  */

#include "interface/localinterface/localinterfacescreen.h"
#include "world/vlocation.h"

// ============================================================================


class PcForceInterface : public LocalInterfaceScreen
{

protected:

	time_t lastupdate;
	static char remotehost [SIZE_VLOCATION_IP];		// Whose data the screen shows

protected:

	static void TitleClick        ( EclButton *button );
	static void PreviousPageClick ( EclButton *button );
	static void NextPageClick     ( EclButton *button );
	static void ClickHashButton   ( EclButton *button );

	static bool Needs ( char const *program );		// Tells the player that it is missing
	static void InjectLogin   ( EclButton *button );
	static void InjectMain    ( EclButton *button );
	static void InjectAdmin   ( EclButton *button );
	static void InjectConsole ( EclButton *button );
	static void AccessLogin   ( EclButton *button );
	static void AccessMain    ( EclButton *button );
	static void AccessAdmin   ( EclButton *button );
	static void AccessConsole ( EclButton *button );

	static void MiniTitleDraw ( EclButton *button, bool highlighted, bool clicked );
	static void DrawHashTitle ( EclButton *button, bool highlighted, bool clicked );

	void DisplayConstants ();
	void DisplayPageOne ();
	void DisplayPageTwo ();
	void RemoveConstants ();
	void RemovePageOne ();
	void RemovePageTwo ();
	void UpdatePageOne ( bool force );
	void UpdatePageTwo ( bool force );

public:

	PcForceInterface ();
	~PcForceInterface ();

	static bool Has ( char const *program );		// In the memory of the gateway


	void Create ();
	void Remove ();
	void Update ();
	bool IsVisible () const;

	int ScreenID () const;

};

#endif
