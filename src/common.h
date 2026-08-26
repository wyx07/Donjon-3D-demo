#ifndef DONJON_COMMON_H
#define DONJON_COMMON_H

#include <godot_cpp/classes/audio_stream.hpp>
#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/classes/ref.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/variant/string.hpp>

#include <cstdint>
#include <random>

// Shared constants for the whole game.

// RandomNumberGenerator is a RefCounted Godot object, so it can't be held by
// value inside our classes -- use this tiny std wrapper instead.
namespace dj {

class Rng {
public:
	Rng() { reseed(); }
	void reseed() { engine.seed(std::random_device{}()); }
	void set_seed(int64_t p_seed) { engine.seed((uint64_t)p_seed); }
	double range(double p_a, double p_b) {
		return std::uniform_real_distribution<double>(p_a, p_b)(engine);
	}
	int range_int(int p_a, int p_b) {
		return std::uniform_int_distribution<int>(p_a, p_b)(engine);
	}

private:
	std::mt19937 engine{std::random_device{}()};
};

enum SoundKind {
	SOUND_PEBBLE = 0, // thrown stone landing
	SOUND_WHISTLE = 1, // player whistles at their own position
	SOUND_DEATH = 2,  // an enemy died on a spike
};

enum Layers : unsigned int {
	L_WORLD = 1,
	L_PLAYER = 2,
	L_ENEMY = 4,
	L_PEBBLE = 8,
};

constexpr float TILE = 2.0f;    // map cell size in meters
constexpr float WALL_H = 3.0f;  // dungeon ceiling height

inline float deg_to_rad(float p_deg) {
	return p_deg * 0.017453292519943295f; // pi / 180
}

// This engine build does not expose String::utf8(), so decode UTF-8 here and
// assemble the string from code points via the static String::chr(). Source
// files are compiled with /utf-8 so plain "中文" literals carry UTF-8 bytes.
inline godot::String utf8_to_string(const char *p_str) {
	godot::String out;
	const unsigned char *p = (const unsigned char *)p_str;
	while (*p) {
		uint32_t cp = 0;
		int extra = 0;
		if (*p < 0x80) {
			cp = *p++;
		} else if ((*p >> 5) == 0x6) {
			cp = *p++ & 0x1F;
			extra = 1;
		} else if ((*p >> 4) == 0xE) {
			cp = *p++ & 0x0F;
			extra = 2;
		} else {
			cp = *p++ & 0x07;
			extra = 3;
		}
		for (int i = 0; i < extra && *p; i++) {
			cp = (cp << 6) | (*p++ & 0x3F);
		}
		out += godot::String::chr((int64_t)cp);
	}
	return out;
}

// ResourceLoader::load() hands back Ref<Resource>; AudioStreamPlayer3D wants
// Ref<AudioStream>. This engine build has no implicit cross-type Ref
// conversion, so do the downcast explicitly.
inline godot::Ref<godot::AudioStream> load_audio(const char *p_path) {
	godot::Ref<godot::Resource> res = godot::ResourceLoader::get_singleton()->load(p_path);
	return godot::Ref<godot::AudioStream>(godot::Object::cast_to<godot::AudioStream>(res.ptr()));
}

} // namespace dj

#define U(s) (::dj::utf8_to_string(s))

#endif // DONJON_COMMON_H
