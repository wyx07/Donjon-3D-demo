#include <godot_cpp/classes/engine.hpp>
#include "player.h"

#include <godot_cpp/classes/audio_listener3d.hpp>
#include <godot_cpp/classes/audio_stream.hpp>
#include <godot_cpp/classes/audio_stream_player3d.hpp>
#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/capsule_shape3d.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/classes/omni_light3d.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/spot_light3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "game_services.h"
#include "pebble.h"

#include <cmath>

namespace godot {

Player::Player() {
}

void Player::_bind_methods() {
	// called from SpikeTrap via has_method()/call()
	ClassDB::bind_method(D_METHOD("on_spike"), &Player::on_spike);
}

void Player::_ready() {
	if (godot::Engine::get_singleton()->is_editor_hint()) {
		return;
	}

	set_process_unhandled_input(true); // harmless; look is polled below
	add_to_group("player");
	set("collision_layer", dj::L_PLAYER);
	set("collision_mask", dj::L_WORLD);

	CollisionShape3D *col = memnew(CollisionShape3D);
	Ref<CapsuleShape3D> capsule;
	capsule.instantiate();
	capsule->set_radius(0.35f);
	capsule->set_height(1.7f);
	col->set_shape(capsule);
	col->set_position(Vector3(0, 0.85f, 0));
	add_child(col);

	cam = memnew(Camera3D);
	cam->set_position(Vector3(0, 1.62f, 0));
	cam->set_fov(75.0f);
	cam->set_near(0.05f);
	add_child(cam);
	cam->set_current(true);

	// explicit 3D audio listener attached to the camera: positional sounds
	// (footsteps, pebbles...) pan to the correct ear as we turn our head
	AudioListener3D *listener = memnew(AudioListener3D);
	cam->add_child(listener);

	// Dim personal light so the dark dungeon stays readable.
	SpotLight3D *spot = memnew(SpotLight3D);
	spot->set_position(Vector3(0, 1.62f, 0));
	spot->set_rotation(Vector3(dj::deg_to_rad(-8.0f), 0, 0));
	spot->set("light_color", Color(1.0f, 0.93f, 0.8f));
	spot->set("light_energy", 1.5f);
	spot->set("spot_range", 10.0f);
	spot->set("spot_angle", 40.0f);
	spot->set("spot_angle_attenuation", 1.2f);
	cam->add_child(spot);

	OmniLight3D *fill = memnew(OmniLight3D);
	fill->set_position(Vector3(0, 1.4f, 0));
	fill->set("light_color", Color(0.9f, 0.9f, 1.0f));
	fill->set("light_energy", 0.28f);
	fill->set("omni_range", 4.5f);
	add_child(fill);

	voice_whistle = memnew(AudioStreamPlayer3D);
	voice_whistle->set_stream(dj::load_audio("res://assets/audio/whistle.wav"));
	voice_whistle->set_volume_db(-4.0f);
	voice_whistle->set_unit_size(6.0f);
	voice_whistle->set_max_distance(40.0f);
	add_child(voice_whistle);

	Input::get_singleton()->set_mouse_mode(Input::MOUSE_MODE_CAPTURED);
}


void Player::_physics_process(double p_delta) {
	if (godot::Engine::get_singleton()->is_editor_hint()) {
		return;
	}

	throw_cd = Math::max(0.0, throw_cd - p_delta);
	whistle_cd = Math::max(0.0, whistle_cd - p_delta);
	if (!active) {
		return;
	}

	// Mouse look via Input-polling: this engine build doesn't deliver
	// InputEventMouseMotion to _unhandled_input from GDExtension classes,
	// so poll the mouse velocity (pixels/second) directly instead.
	const Vector2 mv = Input::get_singleton()->get_last_mouse_velocity();
	if (mv.length_squared() > 0.0001f) {
		rotate_y(-mv.x * MOUSE_SENS * (float)p_delta);
		cam->rotate_x(-mv.y * MOUSE_SENS * (float)p_delta);
		Vector3 rot = cam->get_rotation();
		rot.x = Math::clamp(rot.x, -1.45f, 1.45f);
		cam->set_rotation(rot);
	}
	if (Input::get_singleton()->is_action_just_pressed("toggle_mouse")) {
		Input *input = Input::get_singleton();
		input->set_mouse_mode(
				input->get_mouse_mode() == Input::MOUSE_MODE_CAPTURED
						? Input::MOUSE_MODE_VISIBLE
						: Input::MOUSE_MODE_CAPTURED);
	}

	if (!is_on_floor()) {
		set_velocity(get_velocity() - Vector3(0, GRAVITY * p_delta, 0));
	}

	Vector2 input_dir = Input::get_singleton()->get_vector("move_left", "move_right", "move_forward", "move_back");
	// wish direction from body yaw only (this engine's Basis lacks direct
	// axis members): fwd = R_y(yaw) * (0,0,-1), right = R_y(yaw) * (1,0,0)
	float yaw = get_rotation().y;
	Vector3 fwd(-std::sin(yaw), 0.0f, -std::cos(yaw));
	Vector3 right(std::cos(yaw), 0.0f, -std::sin(yaw));
	Vector3 wish = right * input_dir.x + fwd * (-input_dir.y);
	if (wish.length_squared() > 0.25f) {
		wish = wish.normalized();
	} else {
		wish = Vector3();
	}
	Vector3 vel = get_velocity();
	float k = ACCEL * (float)p_delta;
	if (k > 1.0f) {
		k = 1.0f;
	}
	vel.x = vel.x + (wish.x * SPEED - vel.x) * k;
	vel.z = vel.z + (wish.z * SPEED - vel.z) * k;
	set_velocity(vel);
	move_and_slide();

	if (Input::get_singleton()->is_action_pressed("throw") && throw_cd <= 0.0) {
		throw_pebble();
	}
	if (Input::get_singleton()->is_action_just_pressed("whistle") && whistle_cd <= 0.0) {
		whistle();
	}
}

void Player::throw_pebble() {
	throw_cd = THROW_COOLDOWN;
	Pebble *pebble = memnew(Pebble);
	// aim direction from body yaw + camera pitch (camera looks along -Z)
	float yaw = get_rotation().y;
	float pitch = cam->get_rotation().x;
	float cp = Math::cos(pitch);
	Vector3 dir(-Math::sin(yaw) * cp, Math::sin(pitch), -Math::cos(yaw) * cp);
	pebble->set_position(cam->get_global_position() + dir * 0.6f);
	get_tree()->get_current_scene()->add_child(pebble);
	pebble->launch(dir * PEBBLE_SPEED + Vector3(0, 2.2f, 0));
}

void Player::whistle() {
	whistle_cd = WHISTLE_COOLDOWN;
	voice_whistle->set_global_position(get_global_position() + Vector3(0, 1.6f, 0));
	voice_whistle->set_pitch_scale(rng.range(0.97f, 1.03f));
	voice_whistle->play();
	GameServices::get_singleton()->emit_sound(get_global_position(), WHISTLE_RADIUS, dj::SOUND_WHISTLE);
}

// Spikes kill the player too -- they are visible and clearly marked.
void Player::on_spike() {
	if (active) {
		freeze();
		GameServices::get_singleton()->notify_player_died("spike");
	}
}

} // namespace godot
