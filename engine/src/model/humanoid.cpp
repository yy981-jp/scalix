#include <model/model.h>
#include <model/humanoid.h>
#include <model/loadDef.h>
#include <util/fmutil.h>
#include <loader/data.h>
#include <loader/vrm.h>
#include <core/nodeRegistry.h>


void Humanoid::init(const Model& model, const LoadData& ld) {
	const auto& dict = HumanoidDetail::mapVrmHumanoid(ld.vrm.vrm.humanoid.bones);

	for (auto [hbt,vrm_hbt]: dict) {
		auto& bone = bones[static_cast<size_t>(hbt)];
		if (!vrm_hbt.has_value()) continue;
		bone = model.nodeHandles[vrm_hbt->value];

		// flag
		if (bone.isValid()) {
			boneFlag |= HBTFlag(hbt);
		}
	}

}
