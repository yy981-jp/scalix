#include <loader/anim.h>
#include <loader/gltf.h>
#include <def/fs.h>


// class AnimLoader {
// 	size_t hash = 0;
// 	std::vector<fastgltf::Animation> anims;

// public:
// 	void load(std::span<std::byte> bin) {
// 		fastgltf::Parser parser;

// 		std::ifstream ifs(path, std::ios::binary);
// 		if (!ifs) throw std::runtime_error("AnimLoader::load(): couldn't open file");
		
// 		size_t size = fs::file_size(path);
// 		std::vector<std::byte> buffer;

// 		if (!ifs.read(reinterpret_cast<char*>(buffer.data()),
// 					  static_cast<std::streamsize>(size))) {
// 			throw std::runtime_error("Failed while reading file: " + path.string());
// 		}

// 		std::string_view sv(reinterpret_cast<const char*>(buffer.data()),buffer.size());
// 		hash = std::hash<std::string_view>{}(sv);

// 		auto data = fastgltf::GltfDataBuffer::FromSpan(buffer);
// 		if (data.error() != fastgltf::Error::None) {
// 			throw std::runtime_error("AnimLoader::load(): vrma load error");
// 		}

// 		// 2. Parse as GLB (VRMA files are distributed as GLB containers)
// 		auto asset = parser.loadGltfBinary(
// 			data.get(), 
// 			path.parent_path(), 
// 			fastgltf::Options::None
// 		);
// 		anims = asset->animations;
// 	}


// };



Anim parse(std::vector<fastgltf::Animation> anims) {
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
			adc.node = ch.nodeIndex.value();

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


		// ===== name =====
		ad.name = strsv().entry(anim.name);

		scalix_anims.push_back(ad);
	}

	return scalix_anims;
}
