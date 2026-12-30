/*

  ArcBall

	Turns a ball with the mouse.

  */

#ifndef _included_arcball_h
#define _included_arcball_h

// ============================================================================

#include <assert.h>
#include <math.h>

#include <GL/gl.h>


struct Tuple2f_t { union { struct { GLfloat X, Y; } s; GLfloat T [2]; }; };
struct Tuple3f_t { union { struct { GLfloat X, Y, Z; } s; GLfloat T [3]; }; };
struct Tuple4f_t { union { struct { GLfloat X, Y, Z, W; } s; GLfloat T [4]; }; };

typedef Tuple2f_t Point2fT;
typedef Tuple3f_t Vector3fT;
typedef Tuple4f_t Quat4fT;

union Matrix3f_t { struct { GLfloat XX, XY, XZ, YX, YY, YZ, ZX, ZY, ZZ; } s; GLfloat M [9]; };
union Matrix4f_t { struct { GLfloat XX, XY, XZ, XW, YX, YY, YZ, YW, ZX, ZY, ZZ, ZW, TX, TY, TZ, TW; } s; GLfloat M [16]; };

typedef Matrix3f_t Matrix3fT;
typedef Matrix4f_t Matrix4fT;


inline void Vector3fCross ( Vector3fT *result, Vector3fT const *v1, Vector3fT const *v2 )
{

	Vector3fT cross;

	cross.s.X = v1->s.Y * v2->s.Z - v1->s.Z * v2->s.Y;
	cross.s.Y = v1->s.Z * v2->s.X - v1->s.X * v2->s.Z;
	cross.s.Z = v1->s.X * v2->s.Y - v1->s.Y * v2->s.X;

	*result = cross;

}

inline GLfloat Vector3fDot ( Vector3fT const *v1, Vector3fT const *v2 )
{

	return v1->s.X * v2->s.X + v1->s.Y * v2->s.Y + v1->s.Z * v2->s.Z;

}

inline GLfloat Vector3fLengthSquared ( Vector3fT const *v )
{

	return v->s.X * v->s.X + v->s.Y * v->s.Y + v->s.Z * v->s.Z;

}

inline GLfloat Vector3fLength ( Vector3fT const *v )
{

	return sqrtf ( Vector3fLengthSquared ( v ) );

}


// Matrices for turning ==================================================

inline void Matrix3fSetRotationFromQuat4f ( Matrix3fT *m, Quat4fT const *q )
{

	GLfloat n = (q->s.X * q->s.X) + (q->s.Y * q->s.Y) + (q->s.Z * q->s.Z) + (q->s.W * q->s.W);
	GLfloat s = ( n > 0.0f ) ? (2.0f / n) : 0.0f;

	GLfloat xs = q->s.X * s,  ys = q->s.Y * s,  zs = q->s.Z * s;
	GLfloat wx = q->s.W * xs, wy = q->s.W * ys, wz = q->s.W * zs;
	GLfloat xx = q->s.X * xs, xy = q->s.X * ys, xz = q->s.X * zs;
	GLfloat yy = q->s.Y * ys, yz = q->s.Y * zs, zz = q->s.Z * zs;

	m->s.XX = 1.0f - (yy + zz); m->s.YX =         xy - wz;  m->s.ZX =         xz + wy;
	m->s.XY =         xy + wz;  m->s.YY = 1.0f - (xx + zz); m->s.ZY =         yz - wx;
	m->s.XZ =         xz - wy;  m->s.YZ =         yz + wx;  m->s.ZZ = 1.0f - (xx + yy);

}

inline void Matrix3fMulMatrix3f ( Matrix3fT *m, Matrix3fT const *by )
{

	Matrix3fT result;

	result.M [0] = (m->M [0] * by->M [0]) + (m->M [3] * by->M [1]) + (m->M [6] * by->M [2]);
	result.M [1] = (m->M [1] * by->M [0]) + (m->M [4] * by->M [1]) + (m->M [7] * by->M [2]);
	result.M [2] = (m->M [2] * by->M [0]) + (m->M [5] * by->M [1]) + (m->M [8] * by->M [2]);
	result.M [3] = (m->M [0] * by->M [3]) + (m->M [3] * by->M [4]) + (m->M [6] * by->M [5]);
	result.M [4] = (m->M [1] * by->M [3]) + (m->M [4] * by->M [4]) + (m->M [7] * by->M [5]);
	result.M [5] = (m->M [2] * by->M [3]) + (m->M [5] * by->M [4]) + (m->M [8] * by->M [5]);
	result.M [6] = (m->M [0] * by->M [6]) + (m->M [3] * by->M [7]) + (m->M [6] * by->M [8]);
	result.M [7] = (m->M [1] * by->M [6]) + (m->M [4] * by->M [7]) + (m->M [7] * by->M [8]);
	result.M [8] = (m->M [2] * by->M [6]) + (m->M [5] * by->M [7]) + (m->M [8] * by->M [8]);

	*m = result;

}

inline void Matrix4fSetRotationFromMatrix3f ( Matrix4fT *m, Matrix3fT const *rot )		// Keeps the scale
{

	GLfloat scale = sqrtf ( ( (m->s.XX * m->s.XX) + (m->s.XY * m->s.XY) + (m->s.XZ * m->s.XZ) +
							  (m->s.YX * m->s.YX) + (m->s.YY * m->s.YY) + (m->s.YZ * m->s.YZ) +
							  (m->s.ZX * m->s.ZX) + (m->s.ZY * m->s.ZY) + (m->s.ZZ * m->s.ZZ) ) / 3.0f );

	m->s.XX = rot->s.XX * scale; m->s.YX = rot->s.YX * scale; m->s.ZX = rot->s.ZX * scale;
	m->s.XY = rot->s.XY * scale; m->s.YY = rot->s.YY * scale; m->s.ZY = rot->s.ZY * scale;
	m->s.XZ = rot->s.XZ * scale; m->s.YZ = rot->s.YZ * scale; m->s.ZZ = rot->s.ZZ * scale;

}


class ArcBall_t
{

protected:

	Vector3fT StVec;							// Where the mouse was pressed
	Vector3fT EnVec;							// Where it is now
	GLfloat AdjustWidth;
	GLfloat AdjustHeight;

	inline void _mapToSphere ( Point2fT const *NewPt, Vector3fT *NewVec ) const;

public:

	ArcBall_t ( GLfloat NewWidth, GLfloat NewHeight );
	~ArcBall_t () {}

	inline void setBounds ( GLfloat NewWidth, GLfloat NewHeight )
	{
		assert ( (NewWidth > 1.0f) && (NewHeight > 1.0f) );

		this->AdjustWidth = 1.0f / ( ( NewWidth - 1.0f ) * 0.5f );
		this->AdjustHeight = 1.0f / ( ( NewHeight - 1.0f ) * 0.5f );
	}

	void click ( Point2fT const *NewPt );
	void drag ( Point2fT const *NewPt, Quat4fT *NewRot );

};

#endif
