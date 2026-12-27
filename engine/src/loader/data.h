/**
	@file
	@brief loader/def.hの実体
*/

#pragma once

#include <loader/def.h>
#include <vrm10/vrm10.hpp>
// #include <loader/anim.h>


// ロード終了時には解決されて不要になるデータ達を、
// ロード時に各システムに配るための構造体
struct LoadData {
	struct {
		vrm10::Vrm vrm;
		vrm10::SpringBone springBone;

	} vrm;

	// Anim anims;
	
};
