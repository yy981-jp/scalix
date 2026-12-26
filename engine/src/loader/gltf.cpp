#include <loader/gltf.h>

#include <fastgltf/tools.hpp>
#include <bx/math.h>

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <cstring>
#include <limits>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>


namespace {

using ByteSpan = std::span<const std::byte>;

constexpr std::uint32_t glbMagic = 0x46546C67;
constexpr std::uint32_t glbJsonChunk = 0x4E4F534A;

std::uint32_t readU32LE(ByteSpan bytes, std::size_t offset) {
	if (offset > bytes.size() || bytes.size() - offset < 4)
		throw std::runtime_error("truncated GLB header");

	return
		static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[offset])) |
		(static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[offset + 1])) << 8) |
		(static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[offset + 2])) << 16) |
		(static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[offset + 3])) << 24);
}

json parseGltfJson(ByteSpan bytes, GltfType type) {
	if (bytes.empty())
		throw std::runtime_error("glTF file is empty");

	if (type == GltfType::ascii) {
		const auto* begin = reinterpret_cast<const char*>(bytes.data());
		return json::parse(begin, begin + bytes.size());
	}

	if (type != GltfType::binary)
		throw std::runtime_error("invalid glTF file type");
	if (bytes.size() < 20 || readU32LE(bytes, 0) != glbMagic)
		throw std::runtime_error("invalid GLB header");

	const std::uint32_t version = readU32LE(bytes, 4);
	const std::uint32_t declaredLength = readU32LE(bytes, 8);
	if (version != 2 || declaredLength != bytes.size())
		throw std::runtime_error("unsupported or invalid GLB header");

	std::size_t offset = 12;
	while (offset < bytes.size()) {
		if (bytes.size() - offset < 8)
			throw std::runtime_error("truncated GLB chunk header");

		const std::size_t chunkLength = readU32LE(bytes, offset);
		const std::uint32_t chunkType = readU32LE(bytes, offset + 4);
		offset += 8;

		if (chunkLength > bytes.size() - offset)
			throw std::runtime_error("GLB chunk exceeds file bounds");

		if (chunkType == glbJsonChunk) {
			const auto* begin = reinterpret_cast<const char*>(bytes.data() + offset);
			return json::parse(begin, begin + chunkLength);
		}

		offset += chunkLength;
	}

	throw std::runtime_error("GLB has no JSON chunk");
}

[[noreturn]] void throwFastgltfError(const char* operation, fastgltf::Error error) {
	throw std::runtime_error(
		std::string(operation) + ": " +
		std::string(fastgltf::getErrorName(error)) + ": " +
		std::string(fastgltf::getErrorMessage(error))
	);
}

ByteSpan getImageBytes(const fastgltf::Asset& asset, const fastgltf::Image& image) {
	return std::visit(fastgltf::visitor {
		[](const fastgltf::sources::Array& source) -> ByteSpan {
			return { source.bytes.data(), source.bytes.size() };
		},
		[](const fastgltf::sources::Vector& source) -> ByteSpan {
			return { source.bytes.data(), source.bytes.size() };
		},
		[](const fastgltf::sources::ByteView& source) -> ByteSpan {
			return source.bytes;
		},
		[&](const fastgltf::sources::BufferView& source) -> ByteSpan {
			return fastgltf::DefaultBufferDataAdapter{}(asset, source.bufferViewIndex);
		},
		[](const auto&) -> ByteSpan {
			return {};
		}
	}, image.data);
}

std::optional<std::size_t> getTextureImageIndex(const fastgltf::Texture& texture) {
	if (texture.imageIndex.has_value())
		return texture.imageIndex.value();
	if (texture.basisuImageIndex.has_value())
		return texture.basisuImageIndex.value();
	if (texture.webpImageIndex.has_value())
		return texture.webpImageIndex.value();
	if (texture.avifImageIndex.has_value())
		return texture.avifImageIndex.value();
	if (texture.ddsImageIndex.has_value())
		return texture.ddsImageIndex.value();
	return std::nullopt;
}

std::vector<std::uint8_t> decodeImageRGBA(ByteSpan bytes, int& width, int& height) {
	if (bytes.empty())
		throw std::runtime_error("image has no loaded data");

	SDL_IOStream* io = SDL_IOFromConstMem(bytes.data(), bytes.size());
	if (!io)
		throw std::runtime_error(std::string("SDL_IOFromConstMem failed: ") + SDL_GetError());

	std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> decoded(
		IMG_Load_IO(io, true),
		&SDL_DestroySurface
	);
	if (!decoded)
		throw std::runtime_error(std::string("IMG_Load_IO failed: ") + SDL_GetError());

	std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> rgba(
		SDL_ConvertSurface(decoded.get(), SDL_PIXELFORMAT_RGBA32),
		&SDL_DestroySurface
	);
	if (!rgba)
		throw std::runtime_error(std::string("SDL_ConvertSurface failed: ") + SDL_GetError());

	if (rgba->w <= 0 || rgba->h <= 0 ||
		rgba->w > std::numeric_limits<std::uint16_t>::max() ||
		rgba->h > std::numeric_limits<std::uint16_t>::max()) {
		throw std::runtime_error("decoded image has unsupported dimensions");
	}

	const std::size_t w = static_cast<std::size_t>(rgba->w);
	const std::size_t h = static_cast<std::size_t>(rgba->h);
	if (w > std::numeric_limits<std::size_t>::max() / 4 ||
		h > std::numeric_limits<std::size_t>::max() / (w * 4) ||
		w * h * 4 > std::numeric_limits<std::uint32_t>::max()) {
		throw std::runtime_error("decoded image size overflow");
	}

	const std::size_t rowBytes = w * 4;
	if (rgba->pitch < 0 || static_cast<std::size_t>(rgba->pitch) < rowBytes)
		throw std::runtime_error("decoded image has an invalid row pitch");

	std::vector<std::uint8_t> pixels(rowBytes * h);
	const auto* source = static_cast<const std::uint8_t*>(rgba->pixels);
	for (std::size_t y = 0; y < h; ++y) {
		std::memcpy(
			pixels.data() + y * rowBytes,
			source + y * static_cast<std::size_t>(rgba->pitch),
			rowBytes
		);
	}

	width = rgba->w;
	height = rgba->h;
	return pixels;
}

} // namespace


const fastgltf::Accessor& GltfLoader::checkedAccessor(std::size_t index) const {
	if (index >= model.accessors.size())
		throw std::runtime_error("invalid accessor index");

	const auto& accessor = model.accessors[index];
	const fastgltf::Error error = fastgltf::validateAccessorBounds(model, accessor);
	if (error != fastgltf::Error::None)
		throwFastgltfError("invalid accessor bounds", error);

	return accessor;
}


template<typename T>
T GltfLoader::readAccessorElement(
	const fastgltf::Accessor& accessor, std::size_t index) const {
	if (index >= accessor.count)
		throw std::runtime_error("accessor element index out of range");

	return fastgltf::getAccessorElement<T>(model, accessor, index);
}


std::uint32_t GltfLoader::readIndex(
	const fastgltf::Accessor& accessor, std::size_t index) const {
	if (accessor.type != fastgltf::AccessorType::Scalar || accessor.normalized)
		throw std::runtime_error("indices accessor must be a non-normalized SCALAR");

	switch (accessor.componentType) {
	case fastgltf::ComponentType::UnsignedByte:
		return readAccessorElement<std::uint8_t>(accessor, index);
	case fastgltf::ComponentType::UnsignedShort:
		return readAccessorElement<std::uint16_t>(accessor, index);
	case fastgltf::ComponentType::UnsignedInt:
		return readAccessorElement<std::uint32_t>(accessor, index);
	default:
		throw std::runtime_error("indices must use an unsigned integer component type");
	}
}


void GltfLoader::parseMesh(NodeId nodeId) {
	const std::size_t nodeIndex = static_cast<std::uint32_t>(nodeId);
	if (nodeIndex >= model.nodes.size())
		throw std::runtime_error("invalid node index while parsing mesh");

	const auto& node = model.nodes[nodeIndex];
	if (!node.meshIndex.has_value() || *node.meshIndex >= model.meshes.size())
		throw std::runtime_error("invalid mesh index on node");

	const auto& gltfMesh = model.meshes[*node.meshIndex];
	if (gltfMesh.primitives.empty())
		throw std::runtime_error("mesh has no primitives");

	for (const auto& primitive : gltfMesh.primitives) {
		if (primitive.type != fastgltf::PrimitiveType::Triangles)
			throw std::runtime_error("only TRIANGLES supported");

		const auto positionIt = primitive.findAttribute("POSITION");
		if (positionIt == primitive.attributes.end())
			throw std::runtime_error("primitive has no POSITION attribute");

		const auto& position = checkedAccessor(positionIt->accessorIndex);
		if (position.type != fastgltf::AccessorType::Vec3 ||
			position.componentType != fastgltf::ComponentType::Float ||
			position.normalized) {
			throw std::runtime_error("POSITION must be a non-normalized FLOAT VEC3");
		}
		if (position.count == 0)
			throw std::runtime_error("POSITION accessor count must be greater than zero");

		constexpr std::size_t maxU16VertexCount =
			static_cast<std::size_t>(std::numeric_limits<std::uint16_t>::max()) + 1u;
		if (position.count > maxU16VertexCount)
			throw std::runtime_error("mesh exceeds 16-bit index capacity");

		const auto normalIt = primitive.findAttribute("NORMAL");
		const auto uvIt = primitive.findAttribute("TEXCOORD_0");
		const auto jointsIt = primitive.findAttribute("JOINTS_0");
		const auto weightsIt = primitive.findAttribute("WEIGHTS_0");

		const bool hasNormal = normalIt != primitive.attributes.end();
		const bool hasUv = uvIt != primitive.attributes.end();
		const bool hasJoints = jointsIt != primitive.attributes.end();
		const bool hasWeights = weightsIt != primitive.attributes.end();

		if (hasJoints != hasWeights)
			throw std::runtime_error("JOINTS_0 and WEIGHTS_0 must be provided together");

		const fastgltf::Accessor* normal = nullptr;
		const fastgltf::Accessor* uv = nullptr;
		const fastgltf::Accessor* joints = nullptr;
		const fastgltf::Accessor* weights = nullptr;

		if (hasNormal) {
			normal = &checkedAccessor(normalIt->accessorIndex);
			if (normal->type != fastgltf::AccessorType::Vec3 ||
				normal->componentType != fastgltf::ComponentType::Float ||
				normal->normalized || normal->count != position.count) {
				throw std::runtime_error("NORMAL must be a matching FLOAT VEC3 accessor");
			}
		}

		if (hasUv) {
			uv = &checkedAccessor(uvIt->accessorIndex);
			if (uv->type != fastgltf::AccessorType::Vec2 ||
				uv->componentType != fastgltf::ComponentType::Float ||
				uv->normalized || uv->count != position.count) {
				throw std::runtime_error("TEXCOORD_0 must be a matching FLOAT VEC2 accessor");
			}
		}

		if (hasJoints) {
			joints = &checkedAccessor(jointsIt->accessorIndex);
			if (joints->type != fastgltf::AccessorType::Vec4 ||
				(joints->componentType != fastgltf::ComponentType::UnsignedByte &&
				 joints->componentType != fastgltf::ComponentType::UnsignedShort) ||
				joints->normalized || joints->count != position.count) {
				throw std::runtime_error(
					"JOINTS_0 must be a matching non-normalized UBYTE/USHORT VEC4 accessor"
				);
			}

			weights = &checkedAccessor(weightsIt->accessorIndex);
			const bool floatWeights =
				weights->componentType == fastgltf::ComponentType::Float && !weights->normalized;
			const bool normalizedIntegerWeights =
				(weights->componentType == fastgltf::ComponentType::UnsignedByte ||
				 weights->componentType == fastgltf::ComponentType::UnsignedShort) &&
				weights->normalized;
			if (weights->type != fastgltf::AccessorType::Vec4 ||
				(!floatWeights && !normalizedIntegerWeights) ||
				weights->count != position.count) {
				throw std::runtime_error(
					"WEIGHTS_0 must be a matching FLOAT or normalized UBYTE/USHORT VEC4 accessor"
				);
			}
		}

		std::vector<std::uint16_t> indices;
		if (primitive.indicesAccessor.has_value()) {
			const auto& indexAccessor = checkedAccessor(*primitive.indicesAccessor);
			if (indexAccessor.type != fastgltf::AccessorType::Scalar ||
				indexAccessor.normalized ||
				(indexAccessor.componentType != fastgltf::ComponentType::UnsignedByte &&
				 indexAccessor.componentType != fastgltf::ComponentType::UnsignedShort &&
				 indexAccessor.componentType != fastgltf::ComponentType::UnsignedInt)) {
				throw std::runtime_error(
					"indices must use a non-normalized unsigned SCALAR accessor"
				);
			}
			if (indexAccessor.count % 3 != 0)
				throw std::runtime_error("TRIANGLES index count must be divisible by three");

			indices.reserve(indexAccessor.count);
			for (std::size_t i = 0; i < indexAccessor.count; ++i) {
				const std::uint32_t value = readIndex(indexAccessor, i);
				if (value > std::numeric_limits<std::uint16_t>::max())
					throw std::runtime_error("index exceeds the 16-bit mesh index limit");
				if (value >= position.count)
					throw std::runtime_error("mesh index references a vertex out of range");
				indices.push_back(static_cast<std::uint16_t>(value));
			}
		} else {
			if (position.count % 3 != 0)
				throw std::runtime_error(
					"non-indexed TRIANGLES vertex count must be divisible by three"
				);

			indices.reserve(position.count);
			for (std::size_t i = 0; i < position.count; ++i)
				indices.push_back(static_cast<std::uint16_t>(i));
		}

		std::vector<Vertex> vertices;
		vertices.reserve(position.count);
		for (std::size_t i = 0; i < position.count; ++i) {
			const auto p = readAccessorElement<fastgltf::math::fvec3>(position, i);

			Vertex vertex{};
			vertex.x = p[0];
			vertex.y = p[1];
			vertex.z = p[2];

			if (normal) {
				const auto n = readAccessorElement<fastgltf::math::fvec3>(*normal, i);
				vertex.nx = n[0];
				vertex.ny = n[1];
				vertex.nz = n[2];
			}

			if (uv) {
				const auto t = readAccessorElement<fastgltf::math::fvec2>(*uv, i);
				vertex.u = t[0];
				vertex.v = t[1];
			}

			vertices.push_back(vertex);
		}

		if (joints) {
			for (std::size_t i = 0; i < joints->count; ++i) {
				if (joints->componentType == fastgltf::ComponentType::UnsignedByte) {
					const auto value =
						readAccessorElement<fastgltf::math::vec<std::uint8_t, 4>>(*joints, i);
					for (std::size_t k = 0; k < 4; ++k)
						vertices[i].joints[k] = value[k];
				} else {
					const auto value =
						readAccessorElement<fastgltf::math::vec<std::uint16_t, 4>>(*joints, i);
					for (std::size_t k = 0; k < 4; ++k)
						vertices[i].joints[k] = value[k];
				}
			}

			for (std::size_t i = 0; i < weights->count; ++i) {
				const auto value = readAccessorElement<fastgltf::math::fvec4>(*weights, i);
				for (std::size_t k = 0; k < 4; ++k)
					vertices[i].weights[k] = value[k];
			}
		}

		Mesh mesh;
		if (primitive.materialIndex.has_value()) {
			if (*primitive.materialIndex >= model.materials.size() ||
				*primitive.materialIndex > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
				throw std::runtime_error("invalid primitive material index");
			}
			mesh.materialIndex = static_cast<int>(*primitive.materialIndex);
		}

		mesh.verts = std::move(vertices);
		mesh.indices = std::move(indices);
		scalixModel.meshes.push_back(std::move(mesh));
	}
}


void GltfLoader::parse() {
	if (model.nodes.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
		throw std::runtime_error("too many nodes");
	if (model.skins.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
		throw std::runtime_error("too many skins");

	const int nodesSize = static_cast<int>(model.nodes.size());
	scalixModel.nodes.resize(static_cast<std::size_t>(nodesSize));
	scalixModel.nodeHandles.resize(static_cast<std::size_t>(nodesSize));
	lnodes.resize(static_cast<std::size_t>(nodesSize));
	for (auto& lnode : lnodes)
		lnode.parent = NodeId::invalid();

	for (int i = 0; i < nodesSize; ++i) {
		const auto& sourceNode = model.nodes[static_cast<std::size_t>(i)];
		Node& node = scalixModel.nodes[static_cast<std::size_t>(i)];
		LoadingNode& lnode = lnodes[static_cast<std::size_t>(i)];

		if (sourceNode.skinIndex.has_value()) {
			if (*sourceNode.skinIndex >= model.skins.size() ||
				*sourceNode.skinIndex > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
				throw std::runtime_error("invalid node skin index");
			}
			node.skinIndex = static_cast<int>(*sourceNode.skinIndex);
		}

		if (scalixModel.meshes.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
			throw std::runtime_error("too many meshes");
		node.meshStartIndex = static_cast<int>(scalixModel.meshes.size());

		std::visit(fastgltf::visitor {
			[&](const fastgltf::TRS& trs) {
				Transform transform;
				transform.pos = {
					static_cast<float>(trs.translation[0]),
					static_cast<float>(trs.translation[1]),
					static_cast<float>(trs.translation[2])
				};
				transform.rot = Quat(
					static_cast<float>(trs.rotation.x()),
					static_cast<float>(trs.rotation.y()),
					static_cast<float>(trs.rotation.z()),
					static_cast<float>(trs.rotation.w())
				);
				transform.scale = {
					static_cast<float>(trs.scale[0]),
					static_cast<float>(trs.scale[1]),
					static_cast<float>(trs.scale[2])
				};
				transform.rot.normalize();
				node.baseMtx = Mtx::fromTRS(transform);
			},
			[&](const fastgltf::math::nmat4x4& matrix) {
				for (std::size_t column = 0; column < 4; ++column) {
					for (std::size_t row = 0; row < 4; ++row) {
						node.baseMtx.data()[column * 4 + row] =
							static_cast<float>(matrix[column][row]);
					}
				}
			}
		}, sourceNode.transform);

		if (sourceNode.meshIndex.has_value()) {
			if (*sourceNode.meshIndex >= model.meshes.size())
				throw std::runtime_error("invalid node mesh index");
			parseMesh(static_cast<NodeId>(i));
		}

		node.meshCount = scalixModel.meshes.size() - node.meshStartIndex;

		lnode.children.clear();
		lnode.children.reserve(sourceNode.children.size());
		lnode.id = static_cast<NodeId>(i);
		node.name = strsv().entry(sourceNode.name);

		for (const std::size_t child : sourceNode.children) {
			if (child >= static_cast<std::size_t>(nodesSize))
				throw std::runtime_error("invalid child node index");
			if (child == static_cast<std::size_t>(i))
				throw std::runtime_error("node cannot be its own child");
			if (lnodes[child].parent.isValid())
				throw std::runtime_error("node has multiple parents");

			lnodes[child].parent = static_cast<NodeId>(i);
			lnode.children.push_back(static_cast<NodeId>(child));
		}
	}

	// Reject hierarchy cycles before node handles are resolved or transforms are evaluated.
	std::vector<std::uint8_t> visitState(lnodes.size(), 0);
	for (std::size_t start = 0; start < lnodes.size(); ++start) {
		std::vector<std::size_t> chain;
		NodeId current = static_cast<NodeId>(start);
		while (current.isValid()) {
			const std::size_t index = static_cast<std::uint32_t>(current);
			if (index >= lnodes.size())
				throw std::runtime_error("invalid parent node index");
			if (visitState[index] == 1)
				throw std::runtime_error("cycle detected in node hierarchy");
			if (visitState[index] == 2)
				break;

			visitState[index] = 1;
			chain.push_back(index);
			current = lnodes[index].parent;
		}
		for (const std::size_t index : chain)
			visitState[index] = 2;
	}

	for (const auto& modelSkin : model.skins) {
		if (modelSkin.joints.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
			throw std::runtime_error("too many joints in skin");

		Skin skin;
		skin.joints.reserve(modelSkin.joints.size());
		for (const std::size_t joint : modelSkin.joints) {
			if (joint >= static_cast<std::size_t>(nodesSize))
				throw std::runtime_error("skin joint references a node out of range");
			skin.joints.push_back(static_cast<NodeId>(joint));
		}

		if (modelSkin.inverseBindMatrices.has_value()) {
			const auto& inverseBindAccessor = checkedAccessor(*modelSkin.inverseBindMatrices);
			if (inverseBindAccessor.type != fastgltf::AccessorType::Mat4 ||
				inverseBindAccessor.componentType != fastgltf::ComponentType::Float ||
				inverseBindAccessor.normalized ||
				inverseBindAccessor.count != skin.joints.size()) {
				throw std::runtime_error(
					"inverseBindMatrices must be a matching FLOAT MAT4 accessor"
				);
			}

			skin.invBind.resize(inverseBindAccessor.count);
			for (std::size_t i = 0; i < inverseBindAccessor.count; ++i) {
				const auto source = readAccessorElement<fastgltf::math::fmat4x4>(
					inverseBindAccessor, i
				);
				for (std::size_t column = 0; column < 4; ++column) {
					for (std::size_t row = 0; row < 4; ++row) {
						skin.invBind[i].data()[column * 4 + row] =
							source[column][row];
					}
				}
			}
		} else {
			skin.invBind.resize(skin.joints.size());
			for (auto& matrix : skin.invBind)
				bx::mtxIdentity(matrix.data());
		}

		const int skinIndex = static_cast<int>(scalixModel.skins.size());
		for (std::size_t jointIndex = 0; jointIndex < skin.joints.size(); ++jointIndex) {
			const std::size_t nodeIndex =
				static_cast<std::uint32_t>(skin.joints[jointIndex]);
			auto& jointNode = scalixModel.nodes[nodeIndex];
			jointNode.skinIndex = skinIndex;
			jointNode.jointIndex = static_cast<int>(jointIndex);
		}

		scalixModel.skins.push_back(std::move(skin));
	}
}


void GltfLoader::buildPalletCompress() {
	// ===== pallet圧縮 =====

	for (const auto& node : scalixModel.nodes) {
		if (node.skinIndex < 0)
			continue;
		if (node.skinIndex >= static_cast<int>(scalixModel.skins.size()))
			throw std::runtime_error("invalid skin index");

		const auto& skin = scalixModel.skins[node.skinIndex];
		if (skin.joints.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
			throw std::runtime_error("too many joints in skin palette");
		const int totalBoneCount = static_cast<int>(skin.joints.size());

		// このnodeに紐づくmeshだけ処理する必要あり
		for (int mi = 0; mi < node.meshCount; ++mi) {
			auto& mesh = scalixModel.meshes[node.meshStartIndex + mi];

			std::vector<int> remap(totalBoneCount, -1);
			std::vector<int> remapInverse;
			int newIndex = 0;

			for (auto& vert : mesh.verts) {
				for (int i = 0; i < 4; ++i) {
					const std::size_t orig = vert.joints[i];
					if (orig >= remap.size())
						throw std::runtime_error("invalid joint index");
					if (vert.weights[i] <= 0.0001f)
						continue;

					if (remap[orig] == -1) {
						if (remapInverse.size() >
							static_cast<std::size_t>(std::numeric_limits<std::uint16_t>::max())) {
							throw std::runtime_error(
								"mesh bone palette exceeds 16-bit joint index capacity"
							);
						}
						remap[orig] = newIndex;
						remapInverse.push_back(static_cast<int>(orig));
						++newIndex;
					}
					vert.joints[i] = static_cast<std::uint16_t>(remap[orig]);
				}
			}


			mesh.boneRemap = remap;
			mesh.boneRemapInverse = remapInverse;
		}
	}
}


GltfLoader::GltfLoader(const std::string& path, GltfType type): path(path), type(type) {}


void GltfLoader::load() {
	auto dataResult = fastgltf::GltfDataBuffer::FromPath(std::filesystem::path(path));
	if (!dataResult)
		throwFastgltfError("failed to read glTF file", dataResult.error());

	auto data = std::move(dataResult.get());
	const auto dataSpan = static_cast<std::span<std::byte>>(data);
	gltfJson = parseGltfJson(ByteSpan(dataSpan.data(), dataSpan.size()), type);

	const std::filesystem::path filePath(path);
	auto directory = filePath.parent_path();
	if (directory.empty())
		directory = ".";

	const fastgltf::Options options =
		fastgltf::Options::LoadExternalBuffers |
		fastgltf::Options::LoadExternalImages;
	const fastgltf::Extensions extensions =
		fastgltf::Extensions::KHR_texture_basisu |
		fastgltf::Extensions::KHR_texture_transform |
		fastgltf::Extensions::EXT_texture_webp |
		fastgltf::Extensions::EXT_texture_avif |
		fastgltf::Extensions::MSFT_texture_dds;

	fastgltf::Parser parser(extensions);
	auto result = type == GltfType::ascii
		? parser.loadGltfJson(data, directory, options)
		: parser.loadGltfBinary(data, directory, options);
	if (!result)
		throwFastgltfError("failed to parse glTF", result.error());

	model = std::move(result.get());

	const fastgltf::Error validationError = fastgltf::validate(model);
	if (validationError != fastgltf::Error::None)
		throwFastgltfError("glTF validation failed", validationError);

	if (model.meshes.empty())
		throw std::runtime_error("no mesh");

	parse();
	if (scalixModel.meshes.empty())
		throw std::runtime_error("no mesh attached to any node");

	// ===== Material -> image mapping =====
	scalixModel.materialToImage.assign(model.materials.size(), -1);
	for (std::size_t materialIndex = 0; materialIndex < model.materials.size(); ++materialIndex) {
		const auto& material = model.materials[materialIndex];
		if (!material.pbrData.baseColorTexture.has_value())
			continue;

		const std::size_t textureIndex =
			material.pbrData.baseColorTexture->textureIndex;
		if (textureIndex >= model.textures.size()) {
			printf("Warning: Material[%zu] invalid texture index %zu\n",
				materialIndex, textureIndex);
			continue;
		}

		const auto imageIndex = getTextureImageIndex(model.textures[textureIndex]);
		if (!imageIndex.has_value() || *imageIndex >= model.images.size()) {
			printf("Warning: Material[%zu] texture has no valid image\n", materialIndex);
			continue;
		}

		if (*imageIndex > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
			printf("Warning: Material[%zu] image index exceeds supported range\n", materialIndex);
			continue;
		}
		scalixModel.materialToImage[materialIndex] = static_cast<int>(*imageIndex);
	}

	// ===== Load each referenced image once =====
	std::set<int> uniqueImages;
	for (const int imageIndex : scalixModel.materialToImage) {
		if (imageIndex >= 0)
			uniqueImages.insert(imageIndex);
	}

	for (const int imageIndex : uniqueImages) {
		if (static_cast<std::size_t>(imageIndex) >= model.images.size())
			continue;

		try {
			const auto bytes = getImageBytes(model, model.images[imageIndex]);
			int width = 0;
			int height = 0;
			auto pixels = decodeImageRGBA(bytes, width, height);

			Texture texture;
			texture.createFromRGBA(width, height, pixels.data(), pixels.size());

			if (static_cast<std::size_t>(imageIndex) >= scalixModel.textures.size())
				scalixModel.textures.resize(static_cast<std::size_t>(imageIndex) + 1);
			scalixModel.textures[imageIndex] = std::move(texture);
		} catch (const std::exception& error) {
			printf("Error loading image[%d]: %s\n", imageIndex, error.what());
		} catch (...) {
			throw std::runtime_error("unknown error: loader/gltf - image");
		}
	}

	buildPalletCompress();

	for (auto& mesh : scalixModel.meshes)
		mesh.create(mesh.verts, mesh.indices);
}


void GltfLoader::procHdl(Avatar* avatar) {
	// すべてのnodeを登録
	for (int i = 0; i < scalixModel.nodes.size(); ++i) {
		LoadingNode& lnode = lnodes[i];
		Node& node = scalixModel.nodes[i];
		NodeHandle& nodeHdl = scalixModel.nodeHandles[i];

		const NodeHandle& handle = nodeReg.create(avatar, lnode.id);

		nodeHdl = handle;
		node.id = lnode.id;
	}

	std::vector<NodeId> origRoot;

	// parentとchildrenもhdl解決
	for (int i = 0; i < scalixModel.nodes.size(); ++i) {
		Node& node = scalixModel.nodes[i];
		LoadingNode& lnode = lnodes[i];

		if (lnode.parent.isValid()) {
			node.parent = scalixModel.nodeHandles[lnode.parent];
		} else {
			node.parent = NodeHandle::invalid();
			origRoot.push_back(lnode.id);
		}

		node.children.resize(lnode.children.size());
		for (int j = 0; j < lnode.children.size(); ++j) {
			NodeId& lchild = lnode.children[j];
			node.children[j] = scalixModel.nodeHandles[lchild];
		}
	}

	// 仮想rootを作成
	Node root;
	root.id = scalixModel.nodes.size();
	root.parent = NodeHandle::invalid();

	for (NodeId rootId : origRoot) {
		const std::size_t index = static_cast<std::size_t>(rootId);
		root.children.push_back(scalixModel.nodeHandles[index]);
	}

	scalixModel.nodes.push_back(root);

	const NodeHandle rootHdl = nodeReg.create(avatar, root.id);
	scalixModel.root = rootHdl;
	scalixModel.nodeHandles.push_back(rootHdl);

	for (NodeId rootId : origRoot) {
		const std::size_t index = static_cast<std::size_t>(rootId);
		scalixModel.nodes[index].parent = rootHdl;
	}

	handleSolved = true;
}
