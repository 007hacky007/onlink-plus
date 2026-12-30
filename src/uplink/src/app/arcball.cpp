#include <iostream>

#include "app/arcball.h"

#include "mmgr.h"


#define ARCBALL_EPSILON 1.0e-5


inline void ArcBall_t::_mapToSphere ( Point2fT const *NewPt, Vector3fT *NewVec ) const
{

	Point2fT TempPt = *NewPt;

	TempPt.s.X = ( TempPt.s.X * this->AdjustWidth ) - 1.0f;
	TempPt.s.Y = ( TempPt.s.Y * this->AdjustHeight ) - 1.0f;

	GLfloat length = ( TempPt.s.X * TempPt.s.X ) + ( TempPt.s.Y * TempPt.s.Y );

	if ( length > 1.0f ) {

		// Outside the ball

		GLfloat norm = 1.0f / sqrtf ( length );

		NewVec->s.X = TempPt.s.X * norm;
		NewVec->s.Y = TempPt.s.Y * norm;
		NewVec->s.Z = 0.0f;

	}
	else {

		NewVec->s.X = TempPt.s.X;
		NewVec->s.Y = TempPt.s.Y;
		NewVec->s.Z = sqrtf ( 1.0f - length );

	}

}

ArcBall_t::ArcBall_t ( GLfloat NewWidth, GLfloat NewHeight )
{

	this->StVec.s.X     =
	this->StVec.s.Y     =
	this->StVec.s.Z     =

	this->EnVec.s.X     =
	this->EnVec.s.Y     =
	this->EnVec.s.Z     = 0.0f;

	this->setBounds ( NewWidth, NewHeight );

}

void ArcBall_t::click ( Point2fT const *NewPt )
{

	this->_mapToSphere ( NewPt, &this->StVec );

}

void ArcBall_t::drag ( Point2fT const *NewPt, Quat4fT *NewRot )
{

	this->_mapToSphere ( NewPt, &this->EnVec );

	if ( NewRot ) {

		Vector3fT Perp;

		Vector3fCross ( &Perp, &this->StVec, &this->EnVec );

		if ( Vector3fLength ( &Perp ) > ARCBALL_EPSILON ) {

			NewRot->s.X = Perp.s.X;
			NewRot->s.Y = Perp.s.Y;
			NewRot->s.Z = Perp.s.Z;
			NewRot->s.W = Vector3fDot ( &this->StVec, &this->EnVec );

		}
		else {

			NewRot->s.X =
			NewRot->s.Y =
			NewRot->s.Z =
			NewRot->s.W = 0.0f;

		}

	}

}
