#include <godot_cpp/classes/engine.hpp>
#include "donjon_game.h"

#include <godot_cpp/classes/audio_stream_player.hpp>
#include <godot_cpp/classes/audio_stream_wav.hpp>
#include <godot_cpp/classes/environment.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/omni_light3d.hpp>
#include <godot_cpp/classes/random_number_generator.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/world_environment.hpp>

#include "enemy.h"
#include "game_services.h"
#include "hud.h"
#include "level_builder.h"
#include "player.h"
#include "spike_trap.h"

namespace godot {

DonjonGame::DonjonGame() {
}

void DonjonGame::_ready() {
	if (godot::Engine::get_singleton()->is_editor_hint()) {
		return;
	}

	// services first: registers inputs and becomes the singleton bus
	services = memnew(GameServices);
	add_child(services);

	setup_environment();

	level = memnew(LevelBuilder);
	add_child(level);
	level->build();

	spawn_entities();
	setup_ambience();

	hud = memnew(HUD);
	add_child(hud);

	services->setup_run((int)enemies.size(), this);

	// intro guidance
	hud->toast(U("听声辨位：每种敌人有不同的脚步声"), 4.0f);
	hud->toast(U("掷石子（左键/E）或吹口哨（Q）把敌人引上地刺"), 4.0f);
	hud->toast(U("小心：地刺对你是致命的"), 3.0f);
}

void DonjonGame::setup_environment() {
	Ref<Environment> env;
	env.instantiate();
	// background/ambient members are property-only in this engine branch
	env->set("background_mode", Environment::BG_COLOR);
	env->set("background_color", Color(0.01, 0.01, 0.02));
	env->set("ambient_light_source", Environment::AMBIENT_SOURCE_COLOR);
	env->set("ambient_light_color", Color(0.45f, 0.5f, 0.62f));
	env->set("ambient_light_energy", 0.22f);
	env->set_fog_enabled(true);
	env->set_fog_light_color(Color(0.03f, 0.03f, 0.06f));
	env->set_fog_density(0.05f);
	env->set_glow_enabled(true);
	env->set_glow_intensity(0.5f);

	WorldEnvironment *we = memnew(WorldEnvironment);
	we->set_environment(env);
	add_child(we);
}

void DonjonGame::spawn_entities() {
	// player
	player = memnew(Player);
	player->set_position(level->world_of(level->get_player_start()));
	add_child(player);

	// spike traps
	for (const Vector2i &c : level->get_spike_cells()) {
		SpikeTrap *trap = memnew(SpikeTrap);
		trap->set_position(level->world_of(c));
		add_child(trap);
	}

	// enemies
	for (const LevelBuilder::Placement &p : level->get_enemy_placements()) {
		Enemy *e = memnew(Enemy);
		e->setup(level, p.cell, p.type);
		add_child(e);
		enemies.push_back(e);
	}
}

void DonjonGame::setup_ambience() {
	// looping dark rumble bed; the WAV's loop is enabled at runtime
	AudioStreamPlayer *amb = memnew(AudioStreamPlayer);
	Ref<AudioStream> stream = ResourceLoader::get_singleton()->load("res://assets/audio/ambience_loop.wav");
	Ref<AudioStreamWAV> wav = Object::cast_to<AudioStreamWAV>(stream.ptr());
	if (wav.is_valid()) {
		wav->set_loop_mode(AudioStreamWAV::LOOP_FORWARD);
		wav->set_loop_begin(0);
		// 16-bit stereo interleaved: 4 bytes per frame
		wav->set_loop_end(wav->get_data().size() / 4);
		amb->set_stream(Ref<AudioStream>(wav.ptr()));
	} else if (stream.is_valid()) {
		amb->set_stream(stream);
	}
	amb->set_volume_db(-8.0f);
	add_child(amb);
	amb->play();

	// a few flickering torch lights as landmarks
	dj::Rng rng;
	rng.set_seed(7);
	Vector2i player_cell = level->get_player_start();
	for (int i = 0; i < 6; i++) {
		Vector2i cell = level->random_floor_cell(rng, player_cell, 5, 40);
		OmniLight3D *torch = memnew(OmniLight3D);
		torch->set_position(level->world_of(cell) + Vector3(0, 2.4f, 0));
		torch->set("light_color", Color(1.0f, 0.62f, 0.28f));
		torch->set("light_energy", 1.1f);
		torch->set("omni_range", 6.5f);
		torch->set("omni_attenuation", 1.4f);
		add_child(torch);
		torches.push_back(torch);
	}
}

void DonjonGame::_process(double p_delta) {
	if (godot::Engine::get_singleton()->is_editor_hint()) {
		return;
	}

	// restart works at any time -- mid-run or from the end overlay.
	// Polled rather than event-driven: see player.cpp note on input events.
	if (Input::get_singleton()->is_action_just_pressed("restart")) {
		Input::get_singleton()->set_mouse_mode(Input::MOUSE_MODE_VISIBLE);
		get_tree()->reload_current_scene();
		return;
	}

	if (state == PLAYING) {
		elapsed += p_delta;
		if (hud != nullptr && services != nullptr) {
			hud->set_status(services->get_alive_enemies(), elapsed);
		}
	}

	// torch flicker
	double t = elapsed;
	for (size_t i = 0; i < torches.size(); i++) {
		float e = 1.1f * (0.85f + 0.12f * (float)Math::sin(t * 11.0 + i * 2.1)
								 + 0.05f * (float)Math::sin(t * 23.0 + i));
		torches[i]->set("light_energy", e);
	}
}


void DonjonGame::on_enemy_died(int p_remaining) {
	// victory resolves through the last kill
	if (state == PLAYING && p_remaining <= 0) {
		state = WON;
		freeze_all();
		hud->show_end(true, "", elapsed);
		AudioStreamPlayer *chime = memnew(AudioStreamPlayer);
		chime->set_stream(dj::load_audio("res://assets/audio/win_chime.wav"));
		chime->set_volume_db(-2.0f);
		add_child(chime);
		chime->play();
		Input::get_singleton()->set_mouse_mode(Input::MOUSE_MODE_VISIBLE);
	}
}

void DonjonGame::on_player_died(const char *p_reason_key) {
	if (state != PLAYING) {
		return;
	}
	state = LOST;
	freeze_all();
	hud->show_end(false, p_reason_key, elapsed);
	AudioStreamPlayer *sting = memnew(AudioStreamPlayer);
	sting->set_stream(dj::load_audio("res://assets/audio/caught_sting.wav"));
	sting->set_volume_db(-2.0f);
	add_child(sting);
	sting->play();
	Input::get_singleton()->set_mouse_mode(Input::MOUSE_MODE_VISIBLE);
}

// kept for symmetry / future use (e.g. timed runs)
void DonjonGame::on_victory(double /*p_time*/) {
}

void DonjonGame::freeze_all() {
	if (player != nullptr) {
		player->freeze();
	}
	for (Enemy *e : enemies) {
		e->freeze();
	}
}

} // namespace godot
