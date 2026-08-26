#ifndef DONJON_PEBBLE_H
#define DONJON_PEBBLE_H

#include <godot_cpp/classes/random_number_generator.hpp>
#include <godot_cpp/classes/rigid_body3d.hpp>


#include "common.h"
namespace godot {

class AudioStreamPlayer3D;

// Throwable noise-maker. First impact plays a clack and broadcasts a sound
// event -- every enemy in earshot comes to investigate the landing spot.
class Pebble : public RigidBody3D {
	GDCLASS(Pebble, RigidBody3D)

public:
	Pebble();

	void _ready() override;
	void launch(const Vector3 &p_vel);

protected:
	static void _bind_methods();

private:
	static constexpr float SOUND_RADIUS = 10.0f;

	bool impacted = false;
	AudioStreamPlayer3D *voice = nullptr;
	dj::Rng rng;

	void on_body_entered(Node *p_body);
};

} // namespace godot

#endif // DONJON_PEBBLE_H
