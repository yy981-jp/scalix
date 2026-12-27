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
	const size_t count = times.size();

	if (count < 2) {
		throw std::runtime_error("AnimSampler::findKeypoint(): insufficient keyframes");
	}

	// Playback state may have been reused with another sampler.
	if (ap.keypointIndex >= count - 1) {
		ap.keypointIndex = 0;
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

	if (getTime(ap.keypointIndex + 1) <= getTime(ap.keypointIndex)) {
		throw std::runtime_error("AnimSampler::findKeypoint(): keyframe times must be strictly increasing");
	}

	return ap.keypointIndex;
}


// CubicSplineのHermite基底。接線は時間でスケーリングして呼び出す。
static float hermite(
	float p0,
	float m0,
	float p1,
	float m1,
	float t
) {
	const float t2 = t * t;
	const float t3 = t2 * t;

	const float h00 = 2.0f * t3 - 3.0f * t2 + 1.0f;
	const float h10 = t3 - 2.0f * t2 + t;
	const float h01 = -2.0f * t3 + 3.0f * t2;
	const float h11 = t3 - t2;

	return h00 * p0 + h10 * m0 + h01 * p1 + h11 * m1;
}


float AnimSampler::calc_scalar(float t, AnimSamplerPlayback& ap) {
	if (times.empty()) throw std::runtime_error("AnimSampler::calc_scalar(): no keyframes");
	if (times.size() == 1) return get_scalar(0);

	switch (interpolation) {
		case AnimInterp::Step: {
			size_t keyPoint = findKeypoint(t, ap);
			return get_scalar(t < getTime(keyPoint + 1) ? keyPoint : keyPoint + 1);
		}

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
		}

		case AnimInterp::CubicSpline: {
			size_t keyPoint = findKeypoint(t, ap);

			float timeA = getTime(keyPoint);
			float timeB = getTime(keyPoint + 1);
			float dt = timeB - timeA;

			float alpha = std::clamp(
				(t - timeA) / dt,
				0.0f,
				1.0f
			);

			return hermite(
				get_scalar(keyPoint),
				outTangents[keyPoint] * dt,
				get_scalar(keyPoint + 1),
				inTangents[keyPoint + 1] * dt,
				alpha
			);
		}
	}

	throw std::runtime_error("AnimSampler::calc_scalar(): invalid interpolation");
}

vec3f AnimSampler::calc_vec3(float t, AnimSamplerPlayback& ap) {
	if (times.empty()) throw std::runtime_error("AnimSampler::calc_vec3(): no keyframes");
	if (times.size() == 1) return get_vec3(0);

	switch (interpolation) {
		case AnimInterp::Step: {
			size_t keyPoint = findKeypoint(t, ap);
			return get_vec3(t < getTime(keyPoint + 1) ? keyPoint : keyPoint + 1);
		}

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
		}

		case AnimInterp::CubicSpline: {
			size_t keyPoint = findKeypoint(t, ap);

			float timeA = getTime(keyPoint);
			float timeB = getTime(keyPoint + 1);
			float dt = timeB - timeA;

			float alpha = std::clamp(
				(t - timeA) / dt,
				0.0f,
				1.0f
			);

			const size_t offsetA = keyPoint * 3;
			const size_t offsetB = (keyPoint + 1) * 3;

			const vec3f a = get_vec3(keyPoint);
			const vec3f b = get_vec3(keyPoint + 1);

			return vec3f(
				hermite(a.x, outTangents[offsetA] * dt, b.x, inTangents[offsetB] * dt, alpha),
				hermite(a.y, outTangents[offsetA + 1] * dt, b.y, inTangents[offsetB + 1] * dt, alpha),
				hermite(a.z, outTangents[offsetA + 2] * dt, b.z, inTangents[offsetB + 2] * dt, alpha)
			);
		}
	}

	throw std::runtime_error("AnimSampler::calc_vec3(): invalid interpolation");
}

Quat AnimSampler::calc_quat(float t, AnimSamplerPlayback& ap) {
	if (times.empty()) throw std::runtime_error("AnimSampler::calc_quat(): no keyframes");
	if (times.size() == 1) return get_quat(0);

	switch (interpolation) {
		case AnimInterp::Step: {
			size_t keyPoint = findKeypoint(t, ap);
			return get_quat(t < getTime(keyPoint + 1) ? keyPoint : keyPoint + 1);
		}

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
		}

		case AnimInterp::CubicSpline: {
			size_t keyPoint = findKeypoint(t, ap);

			float timeA = getTime(keyPoint);
			float timeB = getTime(keyPoint + 1);
			float dt = timeB - timeA;

			float alpha = std::clamp(
				(t - timeA) / dt,
				0.0f,
				1.0f
			);

			const size_t offsetA = keyPoint * 4;
			const size_t offsetB = (keyPoint + 1) * 4;

			const Quat a = get_quat(keyPoint);
			const Quat b = get_quat(keyPoint + 1);

			Quat result(
				hermite(a.x, outTangents[offsetA] * dt, b.x, inTangents[offsetB] * dt, alpha),
				hermite(a.y, outTangents[offsetA + 1] * dt, b.y, inTangents[offsetB + 1] * dt, alpha),
				hermite(a.z, outTangents[offsetA + 2] * dt, b.z, inTangents[offsetB + 2] * dt, alpha),
				hermite(a.w, outTangents[offsetA + 3] * dt, b.w, inTangents[offsetB + 3] * dt, alpha)
			);

			result.normalize();
			return result;
		}
	}

	throw std::runtime_error("AnimSampler::calc_quat(): invalid interpolation");
}

std::span<const float> AnimSampler::calc_weights(float t, AnimSamplerPlayback& ap) {
	if (times.empty()) throw std::runtime_error("AnimSampler::calc_weights(): no keyframes");
	if (times.size() == 1) return get_weights(0);

	switch (interpolation) {
		case AnimInterp::Step: {
			size_t keyPoint = findKeypoint(t, ap);
			return get_weights(t < getTime(keyPoint + 1) ? keyPoint : keyPoint + 1);
		}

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
		}

		case AnimInterp::CubicSpline: {
			size_t keyPoint = findKeypoint(t, ap);

			float timeA = getTime(keyPoint);
			float timeB = getTime(keyPoint + 1);
			float dt = timeB - timeA;

			float alpha = std::clamp(
				(t - timeA) / dt,
				0.0f,
				1.0f
			);

			const auto& a = get_weights(keyPoint);
			const auto& b = get_weights(keyPoint + 1);
			const size_t offsetA = keyPoint * weightComponents;
			const size_t offsetB = (keyPoint + 1) * weightComponents;

			ap.buffer.resize(weightComponents);
			for (size_t i = 0; i < weightComponents; i++) {
				ap.buffer[i] = hermite(
					a[i],
					outTangents[offsetA + i] * dt,
					b[i],
					inTangents[offsetB + i] * dt,
					alpha
				);
			}

			return std::span<const float>{ap.buffer};
		}
	}

	throw std::runtime_error("AnimSampler::calc_weights(): invalid interpolation");
}


AnimSampler::Value AnimSampler::get(float t, AnimSamplerPlayback& ap) {
	switch (path) {
		case AnimPath::Translation: return calc_vec3(t,ap);
		case AnimPath::Rotation: return calc_quat(t,ap);
		case AnimPath::Scale: return calc_vec3(t,ap);
		case AnimPath::Weights: return calc_weights(t,ap);
	}

	throw std::runtime_error("AnimSampler::get(): invalid path");
}
