#pragma once

#include <format>

#include <fastgltf/core.hpp>
#include <vrm10/vrm10.hpp>

#include <def/json.h>
#include <def/fs.h>
#include <model/loadDef.h>
#include <loader/gltf.h>


struct VrmAnimHumanoid {
};

#define VrmAnimExpPreset_MapXMacro \
	X(happy) \
	X(angry) \
	X(sad) \
	X(relaxed) \
	X(surprised) \
	 \
	X(aa) \
	X(ih) \
	X(ou) \
	X(ee) \
	X(oh) \
	 \
	X(blink) \
	X(blinkLeft) \
	X(blinkRight) \
	X(neutral)

// lookUp, lookDown, lookLeft, lookRight はVRMAの規格としてexpressionでは扱わない
// 代わりに、lookatで扱う


#define X(t) t,
enum class VrmAnimExpPreset {
	VrmAnimExpPreset_MapXMacro

	Count
};
#undef X


struct VrmAnimHeaderData {

};


class VrmAnimLoader;

class VrmAnimExtParser {
	friend VrmAnimLoader;

	VrmAnimHeaderData res;
	
	vrm10::VrmAnimation vrmAnim;
	Model animModel;
	
	// VrmAnimExpPreset to NodeId
	std::vector<NodeId> vrmAnimExpPresetToNode;
	// VrmAnimExpCustom(StrHs) to NodeId
	std::unordered_map<StrHs, NodeId> vrmAnimExpCustomToNode;

	NodeId lookAtNodeId;
	vec3f lookAtOffset;

	#define X(t) {#t, VrmAnimExpPreset::t},
	inline const static std::unordered_map<std::string, VrmAnimExpPreset> VrmAnimExpPresetMap = {
		VrmAnimExpPreset_MapXMacro
	};
	#undef X

	void parseExt_humanoid() {
		const auto& humanoid = *vrmAnim.humanoid;
		
		// NodeId to HBT enum
		std::vector<HBT> nodeToHBT;

		nodeToHBT.resize((size_t)HBT::Count);
		for (size_t i = 0; i < vrm10::HumanBoneCount; ++i) {
			auto bone = static_cast<vrm10::HumanBone>(i);
			const auto& node = humanoid[bone];
			HBT hbtbone = static_cast<HBT>(i);

			if (!node) continue;

			// bone と node->value が対応している
			nodeToHBT[node->value] = hbtbone;
		}



		
	}

	void parseExt_expressions() {
		const auto& expressions = *vrmAnim.expressions;
		
		vrmAnimExpPresetToNode.resize((size_t)VrmAnimExpPreset::Count);
		for (auto& [key,v]: expressions.preset) {
			VrmAnimExpPreset enm = VrmAnimExpPresetMap.at(key);
			vrmAnimExpPresetToNode[(size_t)enm] = v.node.value;
		}
		for (auto& [key,v]: expressions.custom) {
			StrHs hs = strsv().entry(key);
			vrmAnimExpCustomToNode[hs] = v.node.value;
		}
	}

	void parseExt_lookAt() {
		const auto& lookAt = *vrmAnim.lookAt;

		if (lookAt.node.has_value())
			lookAtNodeId = lookAt.node->value;
		if (lookAt.offsetFromHeadBone.has_value())
			lookAtOffset = lookAt.offsetFromHeadBone.value();
	}

public:
	void parse(const std::string& path) {
		GltfLoader gltfLdr(path,GltfType::binary);
		gltfLdr.load();
		animModel = gltfLdr.get(true);

		const json& vrma_j = gltfLdr.getExtension("VRMC_vrm_animation");
		parseExt(vrma_j);

		solveVrmaNode();
	}

	// VRMC_vrm_animation拡張を解析
	void parseExt(const json& j) {
		auto result_o = vrm10::parseVrmAnimation(j);
		if (!result_o.hasValue()) throw std::runtime_error(
			std::format("unable parse vrm animation: {}", result_o.error().message)
		);

		vrmAnim = result_o.value();

		if (vrmAnim.humanoid.has_value())
			parseExt_humanoid();
		if (vrmAnim.expressions.has_value())
			parseExt_expressions();
		if (vrmAnim.lookAt.has_value())
			parseExt_lookAt();

	}

	void solveVrmaNode() {
		
	}

};
