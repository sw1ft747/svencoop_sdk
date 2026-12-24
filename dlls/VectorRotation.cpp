#include "extdll.h"
#include "util.h"
#include "VectorRotation.h"

static const double ROTATION_HALF_TURN = 180.0;

float RotationRadians(float degrees)
{
	return (float)((double)degrees / ROTATION_HALF_TURN * M_PI);
}

void RotateVectorX(Vector &vector, float radians)
{
	if (radians == 0.0f)
		return;

	float cosine = cosf(radians);
	float sine = sinf(radians);
	float x = vector.x;
	float z = vector.z;

	vector.x = x * cosine + z * sine;
	vector.z = z * cosine - x * sine;
}

void RotateVectorY(Vector &vector, float radians)
{
	if (radians == 0.0f)
		return;

	float cosine = cosf(radians);
	float sine = sinf(radians);
	float x = vector.x;
	float y = vector.y;

	vector.x = x * cosine - y * sine;
	vector.y = x * sine + y * cosine;
}

void RotateVectorZ(Vector &vector, float radians)
{
	if (radians == 0.0f)
		return;

	float cosine = cosf(radians);
	float sine = sinf(radians);
	float y = vector.y;
	float z = vector.z;

	vector.y = y * cosine - z * sine;
	vector.z = y * sine + z * cosine;
}

void UTIL_RotateVector(Vector *vector, const Vector &angles, const Vector &offset, bool reverse)
{
	if (!vector || vector->Length() == 0.0f)
		return;

	*vector = *vector - offset;

	if (reverse)
	{
		RotateVectorY(*vector, RotationRadians(angles.y));
		RotateVectorX(*vector, RotationRadians(angles.x));
		RotateVectorZ(*vector, RotationRadians(angles.z));
	}
	else
	{
		RotateVectorZ(*vector, RotationRadians(angles.z));
		RotateVectorX(*vector, RotationRadians(angles.x));
		RotateVectorY(*vector, RotationRadians(angles.y));
	}

	*vector = *vector + offset;
}

void UTIL_RotateVectorReverse(Vector *vector, const Vector &angles, const Vector &offset)
{
	UTIL_RotateVector(vector, angles, offset, true);
}
