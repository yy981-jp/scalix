#pragma once
#include <cstdint>
#include <string>


struct UUID {
	uint64_t high;
	uint64_t low;

	UUID(const uint64_t& high, const uint64_t& low);
	UUID();
	static UUID fromString(const std::string& str);

	std::string hex() const;
	
	static UUID invalid();
	bool isValid() const;

	auto operator<=>(const UUID&) const = default;

	static UUID genNewId();
};
