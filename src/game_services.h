#ifndef DONJON_GAME_SERVICES_H
#define DONJON_GAME_SERVICES_H

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <vector>

#include "common.h"

namespace godot {

class Enemy;
class DonjonGame;

// Per-run global services, added as a child of DonjonGame:
//  - registers the input actions at startup
//  - the sound bus: anything that makes noise calls emit_sound() and every
//    registered Enemy gets on_sound_heard() (the "lure by sound" mechanic)
//  - run state: alive counter + forwarding to the DonjonGame orchestrator
class GameServices : public Node {
	GDCLASS(GameServices, Node)

private:
	static GameServices *singleton;
	std::vector<Enemy *> enemies;
	DonjonGame *game = nullptr;
	int alive_enemies = 0;

protected:
	static void _bind_methods() {}

public:
	static GameServices *get_singleton() { return singleton; }

	void _enter_tree() override;
	void _exit_tree() override;

	// must be called once per run, after spawning is known
	void setup_run(int p_enemy_total, DonjonGame *p_game);

	void register_enemy(Enemy *p_enemy);
	void unregister_enemy(Enemy *p_enemy);

	void emit_sound(const Vector3 &p_pos, float p_radius, dj::SoundKind p_kind);

	void notify_enemy_died();
	void notify_player_died(const char *p_reason_key);
	void notify_victory(double p_time);

	int get_alive_enemies() const { return alive_enemies; }
	const std::vector<Enemy *> &get_enemies() const { return enemies; }

private:
	void register_inputs();
};

} // namespace godot

#endif // DONJON_GAME_SERVICES_H
