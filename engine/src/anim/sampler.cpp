#include <anim/sampler.h>


// SOA keyframeへのアクセスはすべてinterfaceを用いる
float AnimSampler::getTime(size_t idx) const {
	return times[idx];
}

float AnimSampler::get_scalar(size_t idx) const {
	return values[idx];
}

vec3f AnimSampler::get_vec3(size_t idx) const {
	size_t offset = idx * 3;
	return vec3f(values[offset],values[offset+1],values[offset+2]);
}

Quat AnimSampler::get_quat(size_t idx) const {
	size_t offset = idx * 4;
	return Quat(values[offset],values[offset+1],values[offset+2],values[offset+3]);
}

std::span<const float> AnimSampler::get_weights(size_t idx) const {
	if (weightComponents < 0) throw std::runtime_error("AnimSampler::get_weights(): weightComponents");
	size_t offset = idx * weightComponents;
	return std::span<const float>{values.data() + offset, static_cast<size_t>(weightComponents)};
}

size_t AnimSampler::findKeypoint(float t, AnimSamplerPlayback& ap) const {
	const size_t count = keyframeSize;

	if (count < 2) {
		throw std::runtime_error("AnimSampler::findKeypoint(): insufficient keyframes");
	}

	// 先頭より前なら最初の区間
	if (t <= getTime(0)) {
		ap.keypointIndex = 0;
		return 0;
	}

	// 末尾以降なら最後の区間
	if (t >= getTime(count - 1)) {
		ap.keypointIndex = count - 2;
		return count - 2;
	}

	// 巻き戻しなどで現在のカーソルより前に移動した場合
	if (t < getTime(ap.keypointIndex)) {
		ap.keypointIndex = 0;
	}

	// 現在時刻を挟む区間まで進める
	while (ap.keypointIndex + 1 < count - 1 &&
		getTime(ap.keypointIndex + 1) <= t) {
		ap.keypointIndex++;
	}

	return ap.keypointIndex;
}


float AnimSampler::calc_scalar(float t, AnimSamplerPlayback& ap) {
	switch (interpolation) {
		case AnimInterp::Linear: {
			size_t keyPoint = findKeypoint(t, ap);

			float timeA = getTime(keyPoint);
			float timeB = getTime(keyPoint + 1);

			float alpha = std::clamp(
				(t - timeA) / (timeB - timeA),
				0.0f,
				1.0f
			);

			return std::lerp(
				get_scalar(keyPoint),
				get_scalar(keyPoint + 1),
				alpha
			);
		} break;
		
	}
}
vec3f AnimSampler::calc_vec3(float t, AnimSamplerPlayback& ap) {
	switch (interpolation) {
		case AnimInterp::Linear: {
			size_t keyPoint = findKeypoint(t, ap);

			float timeA = getTime(keyPoint);
			float timeB = getTime(keyPoint + 1);

			float alpha = std::clamp(
				(t - timeA) / (timeB - timeA),
				0.0f,
				1.0f
			);

			return vec3f::lerp(
				get_vec3(keyPoint),
				get_vec3(keyPoint + 1),
				alpha
			);
		} break;
		
	}
}
Quat AnimSampler::calc_quat(float t, AnimSamplerPlayback& ap) {
	switch (interpolation) {
		case AnimInterp::Linear: {
			size_t keyPoint = findKeypoint(t, ap);

			float timeA = getTime(keyPoint);
			float timeB = getTime(keyPoint + 1);

			float alpha = std::clamp(
				(t - timeA) / (timeB - timeA),
				0.0f,
				1.0f
			);

			return Quat::slerp(
				get_quat(keyPoint),
				get_quat(keyPoint + 1),
				alpha
			);
		} break;
		
	}
}
std::span<const float> AnimSampler::calc_weights(float t, AnimSamplerPlayback& ap) {
	switch (interpolation) {
		case AnimInterp::Linear: {
			size_t keyPoint = findKeypoint(t, ap);

			float timeA = getTime(keyPoint);
			float timeB = getTime(keyPoint + 1);

			float alpha = std::clamp(
				(t - timeA) / (timeB - timeA),
				0.0f,
				1.0f
			);

			const auto& a = get_weights(keyPoint);
			const auto& b = get_weights(keyPoint + 1);
			ap.buffer.resize(weightComponents);
			for (size_t i = 0; i < weightComponents; i++) {
				ap.buffer[i] = std::lerp(a[i],b[i],alpha);
			}
			return std::span<const float>{ap.buffer};
		} break;

	}
}


AnimSampler::Value AnimSampler::get(float t, AnimSamplerPlayback& ap) {
	switch (path) {
		case AnimPath::Translation: return calc_vec3(t,ap);
		case AnimPath::Rotation: return calc_quat(t,ap);
		case AnimPath::Scale: return calc_vec3(t,ap);
		case AnimPath::Weights: return calc_weights(t,ap);
	}
}
