
/*

  Shop for gateways. Lists the models and sells the chosen one,
  either as a new gateway or in exchange for the old one.

  */

#ifndef _included_gatewayselectscreeninterface_h
#define _included_gatewayselectscreeninterface_h

#include "interface/remoteinterface/remoteinterfacescreen.h"

class GenericScreen;


class GatewaySelectScreenInterface : public RemoteInterfaceScreen
{

protected:

	static int baseOffset;

	int selected;									// Number of a kind of gateway
	bool exchange;								// The old gateway goes in part exchange
	int rows;										// Of the list, as many as the window has room for

public:

	GatewaySelectScreenInterface ( bool newexchange );
	~GatewaySelectScreenInterface ();

	int ScreenID () const;
	GenericScreen *GetComputerScreen ();

	bool IsVisible ();							// Not const, so the game never asks it
	virtual bool EscapeKeyPressed ();
	virtual bool ReturnKeyPressed ();

	virtual void Create ( ComputerScreen *newcs );
	virtual void Create ();
	virtual void Update ();
	virtual void Remove ();

	size_t GetGatewayPrice ( int kind, int &refund );
	void ShowGateway ( int kind );
	void CreateAreYouSure ();

protected:

	static void ScrollChange ( char const *scrollname, int newindex );

	static void BuyClick ( EclButton *pressed );
	static void BuyCancelClick ( EclButton *pressed );
	static void BuyConfirmClick ( EclButton *pressed );
	static void GatewayButtonClick ( EclButton *pressed );
	static void CloseClick ( EclButton *pressed );

	static void GatewayPictureDraw ( EclButton *which, bool highlighted, bool clicked );
	static void GatewayButtonDraw ( EclButton *which, bool highlighted, bool clicked );

};


#endif
