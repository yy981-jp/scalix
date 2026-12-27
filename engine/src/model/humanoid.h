#pragma once
#include <def/node.h>
#include <cstdint>
#include <loader/def.h>


#define HBTMapXMacro \
	/* root */ \
	X(hips) \
	/* 中央 */ \
	X(spine) \
	X(chest) \
	X(upperChest) \
	X(neck) \
	X(head) \
	X(jaw) \
	/* 左上半身 */ \
	X(leftShoulder) \
	X(leftUpperArm) \
	X(leftLowerArm) \
	X(leftHand) \
	/* 右上半身 */ \
	X(rightShoulder) \
	X(rightUpperArm) \
	X(rightLowerArm) \
	X(rightHand) \
	/* 左下半身 */ \
	X(leftUpperLeg) \
	X(leftLowerLeg) \
	X(leftFoot) \
	X(leftToes) \
	/* 右下半身 */ \
	X(rightUpperLeg) \
	X(rightLowerLeg) \
	X(rightFoot) \
	X(rightToes) \
	/* 目 */ \
	X(leftEye) \
	X(rightEye) \
	/* 左手指 */ \
	X(leftThumbMetacarpal) \
	X(leftThumbProximal) \
	X(leftThumbDistal) \
	X(leftIndexProximal) \
	X(leftIndexIntermediate) \
	X(leftIndexDistal) \
	X(leftMiddleProximal) \
	X(leftMiddleIntermediate) \
	X(leftMiddleDistal) \
	X(leftRingProximal) \
	X(leftRingIntermediate) \
	X(leftRingDistal) \
	X(leftLittleProximal) \
	X(leftLittleIntermediate) \
	X(leftLittleDistal) \
	/* 右手指 */ \
	X(rightThumbMetacarpal) \
	X(rightThumbProximal) \
	X(rightThumbDistal) \
	X(rightIndexProximal) \
	X(rightIndexIntermediate) \
	X(rightIndexDistal) \
	X(rightMiddleProximal) \
	X(rightMiddleIntermediate) \
	X(rightMiddleDistal) \
	X(rightRingProximal) \
	X(rightRingIntermediate) \
	X(rightRingDistal) \
	X(rightLittleProximal) \
	X(rightLittleIntermediate) \
	X(rightLittleDistal) \
	/* sys */ \
	X(Count)

#define X(t) t,
enum class HBT {
	HBTMapXMacro
};
#undef X

constexpr uint64_t HBTFlag(HBT bone) {
	return 1u << static_cast<uint64_t>(bone);
}


struct Model;

/// @brief 骨格
struct Humanoid {
	// void init(const Model& model);
	void init(const Model& model, const LoadData& vrm);

	// node handle
	std::array<NodeHandle,static_cast<size_t>(HBT::Count)> bones;

	uint64_t boneFlag = 0;
	
	bool has(HBT bone) {
		return boneFlag & HBTFlag(bone);
	}

	static constexpr std::array<HBT, (size_t)HBT::Count> parentTable = {
		// hips
		HBT::Count,
		// spine
		HBT::hips,
		// chest
		HBT::spine,
		// upperChest
		HBT::chest,
		// neck
		HBT::upperChest,
		// head
		HBT::neck,
		// jaw
		HBT::head,

		// leftShoulder
		HBT::upperChest,
		// leftUpperArm
		HBT::leftShoulder,
		// leftLowerArm
		HBT::leftUpperArm,
		// leftHand
		HBT::leftLowerArm,

		// rightShoulder
		HBT::upperChest,
		// rightUpperArm
		HBT::rightShoulder,
		// rightLowerArm
		HBT::rightUpperArm,
		// rightHand
		HBT::rightLowerArm,

		// leftUpperLeg
		HBT::hips,
		// leftLowerLeg
		HBT::leftUpperLeg,
		// leftFoot
		HBT::leftLowerLeg,
		// leftToes
		HBT::leftFoot,

		// rightUpperLeg
		HBT::hips,
		// rightLowerLeg
		HBT::rightUpperLeg,
		// rightFoot
		HBT::rightLowerLeg,
		// rightToes
		HBT::rightFoot,

		// leftEye
		HBT::head,
		// rightEye
		HBT::head,

		// leftThumbMetacarpal
		HBT::leftHand,
		// leftThumbProximal
		HBT::leftThumbMetacarpal,
		// leftThumbDistal
		HBT::leftThumbProximal,

		// leftIndexProximal
		HBT::leftHand,
		// leftIndexIntermediate
		HBT::leftIndexProximal,
		// leftIndexDistal
		HBT::leftIndexIntermediate,

		// leftMiddleProximal
		HBT::leftHand,
		// leftMiddleIntermediate
		HBT::leftMiddleProximal,
		// leftMiddleDistal
		HBT::leftMiddleIntermediate,

		// leftRingProximal
		HBT::leftHand,
		// leftRingIntermediate
		HBT::leftRingProximal,
		// leftRingDistal
		HBT::leftRingIntermediate,

		// leftLittleProximal
		HBT::leftHand,
		// leftLittleIntermediate
		HBT::leftLittleProximal,
		// leftLittleDistal
		HBT::leftLittleIntermediate,

		// rightThumbMetacarpal
		HBT::rightHand,
		// rightThumbProximal
		HBT::rightThumbMetacarpal,
		// rightThumbDistal
		HBT::rightThumbProximal,

		// rightIndexProximal
		HBT::rightHand,
		// rightIndexIntermediate
		HBT::rightIndexProximal,
		// rightIndexDistal
		HBT::rightIndexIntermediate,

		// rightMiddleProximal
		HBT::rightHand,
		// rightMiddleIntermediate
		HBT::rightMiddleProximal,
		// rightMiddleDistal
		HBT::rightMiddleIntermediate,

		// rightRingProximal
		HBT::rightHand,
		// rightRingIntermediate
		HBT::rightRingProximal,
		// rightRingDistal
		HBT::rightRingIntermediate,

		// rightLittleProximal
		HBT::rightHand,
		// rightLittleIntermediate
		HBT::rightLittleProximal,
		// rightLittleDistal
		HBT::rightLittleIntermediate,
	};

};
