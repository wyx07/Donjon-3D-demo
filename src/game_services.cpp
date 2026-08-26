#include "game_services.h"

#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/input_map.hpp>

#include "donjon_game.h"
#include "enemy.h"

namespace godot {

GameServices *GameServices::singleton = nullptr;

void GameServices::_enter_tree() {
	singleton = this;
	register_inputs();
}

void GameServices::_exit_tree() {
	if (singleton == this) {
		singleton = nullptr;
	}
	enemies.clear();
	game = nullptr;
}

void GameServices::setup_run(int p_enemy_total, DonjonGame *p_game) {
	alive_enemies = p_enemy_total;
	game = p_game;
}

void GameServices::register_enemy(Enemy *p_enemy) {
	enemies.push_back(p_enemy);
}

void GameServices::unregister_enemy(Enemy *p_enemy) {
	for (auto it = enemies.begin(); it != enemies.end(); ++it) {
		if (*it == p_enemy) {
			enemies.erase(it);
			return;
		}
	}
}

void GameServices::emit_sound(const Vector3 &p_pos, float p_radius, dj::SoundKind p_kind) {
	// copy the list: handlers may transition states but not unregister mid-loop
	std::vector<Enemy *> listeners = enemies;
	for (Enemy *e : listeners) {
		e->on_sound_heard(p_pos, p_radius, p_kind);
	}
}

void GameServices::notify_enemy_died() {
	alive_enemies -= 1;
	if (game != nullptr) {
		game->on_enemy_died(alive_enemies);
	}
}

void GameServices::notify_player_died(const char *p_reason_key) {
	if (game != nullptr) {
		game->on_player_died(p_reason_key);
	}
}

void GameServices::notify_victory(double p_time) {
	if (game != nullptr) {
		game->on_victory(p_time);
	}
}

// Input actions are registered at runtime instead of project.godot so the
// whole binding lives next to the code that uses it.
void GameServices::register_inputs() {
	InputMap *im = InputMap::get_singleton();

	auto add_key = [&](const StringName &p_action, Key p_keycode) {
		if (!im->has_action(p_action)) {
			im->add_action(p_action);
		}
		Ref<InputEventKey> ev;
		ev.instantiate();
		ev->set_physical_keycode(p_keycode);
		im->action_add_event(p_action, ev);
	};

	add_key("move_forward", KEY_W);
	add_key("move_back", KEY_S);
	add_key("move_left", KEY_A);
	add_key("move_right", KEY_D);
	add_key("throw", KEY_E);
	add_key("whistle", KEY_Q);
	add_key("restart", KEY_R);
	add_key("toggle_mouse", KEY_ESCAPE);

	if (!im->has_action("throw")) {
		im->add_action("throw");
	}
	Ref<InputEventMouseButton> mb;
	mb.instantiate();
	mb->set_button_index(MOUSE_BUTTON_LEFT);
	im->action_add_event("throw", mb);
}

} // namespace godot
