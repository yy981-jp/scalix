#pragma once
#include <anim/def.h>


struct AnimSamplerPlayback {
	size_t keypointIndex = 0;
	std::vector<float> buffer;
};

// SOA keyframeへのアクセスはすべてinterfaceを用いる
class AnimSampler {
	size_t keyframeSize = 0;

	std::vector<float> times;
	std::vector<float> values;
	std::vector<float> inTangents; // require CublicSpline
	std::vector<float> outTangents; // require CublicSpline

	int weightComponents = -1; // require weights

	float getTime(size_t idx) const;
	float get_scalar(size_t idx) const;
	vec3f get_vec3(size_t idx) const;
	Quat get_quat(size_t idx) const;
	std::span<const float> get_weights(size_t idx) const;

	size_t findKeypoint(float t, AnimSamplerPlayback& ap) const;

	float calc_scalar(float t, AnimSamplerPlayback& ap);
	vec3f calc_vec3(float t, AnimSamplerPlayback& ap);
	Quat calc_quat(float t, AnimSamplerPlayback& ap);
	std::span<const float> calc_weights(float t, AnimSamplerPlayback& ap);

public:
	using Value = std::variant<float, vec3f, Quat, std::span<const float>>;

	AnimPath path;
	AnimInterp interpolation;

	void init(AnimPath i_path, AnimInterp i_interp, int weightComponentsLength = -1) {
		path = i_path;   interpolation = i_interp;
		weightComponents = weightComponentsLength;

		switch (path) {
			case AnimPath::Translation:
			case AnimPath::Scale:
				keyframeSize = 3;
				break;

			case AnimPath::Rotation:
				keyframeSize = 4;
				break;

			case AnimPath::Weights:
				if (weightComponentsLength <= 0)
					throw std::runtime_error("Invalid weight components length");

				keyframeSize = weightComponentsLength;
				break;
		}
	}

	void reserve(size_t size) {
		times.reserve(size);
		values.reserve(size * keyframeSize);

		if (interpolation == AnimInterp::CubicSpline) {
			inTangents.reserve(size * keyframeSize);
			outTangents.reserve(size * keyframeSize);
		}
	}

	void add(
		float time,
		std::span<const float> value,
		std::span<const float> inTang = {},
		std::span<const float> outTang = {}
	) {
		if (value.size() != keyframeSize)
			throw std::runtime_error("Invalid value size");

		if (interpolation == AnimInterp::CubicSpline) {
			if (inTang.size() != keyframeSize || outTang.size() != keyframeSize)
				throw std::runtime_error("AnimSampler(CubicSpline) requires tangent data");
		}

		times.push_back(time);
		values.insert(values.end(), value.begin(), value.end());

		if (interpolation == AnimInterp::CubicSpline) {
			inTangents.insert(inTangents.end(), inTang.begin(), inTang.end());
			outTangents.insert(outTangents.end(), outTang.begin(), outTang.end());
		}
	}

	Value get(float t, AnimSamplerPlayback& ap);
};


struct AnimData {
	std::vector<AnimDataCh> anims;
	std::vector<AnimSampler> samplers;
	StrHs name;
};

using Anim = std::vector<AnimData>;
