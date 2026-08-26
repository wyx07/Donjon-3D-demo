#ifndef DONJON_GAME_H
#define DONJON_GAME_H

#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/node3d.hpp>

#include <vector>

namespace godot {

class GameServices;
class LevelBuilder;
class HUD;
class Player;
class Enemy;
class AudioStreamPlayer;
class OmniLight3D;

// Root orchestrator, used directly as the main scene's root node type.
// Builds the world (environment, level, player, enemies, traps, HUD),
// owns the run state and resolves win/lose.
class DonjonGame : public Node3D {
	GDCLASS(DonjonGame, Node3D)

public:
	enum RunState {
		PLAYING,
		WON,
		LOST,
	};

	DonjonGame();

	void _ready() override;
	void _process(double p_delta) override;

	// callbacks coming back through GameServices
	void on_enemy_died(int p_remaining);
	void on_player_died(const char *p_reason_key);
	void on_victory(double p_time);

protected:
	static void _bind_methods() {}

private:
	RunState state = PLAYING;
	double elapsed = 0.0;

	GameServices *services = nullptr;
	LevelBuilder *level = nullptr;
	HUD *hud = nullptr;
	Player *player = nullptr;

	std::vector<Enemy *> enemies;
	std::vector<OmniLight3D *> torches;

	void setup_environment();
	void spawn_entities();
	void setup_ambience();
	void freeze_all();
};

} // namespace godot

#endif // DONJON_GAME_H
