#ifndef _included_admininterface_h
#define _included_admininterface_h

/*

	Administration: what uses the memory of the gateway, which upgrades
	are switched on and what each gateway is used for

  */

#include "interface/localinterface/localinterfacescreen.h"

// ============================================================================


class AdminInterface : public LocalInterfaceScreen
{

protected:

	time_t lastupdate;

	static char const *sysUpgrades [8];			// Names, one for each bit

protected:

	static void TitleClick ( EclButton *button );
	static void MiniTitleDraw ( EclButton *button, bool highlighted, bool clicked );

	static void HUDClick     ( EclButton *button );
	static void SystemClick  ( EclButton *button );
	static void CountersClick ( EclButton *button );
	static void RamClick     ( EclButton *button );
	static void GatewayClick ( EclButton *button );

	static void LogClick         ( EclButton *button );
	static void ConsoleClick     ( EclButton *button );
	static void ToggleHUD        ( EclButton *button );
	static void ToggleSYS        ( EclButton *button );
	static void ToggleGatewayUse ( EclButton *button );

	void DisplayGateways ( size_t first, size_t end );

	void CreatePageOne ();
	void CreatePageTwo ();
	void CreateSubPageOne ();
	void CreateSubPageTwo ();
	void CreateSubPageThree ();

	void RemovePageOne ();
	void RemovePageTwo ();
	void RemoveSubPageOne ();
	void RemoveSubPageTwo ();
	void RemoveSubPageThree ();

	void UpdatePageOne ();
	void UpdatePageTwo ();
	void UpdateSubPageOne ();
	void UpdateSubPageTwo ();

public:

	AdminInterface ();
	~AdminInterface ();

	void Create ();
	void Remove ();
	void Update ();
	bool IsVisible () const;

	int ScreenID () const;

};

#endif
