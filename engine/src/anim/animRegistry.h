#pragma once

#include <vector>
#include <span>

#include <def/uuid.h>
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
struct AnimRegistry;
// 再生中のアニメーションインスタンスを識別する
class AnimHandle {
	AnimEntryId id;
	AnimGen gen;

	friend AnimRegistry;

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
	AnimHandle create(const PlayingAnim& plAnim) {
		++aliveCount;
		AnimEntryId id;
		
		if (freeHead != INVALID) {
			// フリースロットを再利用
			id = freeHead;
			freeHead = records[id].nextFree;
			records[id].anim = plAnim;
		} else {
			// 新規スロット追加
			id = (AnimEntryId)records.size();
			records.push_back({
				.nextFree = INVALID,
				.gen = 0,
				.anim = plAnim
			});
		}

		return {id,records[id].gen};
	}

	void destroy(AnimHandle h) {
		--aliveCount;

		++records[h.id].gen;

		// フリースロット linked list に追加
		records[h.id].nextFree = freeHead;
		freeHead = h.id;
	}

	uint32_t size() const { return aliveCount; };

	bool isAlive(AnimHandle h) const {
		return h.isValid() && h.id < records.size() && records[h.id].gen == h.gen;
	}

	Entry& getEntry(AnimHandle h) {
		if (!isAlive(h)) throw std::runtime_error("AnimRegistry: Handle is invalid");
		return records[h.id];
	}

	// Anim& get(AnimHandle h);
	// AnimId getId(AnimHandle h);
};


extern AnimRegistry animReg;
