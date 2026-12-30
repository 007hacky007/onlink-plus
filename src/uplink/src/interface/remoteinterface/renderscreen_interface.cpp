
#include <GL/gl.h>
#include <GL/glu.h>

#include "eclipse.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/opengl.h"

#include "options/options.h"

#include "interface/interface.h"
#include "interface/remoteinterface/renderscreen_interface.h"

#include "mmgr.h"


static inline Vector3fT Corner ( float x, float y, float z )
{

	Vector3fT v;
	v.s.X = x;
	v.s.Y = y;
	v.s.Z = z;
	return v;

}

int RenderScreenInterface::m_selected = 0;
bool RenderScreenInterface::m_mouseDown = false;

ArcBall_t RenderScreenInterface::m_arcs [RENDER_NUMCUBES] = { ArcBall_t ( 256.0f, 200.0f ), ArcBall_t ( 256.0f, 200.0f ) };

Vector3fT RenderScreenInterface::m_vertices [24] = {

	Corner (  1,  1, -1 ), Corner ( -1,  1, -1 ), Corner ( -1,  1,  1 ), Corner (  1,  1,  1 ),		// Top
	Corner (  1,  1,  1 ), Corner ( -1,  1,  1 ), Corner ( -1, -1,  1 ), Corner (  1, -1,  1 ),		// Front
	Corner (  1,  1,  1 ), Corner ( -1,  1,  1 ), Corner ( -1, -1,  1 ), Corner (  1, -1,  1 ),		// Front again
	Corner (  1, -1, -1 ), Corner ( -1, -1, -1 ), Corner ( -1,  1, -1 ), Corner (  1,  1, -1 ),		// Back
	Corner ( -1,  1,  1 ), Corner ( -1,  1, -1 ), Corner ( -1, -1, -1 ), Corner ( -1, -1,  1 ),		// Left
	Corner (  1,  1, -1 ), Corner (  1,  1,  1 ), Corner (  1, -1,  1 ), Corner (  1, -1, -1 )		// Right

};

Matrix4fT RenderScreenInterface::m_rotation [RENDER_NUMCUBES] = {
	{ { 1, 0, 0, 0,  0, 1, 0, 0,  0, 0, 1, 0,  0, 0, 0, 1 } },
	{ { 1, 0, 0, 0,  0, 1, 0, 0,  0, 0, 1, 0,  0, 0, 0, 1 } }
};

Matrix3fT RenderScreenInterface::m_prevRot [RENDER_NUMCUBES] = {
	{ { 1, 0, 0,  0, 1, 0,  0, 0, 1 } },
	{ { 1, 0, 0,  0, 1, 0,  0, 0, 1 } }
};

Matrix3fT RenderScreenInterface::m_curRot [RENDER_NUMCUBES] = {
	{ { 1, 0, 0,  0, 1, 0,  0, 0, 1 } },
	{ { 1, 0, 0,  0, 1, 0,  0, 0, 1 } }
};


RenderScreenInterface::RenderScreenInterface ()
{
}

RenderScreenInterface::~RenderScreenInterface ()
{
}

void RenderScreenInterface::NextClick ( EclButton *button )
{

	++m_selected;
	if ( m_selected >= RENDER_NUMCUBES ) m_selected = 0;

}

void RenderScreenInterface::BoxUp ( EclButton *button )
{

	m_mouseDown = false;

}

void RenderScreenInterface::BoxDown ( EclButton *button )
{

	Point2fT mouse;
	mouse.s.X = (float) get_mouseX () - (float) button->x;
	mouse.s.Y = (float) -get_mouseY () + (float) button->y + (float) button->height;

	m_mouseDown = true;
	m_prevRot [m_selected] = m_curRot [m_selected];
	m_arcs [m_selected].click ( &mouse );

}

void RenderScreenInterface::BoxMove ( EclButton *button )
{

	if ( !m_mouseDown ) return;

	Point2fT mouse;
	mouse.s.X = (float) get_mouseX () - (float) button->x;
	mouse.s.Y = (float) -get_mouseY () + (float) button->y + (float) button->height;

	Quat4fT turn;
	m_arcs [m_selected].drag ( &mouse, &turn );
	m_arcs [m_selected].drag ( &mouse, &turn );

	Matrix3fT now;
	Matrix3fSetRotationFromQuat4f ( &now, &turn );
	Matrix3fMulMatrix3f ( &now, &m_prevRot [m_selected] );
	m_curRot [m_selected] = now;
	Matrix4fSetRotationFromMatrix3f ( &m_rotation [m_selected], &m_curRot [m_selected] );

}

void RenderScreenInterface::Render ( EclButton *button, bool highlighted, bool clicked )
{

	int matrixmode;
	glGetIntegerv ( GL_MATRIX_MODE, &matrixmode );

	glMatrixMode ( GL_PROJECTION );
	glPushMatrix ();
	glLoadIdentity ();
	gluPerspective ( 45.0f, (float) button->width / (float) button->height, 1.0f, 400.0f );

	int screenheight = app->GetOptions ()->GetOptionValue ( "graphics_screenheight" );
	int screenwidth = app->GetOptions ()->GetOptionValue ( "graphics_screenwidth" );

	glScissor ( button->x, screenheight - (button->y + button->height), button->width, button->height );
	glViewport ( button->x, screenheight - (button->y + button->height), button->width, button->height );
	glEnable ( GL_SCISSOR_TEST );

	glMatrixMode ( GL_MODELVIEW );
	glPushMatrix ();
	glClear ( GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT );
	glLoadIdentity ();

	glColor3f ( 1.0f, 1.0f, 1.0f );
	glEnable ( GL_DEPTH_TEST );
	glEnableClientState ( GL_VERTEX_ARRAY );

	for ( int i = 0; i < RENDER_NUMCUBES; ++i ) {

		glLoadIdentity ();
		glTranslatef ( i * 4.0f - 2.0f, 0.0f, -10.0f );
		glMultMatrixf ( m_rotation [i].M );

		for ( int side = 0; side < 6; ++side ) {

			glVertexPointer ( 3, GL_FLOAT, 0, &m_vertices [side * 4] );

			if ( m_selected == i ) {

				glColor4f ( 0.0f, 0.0f, 1.0f, 0.34f );
				glEnable ( GL_BLEND );
				glDisable ( GL_DEPTH_TEST );
				glBlendFunc ( GL_SRC_ALPHA, GL_ONE );
				glDrawArrays ( GL_QUADS, 0, 4 );
				glDisable ( GL_BLEND );
				glEnable ( GL_DEPTH_TEST );
				glColor3f ( 1.0f, 1.0f, 1.0f );

			}

			glDrawArrays ( GL_LINE_LOOP, 0, 4 );

		}

	}

	glDisableClientState ( GL_VERTEX_ARRAY );
	glDisable ( GL_DEPTH_TEST );
	glDisable ( GL_SCISSOR_TEST );

	glMatrixMode ( GL_MODELVIEW );
	glPopMatrix ();
	glMatrixMode ( GL_PROJECTION );
	glViewport ( 0, 0, screenwidth, screenheight );
	glPopMatrix ();
	glMatrixMode ( matrixmode );

}

void RenderScreenInterface::Create ( ComputerScreen *newcs )
{

	UplinkAssert (newcs);
	cs = newcs;

	if ( !IsVisible () ) {

		EclRegisterButton ( 20, 40, 256, 200, "", "", "render_box" );
		EclRegisterButtonCallbacks ( "render_box", Render, BoxUp, BoxDown, BoxMove );
		EclRegisterButton ( 20, 250, 45, 10, "Next", "Select next cube", "render_next" );
		EclRegisterButtonCallback ( "render_next", NextClick );

	}

}

void RenderScreenInterface::Remove ()
{

	EclRemoveButton ( "render_box" );
	EclRemoveButton ( "render_next" );

}
