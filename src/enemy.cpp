#include <godot_cpp/classes/engine.hpp>
#include "enemy.h"

#include <godot_cpp/classes/audio_stream.hpp>
#include <godot_cpp/classes/audio_stream_player3d.hpp>
#include <godot_cpp/classes/box_mesh.hpp>
#include <godot_cpp/classes/capsule_shape3d.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/gpu_particles3d.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/particle_process_material.hpp>
#include <godot_cpp/classes/property_tweener.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/callback_tweener.hpp>
#include <godot_cpp/classes/interval_tweener.hpp>
#include <godot_cpp/classes/property_tweener.hpp>
#include <godot_cpp/classes/tween.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>

#include "game_services.h"
#include "player.h"

namespace godot {

const Enemy::TypeConfig &Enemy::config_for(char p_type_key) {
	static const TypeConfig grunt = {
		Color(0.78f, 0.24f, 0.17f), Vector3(0.85f, 1.3f, 0.7f),   // red bruiser
		1.5f, 3.3f,
		1.0f, 1.05f,
		6.5f, 60.0f,
		"res://assets/audio/footstep_grunt.wav", 0.0f,            // dull heavy thuds
	};
	static const TypeConfig stalker = {
		Color(0.55f, 0.29f, 0.74f), Vector3(0.62f, 1.6f, 0.58f),  // slim fast hunter
		2.1f, 4.0f,
		1.35f, 0.72f,
		8.5f, 65.0f,
		"res://assets/audio/footstep_stalker.wav", -2.0f,         // sharp light ticks
	};
	static const TypeConfig brute = {
		Color(0.18f, 0.46f, 0.28f), Vector3(1.25f, 1.65f, 1.05f), // huge slow tank
		1.05f, 2.5f,
		0.72f, 1.35f,
		5.0f, 50.0f,
		"res://assets/audio/footstep_brute.wav", 3.0f,            // deep booming stomps
	};

	switch (p_type_key) {
		case 'g':
			return grunt;
		case 's':
			return stalker;
		default:
			return brute;
	}
}

void Enemy::_bind_methods() {
	ClassDB::bind_method(D_METHOD("on_spike"), &Enemy::on_spike);
	ClassDB::bind_method(D_METHOD("spawn_gibs"), &Enemy::spawn_gibs);
}

void Enemy::setup(LevelBuilder *p_level, const Vector2i &p_spawn_cell, char p_type_key) {
	level = p_level;
	spawn_cell = p_spawn_cell;
	type_key = p_type_key;
}

void Enemy::_ready() {
	if (godot::Engine::get_singleton()->is_editor_hint()) {
		return;
	}

	add_to_group("enemies");

	set("collision_layer", dj::L_ENEMY);
	set("collision_mask", dj::L_WORLD);

	const TypeConfig &cfg = config_for(type_key);

	col = memnew(CollisionShape3D);
	Ref<CapsuleShape3D> capsule;
	capsule.instantiate();
	capsule->set_radius(Math::clamp(cfg.size.x * 0.42f, 0.22f, 0.6f));
	capsule->set_height(cfg.size.y);
	col->set_shape(capsule);
	col->set_position(Vector3(0, cfg.size.y * 0.5f, 0));
	add_child(col);

	visual = memnew(Node3D);
	add_child(visual);
	base_vis_y = cfg.size.y * 0.5f;

	MeshInstance3D *body = memnew(MeshInstance3D);
	Ref<BoxMesh> box;
	box.instantiate();
	box->set_size(cfg.size);
	Ref<StandardMaterial3D> mat;
	mat.instantiate();
	mat->set("albedo_color", cfg.color);
	mat->set_roughness(0.7f);
	body->set_mesh(box);
	body->set("material_override", mat);
	visual->add_child(body);

	// Eyes on the +Z face: yaw is managed so +Z is our facing direction.
	eye_mat = memnew(StandardMaterial3D);
	eye_mat->set("albedo_color", Color(1, 1, 1));
	eye_mat->set("emission_enabled", true);
	eye_mat->set("emission", Color(1, 1, 1));
	eye_mat->set("emission_energy_multiplier", 2.2f);
	for (int side = -1; side <= 1; side += 2) {
		MeshInstance3D *eye = memnew(MeshInstance3D);
		Ref<BoxMesh> eb;
		eb.instantiate();
		eb->set_size(Vector3(0.09f, 0.09f, 0.06f));
		eb->set_material(Ref<StandardMaterial3D>(eye_mat));
		eye->set_mesh(eb);
		eye->set_position(Vector3(side * cfg.size.x * 0.22f, cfg.size.y * 0.68f, cfg.size.z * 0.5f + 0.01f));
		visual->add_child(eye);
	}

	step_voice = make_voice(config_for(type_key).step_path, config_for(type_key).step_db, 6.0f);
	snap_voice = make_voice("res://assets/audio/spike_snap.wav", 0.0f, 8.0f);
	death_voice = make_voice("res://assets/audio/death_growl.wav", 0.0f, 8.0f);

	GameServices::get_singleton()->register_enemy(this);
	player = get_player();

	set_position(level->world_of(spawn_cell));
	vis_t = rng.range(0.0, 0.15);
}

void Enemy::_exit_tree() {
	if (GameServices::get_singleton() != nullptr) {
		GameServices::get_singleton()->unregister_enemy(this);
	}
}

void Enemy::_physics_process(double p_delta) {
	if (godot::Engine::get_singleton()->is_editor_hint()) {
		return;
	}

	if (frozen || state == DEAD) {
		return;
	}
	if (!is_on_floor()) {
		set_velocity(get_velocity() - Vector3(0, GRAVITY * p_delta, 0));
	}

	tick_vision(p_delta);
	switch (state) {
		case PATROL:
			do_patrol(p_delta);
			break;
		case INVESTIGATE:
			do_investigate(p_delta);
			break;
		case CHASE:
			do_chase(p_delta);
			break;
		default:
			break;
	}

	move_and_slide();
	update_facing(p_delta);
	update_footsteps(p_delta);
	check_catch();
}

// -- state implementations ---------------------------------------------------

void Enemy::do_patrol(double p_delta) {
	if (idle_t > 0.0) {
		idle_t -= p_delta;
		if (idle_t <= 0.0) {
			path_to_cell(level->random_floor_cell(rng, level->cell_of(get_global_position()), 2, 9));
		}
		return;
	}
	if (move_along(config_for(type_key).patrol_speed, p_delta)) {
		idle_t = rng.range(0.8, 2.4);
	}
}

void Enemy::do_investigate(double p_delta) {
	if (look_t > 0.0) {
		// arrived at the noise: glance around, then give up
		look_t -= p_delta;
		rotate_y(1.7f * (float)p_delta);
		set_velocity(Vector3(0, get_velocity().y, 0));
		if (look_t <= 0.0) {
			state = PATROL;
			idle_t = 0.3;
		}
		return;
	}
	if (move_along(config_for(type_key).patrol_speed * 1.6f, p_delta)) {
		look_t = 1.5;
	}
}

void Enemy::do_chase(double p_delta) {
	const TypeConfig &cfg = config_for(type_key);
	Player *p = get_player();
	if (p == nullptr || !p->is_active()) {
		state = PATROL;
		return;
	}
	bool seen = can_see(p);
	if (seen) {
		lose_t = 0.0;
		direct_target = p->get_global_position();
	} else {
		lose_t += p_delta;
		if (lose_t > LOSE_SIGHT_TIME) {
			investigate(direct_target); // head to last known position
			return;
		}
	}

	repath_t -= p_delta;
	if (seen && get_global_position().distance_to(direct_target) < 5.0f) {
		move_direct = true; // close-range fury: straight line, traps be damned
		move_toward_pos(direct_target, cfg.chase_speed, p_delta);
	} else if (repath_t <= 0.0 || path.empty()) {
		repath_t = REPATH_INTERVAL;
		path_to_point(direct_target);
	} else {
		move_along(cfg.chase_speed, p_delta);
	}
}

// -- transitions --------------------------------------------------------------

void Enemy::investigate(const Vector3 &p_pos) {
	state = INVESTIGATE;
	set_eyes(Color(1, 1, 1));
	look_t = 0.0;
	path_to_point(p_pos);
}

void Enemy::enter_chase() {
	if (state == DEAD || state == CHASE) {
		return;
	}
	state = CHASE;
	set_eyes(Color(1.0f, 0.15f, 0.1f));
	lose_t = 0.0;
	repath_t = 0.0;
}

void Enemy::on_sound_heard(const Vector3 &p_pos, float p_radius, dj::SoundKind /*p_kind*/) {
	if (frozen || state == DEAD || state == CHASE) {
		return;
	}
	float heard_range = p_radius * config_for(type_key).hearing_mult;
	if (get_global_position().distance_to(p_pos) <= heard_range) {
		investigate(p_pos);
	}
}

void Enemy::tick_vision(double p_delta) {
	vis_t -= p_delta;
	if (vis_t > 0.0) {
		return;
	}
	vis_t = 0.12;
	if (state == CHASE) {
		return;
	}
	Player *p = get_player();
	if (p != nullptr && p->is_active() && can_see(p)) {
		enter_chase();
	}
}

bool Enemy::can_see(const Player *p_player) const {
	const TypeConfig &cfg = config_for(type_key);
	Vector3 eye = get_global_position() + Vector3(0, cfg.size.y * 0.75f, 0);
	Vector3 tgt = p_player->get_global_position() + Vector3(0, 1.4f, 0);
	Vector3 to = tgt - eye;
	if (to.length() > cfg.vision_range) {
		return false;
	}
	// +Z is our facing: after yaw rotation the +Z axis is (sin y, 0, cos y)
	float ry = (float)get_rotation().y;
	Vector3 fwd(std::sin(ry), 0.0f, std::cos(ry));
	if (fwd.dot(to.normalized()) < Math::cos(dj::deg_to_rad(cfg.fov_half_deg))) {
		return false;
	}
	return level->has_los(get_global_position(), p_player->get_global_position());
}

void Enemy::check_catch() {
	if (state == DEAD) {
		return;
	}
	Player *p = get_player();
	if (p != nullptr && p->is_active()
			&& get_global_position().distance_to(p->get_global_position()) < CATCH_RADIUS) {
		p->freeze();
		GameServices::get_singleton()->notify_player_died("caught");
	}
}

// -- movement -----------------------------------------------------------------

void Enemy::path_to_cell(const Vector2i &p_cell) {
	path = level->find_path_cells(level->cell_of(get_global_position()), p_cell);
	path_i = 0;
	move_direct = false;
}

// Path to a world position; if the exact tile is blocked (e.g. it sits on a
// spike), aim for the nearest walkable neighbour instead. The final stretch
// toward the exact point happens in direct mode -- that last bit of straight
// walking is what carries enemies onto the traps.
void Enemy::path_to_point(const Vector3 &p_pos) {
	Vector2i target_cell = level->cell_of(p_pos);
	std::vector<Vector2i> cells = level->find_path_cells(level->cell_of(get_global_position()), target_cell);
	if (cells.empty() && target_cell != level->cell_of(get_global_position())) {
		static const Vector2i dirs[4] = { Vector2i(1, 0), Vector2i(-1, 0), Vector2i(0, 1), Vector2i(0, -1) };
		for (const Vector2i &d : dirs) {
			Vector2i nb = target_cell + d;
			if (level->in_bounds(nb) && !level->astar_is_solid(nb)) {
				cells = level->find_path_cells(level->cell_of(get_global_position()), nb);
				if (!cells.empty()) {
					break;
				}
			}
		}
	}
	path = cells;
	path_i = 0;
	direct_target = p_pos;
	// no grid route (target inside a blocked tile, spike deadlock...):
	// run straight at the point. move_and_slide slides along walls, and a
	// straight crossing of a spike tile is exactly the lure behavior.
	move_direct = cells.empty();
}

// Returns true when the current order is finished (arrived / no route).
bool Enemy::move_along(float p_speed, double /*p_delta*/) {
	if (move_direct) {
		return move_toward_pos(direct_target, p_speed, 0.0);
	}
	if (path.empty()) {
		set_velocity(Vector3(0, get_velocity().y, 0));
		return true;
	}
	Vector3 wp = level->world_of(path[path_i]);
	if (Vector2(get_global_position().x, get_global_position().z)
				.distance_to(Vector2(wp.x, wp.z)) < 0.35f) {
		path_i++;
		if (path_i >= (int)path.size()) {
			set_velocity(Vector3(0, get_velocity().y, 0));
			return true;
		}
		wp = level->world_of(path[path_i]);
	}
	move_horizontally(wp, p_speed);
	return false;
}

bool Enemy::move_toward_pos(const Vector3 &p_pos, float p_speed, double /*p_delta*/) {
	if (get_global_position().distance_to(p_pos) < 0.3f) {
		set_velocity(Vector3(0, get_velocity().y, 0));
		return true;
	}
	move_horizontally(p_pos, p_speed);
	return false;
}

void Enemy::move_horizontally(const Vector3 &p_target, float p_speed) {
	Vector3 dir = p_target - get_global_position();
	dir.y = 0.0f;
	dir = dir.normalized();
	Vector3 vel = get_velocity();
	vel.x = dir.x * p_speed;
	vel.z = dir.z * p_speed;
	set_velocity(vel);
}

void Enemy::update_facing(double p_delta) {
	Vector2 flat(get_velocity().x, get_velocity().z);
	if (flat.length() < 0.2f) {
		return;
	}
	float desired = (float)Math::atan2(flat.x, flat.y); // face along +Z
	set_rotation(Vector3(0, Math::lerp_angle((float)get_rotation().y, desired, (float)(10.0 * p_delta)), 0));
}

void Enemy::update_footsteps(double p_delta) {
	float hs = Vector2(get_velocity().x, get_velocity().z).length();
	if (!is_on_floor() || hs < 0.3f) {
		return;
	}
	// one step every `stride` metres; body bob shares the same clock
	constexpr float kPi = 3.14159265f;
	const TypeConfig &cfg = config_for(type_key);
	int prev = (int)Math::floor(bob_t / kPi);
	bob_t += hs * (float)p_delta * kPi / cfg.stride;
	visual->set_position(Vector3(0, base_vis_y + Math::abs(Math::sin(bob_t)) * 0.07f, 0));
	if ((int)Math::floor(bob_t / kPi) != prev) {
		step_voice->set_pitch_scale(rng.range(0.93f, 1.07f));
		step_voice->play();
	}
}

// -- death --------------------------------------------------------------------

void Enemy::on_spike() {
	die();
}

void Enemy::die() {
	if (state == DEAD) {
		return;
	}
	state = DEAD;
	col->set_deferred("disabled", true);
	set_velocity(Vector3());

	snap_voice->set_pitch_scale(rng.range(0.96f, 1.04f));
	snap_voice->play();
	death_voice->set_pitch_scale(rng.range(0.92f, 1.08f));
	death_voice->play();

	// A death scream carries: nearby enemies come to check on the noise,
	// which lets the player chain-lure them.
	GameServices::get_singleton()->emit_sound(get_global_position(), 12.0f, dj::SOUND_DEATH);
	call_deferred("spawn_gibs");
	GameServices::get_singleton()->notify_enemy_died();

	Ref<Tween> tw = create_tween();
	tw->set_parallel(true);
	tw->tween_property(visual, NodePath("scale:y"), 0.08f, 0.35)
			->set_trans(Tween::TRANS_BACK)
			->set_ease(Tween::EASE_IN);
	tw->tween_property(visual, NodePath("scale:x"), 1.4f, 0.35);
	tw->tween_property(visual, NodePath("scale:z"), 1.4f, 0.35);
	tw->chain()->tween_interval(0.9);
	tw->chain()->tween_callback(Callable(this, "queue_free"));
}

void Enemy::spawn_gibs() {
	if (!is_inside_tree()) {
		return;
	}
	GPUParticles3D *fx = memnew(GPUParticles3D);
	fx->set_one_shot(true);
	fx->set_emitting(false);
	fx->set("explosiveness", 1.0f);
	fx->set_amount(14);
	fx->set_lifetime(0.7);

	Ref<ParticleProcessMaterial> pm;
	pm.instantiate();
	pm->set_direction(Vector3(0, 1, 0));
	pm->set_spread(70.0f);
	pm->set("initial_velocity_min", 2.5f);
	pm->set("initial_velocity_max", 5.0f);
	pm->set_gravity(Vector3(0, -14, 0));
	pm->set_color(config_for(type_key).color);
	fx->set_process_material(pm);

	Ref<BoxMesh> mesh;
	mesh.instantiate();
	mesh->set_size(Vector3(0.12f, 0.12f, 0.12f));
	Ref<StandardMaterial3D> gm;
	gm.instantiate();
	gm->set("albedo_color", config_for(type_key).color);
	mesh->set_material(gm);
	fx->set("draw_pass_1", mesh);

	fx->set_position(get_global_position() + Vector3(0, 0.4f, 0));
	get_tree()->get_current_scene()->add_child(fx);
	fx->set_emitting(true);
	fx->connect("finished", Callable(fx, "queue_free"));
}

// -- helpers -------------------------------------------------------------------

void Enemy::set_eyes(const Color &p_color) {
	eye_mat->set_emission(p_color);
}

Player *Enemy::get_player() {
	if (player != nullptr && player->is_inside_tree()) {
		return player;
	}
	Node *scene = get_tree()->get_current_scene();
	if (scene == nullptr) {
		return nullptr;
	}
	TypedArray<Node> nodes = get_tree()->get_nodes_in_group("player");
	if (nodes.is_empty()) {
		return nullptr;
	}
	player = Object::cast_to<Player>(nodes[0].operator Object *());
	return player;
}

AudioStreamPlayer3D *Enemy::make_voice(const char *p_stream_path, float p_vol_db, float p_unit) {
	AudioStreamPlayer3D *p = memnew(AudioStreamPlayer3D);
	p->set_stream(dj::load_audio(p_stream_path));
	p->set_volume_db(p_vol_db);
	p->set_unit_size(p_unit);
	p->set_max_distance(40.0f);
	add_child(p);
	return p;
}

} // namespace godot
