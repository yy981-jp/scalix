#pragma once
#include <core/uuid.h>


namespace std {
	template<>
	struct hash<UUID> {
		size_t operator()(const UUID& id) const noexcept {
			return static_cast<size_t>(id.high ^ id.low);
		}
	};
}

using AvatarId = UUID;

struct Avatar;
