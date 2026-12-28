#pragma once
#include <core/nodeRegistry.h>


enum class AnimPath: uint8_t {
	/**
		* The values are the translation along the X, Y, and Z axes.
		*/
	Translation = 1,
	/**
		* The values are a quaternion in the order x, y, z, w where w is the scalar.
		*/
	Rotation = 2,
	/**
		* The values are scaling factors along the X, Y, and Z axes.
		*/
	Scale = 3,
	Weights = 4,
};

struct AnimDataCh {
	NodeId node;
	AnimPath path;
	size_t samplerIdx = SIZE_MAX;
};


enum class AnimInterp: uint8_t {
	/**
		* The animated values are linearly interpolated between keyframes. When targeting a
		* rotation, spherical linear interpolation (slerp) SHOULD be used to interpolate quaternions.
		*/
	Linear = 0,
	/**
		* The animated values remain constant to the output of the first keyframe, until the next
		* keyframe.
		*/
	Step = 1,
	/**
		* The animation’s interpolation is computed using a cubic spline with specified tangents.
		* The number of output elements MUST equal three times the number of input elements. For
		* each input element, the output stores three elements, an in-tangent, a spline vertex,
		* and an out-tangent.
		*/
	CubicSpline = 2,
};
