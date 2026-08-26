#include "pebble.h"

#include <godot_cpp/classes/audio_stream.hpp>
#include <godot_cpp/classes/audio_stream_player3d.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/random_number_generator.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/scene_tree_timer.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/scene_tree_timer.hpp>
#include <godot_cpp/classes/random_number_generator.hpp>
#include <godot_cpp/classes/sphere_mesh.hpp>
#include <godot_cpp/classes/sphere_shape3d.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>

#include "common.h"
#include "game_services.h"

namespace godot {

Pebble::Pebble() {
	set("collision_layer", dj::L_PEBBLE);
	// world-only: the pebble sails through enemies, rarely noticeable
	set("collision_mask", dj::L_WORLD);
	set_contact_monitor(true);
	set_max_contacts_reported(4);
}

void Pebble::_bind_methods() {
	ClassDB::bind_method(D_METHOD("on_body_entered", "body"), &Pebble::on_body_entered);
}

void Pebble::_ready() {

	connect("body_entered", Callable(this, "on_body_entered"));

	MeshInstance3D *mesh = memnew(MeshInstance3D);
	Ref<SphereMesh> sphere;
	sphere.instantiate();
	sphere->set_radius(0.07f);
	sphere->set_height(0.14f);
	Ref<StandardMaterial3D> mat;
	mat.instantiate();
	mat->set("albedo_color", Color(0.62f, 0.6f, 0.55f));
	mat->set_roughness(0.8f);
	sphere->set_material(mat);
	mesh->set_mesh(sphere);
	add_child(mesh);

	CollisionShape3D *col = memnew(CollisionShape3D);
	Ref<SphereShape3D> shape;
	shape.instantiate();
	shape->set_radius(0.07f);
	col->set_shape(shape);
	add_child(col);

	voice = memnew(AudioStreamPlayer3D);
	voice->set_stream(dj::load_audio("res://assets/audio/pebble_clack.wav"));
	voice->set_unit_size(7.0f);
	voice->set_max_distance(45.0f);
	add_child(voice);

	// despawn safety net
	get_tree()->create_timer(12.0)->connect("timeout", Callable(this, "queue_free"));
}

void Pebble::launch(const Vector3 &p_vel) {
	set_linear_velocity(p_vel);
	set_angular_velocity(Vector3(
			rng.range(-9, 9), rng.range(-9, 9), rng.range(-9, 9)));
}

void Pebble::on_body_entered(Node * /*p_body*/) {
	if (impacted) {
		return;
	}
	impacted = true;
	voice->set_pitch_scale(rng.range(0.92f, 1.08f));
	voice->play();
	GameServices::get_singleton()->emit_sound(get_global_position(), SOUND_RADIUS, dj::SOUND_PEBBLE);
}

} // namespace godot
