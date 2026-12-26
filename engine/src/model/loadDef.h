#pragma once

#include <vrm10/vrm10.hpp>

#include <model/humanoid.h>
#include <loader/data.h>


namespace HumanoidDetail {

inline std::vector<std::pair<HBT,std::optional<vrm10::NodeIndex>>>
  mapVrmHumanoid(const std::array<std::optional<vrm10::NodeIndex>, (size_t)HBT::Count>& hm) {
	#define X(name) {HBT::name, hm[(size_t)vrm10::HumanBone::name]},
	std::vector<std::pair<HBT,std::optional<vrm10::NodeIndex>>> dict {
		HBTMapXMacro
	};
	#undef X

	return dict;
}

}
