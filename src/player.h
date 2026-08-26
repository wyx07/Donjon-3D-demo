#ifndef DONJON_PLAYER_H
#define DONJON_PLAYER_H

#include <godot_cpp/classes/character_body3d.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/random_number_generator.hpp>
#include <godot_cpp/classes/ref.hpp>


#include "common.h"
namespace godot {

class Camera3D;
class AudioStreamPlayer3D;
class InputEvent;

// First-person controller. Deliberately SILENT: the character makes no
// footsteps at all -- hearing is the enemy's weakness, silence is yours.
// Noise you *choose* to make: thrown pebbles (left click / E) and a whistle
// (Q) emitted right where you stand (far reach, high risk).
class Player : public CharacterBody3D {
	GDCLASS(Player, CharacterBody3D)

public:
	Player();

	void _ready() override;
	void _physics_process(double p_delta) override;

	void on_spike();
	void freeze() { active = false; }
	bool is_active() const { return active; }

protected:
	static void _bind_methods();

private:
	static constexpr float SPEED = 4.5f;
	static constexpr float ACCEL = 14.0f;
	static constexpr float GRAVITY = 18.0f;
	static constexpr float MOUSE_SENS = 0.0023f;
	static constexpr double THROW_COOLDOWN = 1.1;
	static constexpr double WHISTLE_COOLDOWN = 3.5;
	static constexpr float PEBBLE_SPEED = 13.0f;
	static constexpr float PEBBLE_RADIUS = 10.0f;   // how far an enemy hears the clack
	static constexpr float WHISTLE_RADIUS = 16.0f;

	bool active = true;

	Camera3D *cam = nullptr;
	AudioStreamPlayer3D *voice_whistle = nullptr;
	dj::Rng rng;
	double throw_cd = 0.0;
	double whistle_cd = 0.0;

	void throw_pebble();
	void whistle();
};

} // namespace godot

#endif // DONJON_PLAYER_H
