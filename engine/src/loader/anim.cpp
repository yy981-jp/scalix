#include <span>
#include <stdexcept>
#include <vector>
#include <cstdint>

#include <fastgltf/tools.hpp>

#include <def/fs.h>
#include <loader/anim.h>
#include <loader/gltf.h>


Anim parse(
	const fastgltf::Asset& asset,
	const std::vector<fastgltf::Animation>& anims
) {
	std::vector<AnimData> scalix_anims;
	scalix_anims.reserve(anims.size());

	for (const auto& anim: anims) {
		AnimData ad;

		// ===== sampler =====
		ad.samplers.resize(anim.samplers.size());

		// Sampler は Channel から Path が分かって初めて解析できる
		std::vector<bool> samplerInitialized(anim.samplers.size(), false);

		// 同じ Sampler が複数 Channel から参照される場合の整合性確認用
		struct SamplerUse {
			AnimPath path;
			size_t weightComponents;
		};
		std::vector<std::optional<SamplerUse>> samplerUses(anim.samplers.size());

		// ===== animation =====
		ad.anims.reserve(anim.channels.size());

		for (const auto& ch: anim.channels) {
			if (!ch.nodeIndex) continue;

			AnimDataCh adc;
			adc.node = *ch.nodeIndex;
			adc.samplerIdx = ch.samplerIndex;

			// Path
			switch (ch.path) {
				case fastgltf::AnimationPath::Translation:
					adc.path = AnimPath::Translation;
					break;

				case fastgltf::AnimationPath::Rotation:
					adc.path = AnimPath::Rotation;
					break;

				case fastgltf::AnimationPath::Scale:
					adc.path = AnimPath::Scale;
					break;

				case fastgltf::AnimationPath::Weights:
					adc.path = AnimPath::Weights;
					break;
			}

			// Weight components
			size_t weightComponents = 0;

			if (adc.path == AnimPath::Weights) {
				const auto& node = asset.nodes[adc.node];

				if (!node.meshIndex)
					throw std::runtime_error("Animation(Weights) requires a mesh");

				const auto& mesh = asset.meshes[*node.meshIndex];

				if (mesh.primitives.empty())
					throw std::runtime_error("Animation(Weights) requires mesh primitives");

				weightComponents = mesh.primitives.front().targets.size();

				for (const auto& primitive: mesh.primitives) {
					if (primitive.targets.size() != weightComponents)
						throw std::runtime_error("Inconsistent morph target count");
				}
			}

			// Sampler
			const size_t samplerIdx = ch.samplerIndex;

			if (samplerIdx >= anim.samplers.size())
				throw std::runtime_error("Invalid animation sampler index");

			const auto& orig = anim.samplers[samplerIdx];
			auto& asml = ad.samplers[samplerIdx];

			if (samplerInitialized[samplerIdx]) {
				const auto& use = *samplerUses[samplerIdx];

				if (use.path != adc.path || use.weightComponents != weightComponents)
					throw std::runtime_error("Incompatible animation sampler usage");
			}
			else {
				AnimInterp interpolation;

				switch (orig.interpolation) {
					case fastgltf::AnimationInterpolation::Linear:
						interpolation = AnimInterp::Linear;
						break;

					case fastgltf::AnimationInterpolation::Step:
						interpolation = AnimInterp::Step;
						break;

					case fastgltf::AnimationInterpolation::CubicSpline:
						interpolation = AnimInterp::CubicSpline;
						break;
				}

				asml.init(
					adc.path,
					interpolation,
					static_cast<int>(weightComponents)
				);

				// Input accessor
				const auto& input = asset.accessors[orig.inputAccessor];

				std::vector<float> times(input.count);

				fastgltf::copyFromAccessor<float>(
					asset, input, times.data()
				);

				// Output accessor
				const auto& outputAccessor = asset.accessors[orig.outputAccessor];

				const size_t valueComponents =
					adc.path == AnimPath::Translation || adc.path == AnimPath::Scale ? 3 :
					adc.path == AnimPath::Rotation ? 4 :
					weightComponents;

				const size_t outputComponents =
					fastgltf::getNumComponents(outputAccessor.type);

				if (outputComponents != (adc.path == AnimPath::Weights ? 1 : valueComponents))
					throw std::runtime_error("Invalid animation output accessor type");

				std::vector<float> output(
					outputAccessor.count * outputComponents
				);

				fastgltf::copyComponentsFromAccessor<float>(
					asset, outputAccessor, output.data()
				);

				const bool cubic = interpolation == AnimInterp::CubicSpline;
				const size_t stride = valueComponents * (cubic ? 3 : 1);

				if (output.size() != times.size() * stride)
					throw std::runtime_error("Invalid animation output accessor count");

				asml.reserve(times.size());

				for (size_t i = 0; i < times.size(); ++i) {
					const size_t base = i * stride;

					if (cubic) {
						asml.add(
							times[i],

							std::span<const float>(
								output.data() + base + valueComponents,
								valueComponents
							),

							std::span<const float>(
								output.data() + base,
								valueComponents
							),

							std::span<const float>(
								output.data() + base + valueComponents * 2,
								valueComponents
							)
						);
					}
					else {
						asml.add(
							times[i],
							std::span<const float>(
								output.data() + base,
								valueComponents
							)
						);
					}
				}

				samplerUses[samplerIdx] = SamplerUse{
					adc.path,
					weightComponents
				};

				samplerInitialized[samplerIdx] = true;
			}

			ad.anims.push_back(adc);
		}

		// ===== name =====
		ad.name = strsv().entry(anim.name);

		scalix_anims.push_back(std::move(ad));
	}

	return scalix_anims;
}
