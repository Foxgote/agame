#pragma once

#include <array>
#include <cstdint>

namespace switchyard {

struct Weapon {
	const char *name;
	float cooldown;
	float damage;
	float speed;
	float impact;
	float radius;
	float barrel_length;
	uint32_t color;
	bool automatic = false;
	int pellets = 1;
	float spread = 0.0f;
	float blast_radius = 0.0f;
	bool beam = false;
};

inline constexpr std::array<Weapon, 9> WEAPONS = { {
		{ "Pistol", 0.26f, 22.0f, 1450.0f, 260.0f, 2.0f, 21.0f, 0xffc673ff },
		{ "SMG", 0.09f, 9.0f, 1370.0f, 115.0f, 1.8f, 27.0f, 0xf9e4a1ff, true, 1, 0.035f },
		{ "Assault Rifle", 0.15f, 17.0f, 1850.0f, 195.0f, 2.0f, 37.0f, 0xcbe4a7ff, true, 1, 0.012f },
		{ "Shotgun", 0.62f, 10.0f, 1250.0f, 135.0f, 2.0f, 33.0f, 0xffad75ff, false, 7, 0.095f },
		{ "Marksman Rifle", 0.47f, 42.0f, 2450.0f, 425.0f, 2.4f, 45.0f, 0xf5dfafff },
		{ "Machine Gun", 0.08f, 13.0f, 1600.0f, 180.0f, 2.5f, 43.0f, 0xfac772ff, true, 1, 0.06f },
		{ "Plasma Launcher", 0.33f, 30.0f, 850.0f, 390.0f, 6.0f, 34.0f, 0x7afad4ff, false, 1, 0.0f, 31.0f },
		{ "Rail Driver", 0.70f, 66.0f, 3200.0f, 495.0f, 2.2f, 47.0f, 0x9edbffff, false, 1, 0.0f, 0.0f, true },
		{ "Rocket Launcher", 0.80f, 85.0f, 480.0f, 790.0f, 7.0f, 46.0f, 0xff946bff, false, 1, 0.0f, 83.0f },
} };

} // namespace switchyard
