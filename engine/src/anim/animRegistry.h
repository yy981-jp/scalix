#pragma once

#include <vector>
#include <span>

#include <core/UUID.h>
#include <loader/anim.h>


// アニメーションそのものの種類を識別する
using AnimId = UUID;

// 再生中のアニメーション固有の情報を持つ
struct PlayingAnim {
	AnimId id;
	float time = 0.0f;
	bool loop = false;
};

using AnimGen = uint16_t;
using AnimEntryId = uint32_t;
// 再生中のアニメーションインスタンスを識別する
class AnimHandle {
	AnimEntryId id;
	AnimGen gen;

public:
	AnimHandle() { *this = invalid(); };
	AnimHandle(const AnimEntryId& id, const AnimGen& gen): id(id), gen(gen) {}

	auto operator<=>(const AnimHandle&) const = default;
	static constexpr AnimHandle invalid() { return {UINT32_MAX,UINT16_MAX}; }
	constexpr bool isValid() const { return *this != invalid(); }
};

struct AnimSystem;

// アニメーションの再生状況を管理する
// グローバルに1つだけ存在する
class AnimRegistry {
	struct Entry {
		uint32_t nextFree; // 次の空きID（linked list）
		AnimGen gen = 0; // 世代
		AnimId id;

		PlayingAnim anim;
	};
	uint32_t aliveCount = 0;
	std::vector<Entry> records;

	uint32_t freeHead = UINT32_MAX; // フリーリストの先頭
	static constexpr uint32_t INVALID = UINT32_MAX;


	// friend-class用のAPI
	// 一応生きてるentryだけを渡すという役割はある
	// というか、勝手にメンバ変数にアクセスされると把握が面倒だから、この関数を用いること
	// 過去の自分より
	std::span<Entry> handleRecords() {
		std::span<Entry> alive(records.data(),aliveCount);
		return alive;
	}

	friend AnimSystem;

public:
	AnimHandle create(AnimId id);
	void destroy(AnimHandle h);

	uint32_t size() const;

	bool isAlive(AnimHandle h) const;
	Entry& getEntry(AnimHandle h);

	Anim& get(AnimHandle h);
	AnimId getId(AnimHandle h);
};
