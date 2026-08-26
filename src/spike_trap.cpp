#include <godot_cpp/classes/engine.hpp>
#include "spike_trap.h"

#include <godot_cpp/classes/box_mesh.hpp>
#include <godot_cpp/classes/box_shape3d.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/cylinder_mesh.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/random_number_generator.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>

#include <cmath>

#include "common.h"

namespace godot {

SpikeTrap::SpikeTrap() {
	set("collision_layer", 0);
	set("collision_mask", dj::L_ENEMY | dj::L_PLAYER);
}

void SpikeTrap::_bind_methods() {
	ClassDB::bind_method(D_METHOD("on_body_entered", "body"), &SpikeTrap::on_body_entered);
}

void SpikeTrap::_ready() {
	if (godot::Engine::get_singleton()->is_editor_hint()) {
		return;
	}

	CollisionShape3D *col = memnew(CollisionShape3D);
	Ref<BoxShape3D> box;
	box.instantiate();
	box->set_size(Vector3(1.5f, 1.2f, 1.5f)); // slightly smaller than the tile: forgiving edges
	col->set_shape(box);
	col->set_position(Vector3(0, 0.6f, 0));
	add_child(col);

	// dark base plate
	MeshInstance3D *plate = memnew(MeshInstance3D);
	Ref<BoxMesh> pb;
	pb.instantiate();
	pb->set_size(Vector3(1.9f, 0.06f, 1.9f));
	Ref<StandardMaterial3D> pm;
	pm.instantiate();
	pm->set("albedo_color", Color(0.13f, 0.12f, 0.12f));
	pm->set_metallic(0.4f);
	pm->set_roughness(0.6f);
	pb->set_material(pm);
	plate->set_mesh(pb);
	plate->set_position(Vector3(0, 0.03f, 0));
	add_child(plate);

	mat = memnew(StandardMaterial3D);
	mat->set("albedo_color", Color(0.85f, 0.3f, 0.08f));
	mat->set("emission_enabled", true);
	mat->set("emission", Color(1.0f, 0.36f, 0.1f));
	mat->set("emission_energy_multiplier", 1.8f);
	mat->set_roughness(0.4f);
	mat->set_metallic(0.6f);

	// 3x3 cluster of spikes, staggered heights so it reads as blades
	dj::Rng rng;
	rng.set_seed((int64_t)(get_position().x * 31.0f + get_position().z)); // stable per position
	for (int gx = 0; gx < 3; gx++) {
		for (int gz = 0; gz < 3; gz++) {
			MeshInstance3D *spike = memnew(MeshInstance3D);
			Ref<CylinderMesh> cone;
			cone.instantiate();
			float height = rng.range(0.34f, 0.52f);
			cone->set_top_radius(0.0f);
			cone->set_bottom_radius(0.09f);
			cone->set_height(height);
			cone->set_radial_segments(5);
			cone->set_material(Ref<StandardMaterial3D>(mat));
			spike->set_mesh(cone);
			spike->set_position(Vector3(
					-0.55f + gx * 0.55f, height * 0.5f + 0.05f, -0.55f + gz * 0.55f));
			add_child(spike);
			spikes.push_back(spike);
			spike_h.push_back(height);
		}
	}

	connect("body_entered", Callable(this, "on_body_entered"));
}

void SpikeTrap::_process(double p_delta) {
	if (godot::Engine::get_singleton()->is_editor_hint()) {
		return;
	}

	phase += p_delta;
	mat->set_emission_energy_multiplier(1.7 + Math::sin(phase * 3.0) * 0.45);

	// Spike cycle (total 3.2 s): fast pop-up -> extended/dangerous hold ->
	// retract -> fully retracted SAFE window. The whole trap moves as one.
	// The kill rule is simply "extended equals dangerous": the instant the
	// blades rise past half height the trap can kill, and anything standing
	// inside when the cycle turns gets caught.
	const float period = 3.2f;
	float t = (float)std::fmod(phase, (double)period) / period;
	float s;
	if (t < 0.12f) {
		float k = t / 0.12f;
		s = 0.06f + 0.94f * (1.0f - (1.0f - k) * (1.0f - k)); // ease-out pop
	} else if (t < 0.40f) {
		s = 1.0f; // extended hold
	} else if (t < 0.56f) {
		float k = (t - 0.40f) / 0.16f;
		s = 1.0f - 0.94f * k * k; // ease-in retract
	} else {
		s = 0.06f; // retracted safe window
	}
	dangerous = s > 0.5f;
	if (dangerous && !prev_dangerous) {
		// danger just started: sweep the area -- anything already standing
		// on the trap (walked in during the safe window) gets caught
		TypedArray<Node3D> bodies = get_overlapping_bodies();
		for (int i = 0; i < bodies.size(); i++) {
			Node3D *b = Object::cast_to<Node3D>(bodies[i].operator Object *());
			if (b != nullptr && b->has_method("on_spike")) {
				b->call("on_spike");
			}
		}
	}
	prev_dangerous = dangerous;

	for (size_t i = 0; i < spikes.size(); i++) {
		spikes[i]->set("scale", Vector3(1.0f, s, 1.0f));
		Vector3 pos = spikes[i]->get_position();
		pos.y = spike_h[i] * s * 0.5f + 0.05f; // keep the base planted
		spikes[i]->set_position(pos);
	}
}

void SpikeTrap::on_body_entered(Node *p_body) {
	// only extended spikes hurt; walkers during the safe window are free
	if (!dangerous || !p_body->has_method("on_spike")) {
		return;
	}
	p_body->call("on_spike");
}

} // namespace godot
