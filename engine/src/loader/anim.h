#pragma once
#include <loader/data.h>
#include <loader/gltf.h>


enum class AnimPath : std::uint8_t {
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
	NodeHandle node;
	AnimPath path;
	size_t samplerIdx = SIZE_MAX;
};


enum class AnimInterp : std::uint8_t {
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

struct AnimSampler {
	std::size_t inputAccessor;
	std::size_t outputAccessor;
	AnimInterp interpolation = AnimInterp::Linear;
};

struct AnimData {
	std::vector<AnimDataCh> anims;
	std::vector<AnimSampler> samplers;
};


void loadAnim(const Model& model, const std::vector<fastgltf::Animation>& anims) {
	std::vector<AnimData> scalix_anims;
	scalix_anims.reserve(anims.size());

	for (auto& anim: anims) {
		AnimData ad;
		
		// ===== sampler =====
		ad.samplers.reserve(anim.samplers.size());
		AnimSampler asml;
		for (auto& orig: anim.samplers) {
			asml.inputAccessor = orig.inputAccessor;
			asml.outputAccessor = orig.outputAccessor;

			#define X(t) case fastgltf::AnimationInterpolation::t: \
				asml.interpolation = AnimInterp::t; break;
			switch (orig.interpolation) {
				X(Linear)
				X(Step)
				X(CubicSpline)
			}
			#undef X

			ad.samplers.push_back(asml);
		}
		
		
		// ===== animation =====
		ad.anims.reserve(anim.channels.size());
		AnimDataCh adc;
		for (auto& ch: anim.channels) {

			if (!ch.nodeIndex) continue;
			adc.node = model.nodeHandles[ch.nodeIndex.value()];

			#define X(t) case fastgltf::AnimationPath::t: \
				adc.path = AnimPath::t; break;
			switch (ch.path) {
				X(Translation)
				X(Rotation)
				X(Scale)
				X(Weights)
			}
			#undef X
			adc.samplerIdx = ch.samplerIndex;

			ad.anims.push_back(adc);
		}

		scalix_anims.push_back(ad);
	}
}
