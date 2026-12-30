
/*

  Two cubes that can be turned with the mouse. No computer shows them.

  */

#ifndef _included_renderscreeninterface_h
#define _included_renderscreeninterface_h

#include "app/arcball.h"

#include "interface/remoteinterface/remoteinterfacescreen.h"

#define RENDER_NUMCUBES		2


class RenderScreenInterface : public RemoteInterfaceScreen
{

protected:

	static int m_selected;
	static bool m_mouseDown;

	static ArcBall_t m_arcs [RENDER_NUMCUBES];
	static Vector3fT m_vertices [24];							// Four for each side

	static Matrix4fT m_rotation [RENDER_NUMCUBES];
	static Matrix3fT m_prevRot [RENDER_NUMCUBES];				// When the button went down
	static Matrix3fT m_curRot [RENDER_NUMCUBES];

protected:

	static void Render ( EclButton *button, bool highlighted, bool clicked );

	static void BoxUp ( EclButton *button );
	static void BoxDown ( EclButton *button );
	static void BoxMove ( EclButton *button );
	static void NextClick ( EclButton *button );

public:

	RenderScreenInterface ();
	~RenderScreenInterface ();

	void Create ( ComputerScreen *newcs );
	void Remove ();

};


#endif
