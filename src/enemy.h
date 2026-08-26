#ifndef DONJON_ENEMY_H
#define DONJON_ENEMY_H

#include <godot_cpp/classes/character_body3d.hpp>
#include <godot_cpp/classes/random_number_generator.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/vector2i.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <vector>

#include "common.h"
#include "level_builder.h"

namespace godot {

class AudioStreamPlayer3D;
class CollisionShape3D;
class Node3D;
class StandardMaterial3D;
class Player;

// Sound-driven stealth AI.
//
// The player hears THESE guys (distinct footstep timbre per type -- that is
// the core "locate by ear" mechanic), while the enemies themselves react to
// noise events broadcast through GameServices: thrown pebbles, whistles and
// other enemies dying all pull them out of their patrol.
//
// States: PATROL -> INVESTIGATE(sound) -> CHASE(sight/contact) -> DEAD(spike)
class Enemy : public CharacterBody3D {
	GDCLASS(Enemy, CharacterBody3D)

public:
	enum State {
		PATROL,
		INVESTIGATE,
		CHASE,
		DEAD,
	};

	struct TypeConfig {
		Color color;
		Vector3 size;
		float patrol_speed;
		float chase_speed;
		float hearing_mult;   // multiplier applied to every sound-event radius
		float stride;         // meters walked per footstep
		float vision_range;
		float fov_half_deg;
		const char *step_path; // res:// path of the footstep WAV
		float step_db;
	};

	// Per-type tuning. Footstep streams are deliberately very different in
	// pitch/timbre/weight so the player can tell WHAT is walking, not just where.
	static const TypeConfig &config_for(char p_type_key);

	// Must be called before add_child().
	void setup(LevelBuilder *p_level, const Vector2i &p_spawn_cell, char p_type_key);

	void _ready() override;
	void _exit_tree() override;
	void _physics_process(double p_delta) override;

	void on_sound_heard(const Vector3 &p_pos, float p_radius, dj::SoundKind p_kind);
	void on_spike();
	void die();
	void freeze() { frozen = true; }

protected:
	static void _bind_methods();

private:
	static constexpr float GRAVITY = 18.0f;
	static constexpr float CATCH_RADIUS = 0.95f;
	static constexpr double REPATH_INTERVAL = 0.35;
	static constexpr double LOSE_SIGHT_TIME = 3.0;

	char type_key = 'g';
	State state = PATROL;

	LevelBuilder *level = nullptr;
	Vector2i spawn_cell;
	Player *player = nullptr;
	bool frozen = false;

	dj::Rng rng;

	Node3D *visual = nullptr;
	CollisionShape3D *col = nullptr;
	StandardMaterial3D *eye_mat = nullptr;
	float base_vis_y = 0.0f;

	AudioStreamPlayer3D *step_voice = nullptr;
	AudioStreamPlayer3D *snap_voice = nullptr;
	AudioStreamPlayer3D *death_voice = nullptr;

	std::vector<Vector2i> path;
	int path_i = 0;
	Vector3 direct_target;
	bool move_direct = false;
	double idle_t = 0.0;
	double look_t = 0.0;
	double repath_t = 0.0;
	double lose_t = 0.0;
	double vis_t = 0.0;
	float bob_t = 0.0f;

	void do_patrol(double p_delta);
	void do_investigate(double p_delta);
	void do_chase(double p_delta);

	void tick_vision(double p_delta);
	void investigate(const Vector3 &p_pos);
	void enter_chase();
	bool can_see(const Player *p_player) const;
	void check_catch();

	void path_to_cell(const Vector2i &p_cell);
	void path_to_point(const Vector3 &p_pos);
	bool move_along(float p_speed, double p_delta);
	bool move_toward_pos(const Vector3 &p_pos, float p_speed, double p_delta);
	void move_horizontally(const Vector3 &p_target, float p_speed);

	void update_facing(double p_delta);
	void update_footsteps(double p_delta);

	void set_eyes(const Color &p_color);
	Player *get_player();

	AudioStreamPlayer3D *make_voice(const char *p_stream_path, float p_vol_db, float p_unit);

private:
	// bound so call_deferred() can reach it (spawning nodes mid-physics-callback)
	void spawn_gibs();
};

} // namespace godot

#endif // DONJON_ENEMY_H
