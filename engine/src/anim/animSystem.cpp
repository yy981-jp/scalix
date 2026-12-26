#include <anim/animSystem.h>
#include <def/uuid.h>
#include <loader/data.h>


AnimSystem::~AnimSystem() {
	for (auto& [id, hdl]: playing) {
		animReg.destroy(hdl);
	}
}

void AnimSystem::add(AnimData anim, AnimId id) {
	anims[id] = anim;
}

void AnimSystem::addSys(AnimData anim, AnimId id, SystemAnimaiton sysId) {
	systemAnimation[(size_t)sysId] = id;
	add(anim,id);
}

AnimHandle AnimSystem::start(AnimId id, bool loop) {
	AnimData& anim = anims[id];

	PlayingAnim plAnim;
	plAnim.loop = loop;

	AnimHandle ahdl = animReg.create(plAnim);

	playing[id] = ahdl;

	return ahdl;
}

void AnimSystem::stop(AnimHandle ahdl) {
	if (!animReg.isAlive(ahdl)) return;
	AnimId id = animReg.getEntry(ahdl).anim.id;
	animReg.destroy(ahdl);

	playing.erase(id);
}

void AnimSystem::tick(float dt) {
}
