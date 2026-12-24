#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <fastgltf/core.hpp>

#include <def/json.h>
#include <gfx/mesh.h>
#include <gfx/texture.h>
#include <core/avatar.h>
#include <def/str.h>
#include <def/node.h>


struct LoadingNode {
	NodeId id;
	NodeId parent;
	std::vector<NodeId> children;
};


enum class GltfType {
	ascii,
	binary
};


class GltfLoader {
	const std::string& path;
	GltfType type;

	fastgltf::Asset model;
	json gltfJson;

	Model scalixModel;
	std::vector<LoadingNode> lnodes;

	void parse();
	void parseMesh(NodeId nodeId);
	void buildPalletCompress();

	const fastgltf::Accessor& checkedAccessor(std::size_t index) const;

	template<typename T>
	T readAccessorElement(const fastgltf::Accessor& accessor, std::size_t index) const;

	std::uint32_t readIndex(const fastgltf::Accessor& accessor, std::size_t index) const;

	bool handleSolved = false;

public:
	GltfLoader(const std::string& path, GltfType type);
	void load();

	const std::vector<std::string>& getExtensionsUsed() const {
		return model.extensionsUsed;
	}

	const std::vector<fastgltf::Animation> getAnimations() const {
		return model.animations;
	}

	json getExtension(const std::string& name) const {
		const auto extensions = gltfJson.find("extensions");
		if (extensions == gltfJson.end() || !extensions->is_object())
			throw std::runtime_error("glTF has no extensions object");

		const auto it = extensions->find(name);
		if (it == extensions->end())
			throw std::runtime_error("Not found extension: " + name);

		return *it;
	}

	json getGltf() const {
		return gltfJson;
	}

	void procHdl(Avatar* avatar);

	inline Model get() {
		if (!handleSolved)
			throw std::runtime_error("Do not get data before solving handle.");
		return std::move(scalixModel);
	}
};
