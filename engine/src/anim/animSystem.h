#pragma once

#include <def/pose.h>
#include <util/path.h>
#include <anim/animRegistry.h>

#include <unordered_map>


// using Value = std::variant<float, vec3f, Quat, bool>;


enum class SystemAnimaiton {
	walk,
	jump,

	Count
};


inline fs::path calcAnimPath(AnimId id) {
	return syspath.userdata / "animations" / id.hex() / "anim.vrma";
}

// 各アバターが持つ
class AnimSystem {
	std::unordered_map<AnimId,AnimData> anims;
	std::unordered_map<AnimId,AnimHandle> playing;
	std::array<AnimId,(size_t)SystemAnimaiton::Count> systemAnimation;

public:
	~AnimSystem();

	// 通常のアニメーションを登録する
	void add(AnimData anim, AnimId id);
	// システムが使うアニメーションを登録する
	void addSys(AnimData anim, AnimId id, SystemAnimaiton sysId);

	AnimId getSysAnim(SystemAnimaiton animType) {
		return systemAnimation[(size_t)animType];
	}

	AnimHandle start(AnimId id, bool loop = false);
	void stop(AnimHandle ahdl);

	void tick(float dt);
};
