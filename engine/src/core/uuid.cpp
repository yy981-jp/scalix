#include <core/uuid.h>

#include <random>
#include <format>


UUID::UUID(const uint64_t& high, const uint64_t& low): high(high), low(low) {}
UUID::UUID() { *this = invalid(); }
UUID UUID::fromString(const std::string& str) {
	if (str.size() != 32) throw std::invalid_argument("Invalid UUID");
	
	UUID uuid;
	uuid.high = std::stoull(str.substr(0, 16), nullptr, 16);
	uuid.low = std::stoull(str.substr(16, 16), nullptr, 16);

	return uuid;
}

std::string UUID::hex() const { return std::format("{:016x}{:016x}", high, low); }

UUID UUID::invalid() { return UUID{UINT64_MAX,UINT64_MAX}; }
bool UUID::isValid() const { return *this != invalid(); }

UUID UUID::genNewId() {
	std::random_device rd;
	std::uniform_int_distribution<unsigned> dist(0, 255);

	std::array<std::uint8_t, 16> bytes{};
	for (auto& byte : bytes) {
		byte = static_cast<std::uint8_t>(dist(rd));
	}

	// Version: 0100 (UUID v4)
	bytes[6] = (bytes[6] & 0x0F) | 0x40;

	// Variant: 10xx (RFC UUID variant)
	bytes[8] = (bytes[8] & 0x3F) | 0x80;

	UUID uuid;

	// big-endian で high / low に格納
	for (int i = 0; i < 8; ++i) {
		uuid.high = (uuid.high << 8) | bytes[i];
	}

	for (int i = 8; i < 16; ++i) {
		uuid.low = (uuid.low << 8) | bytes[i];
	}

	return uuid;
}
