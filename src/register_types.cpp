#include "register_types.h"

#include <gdextension_interface.h>

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

#include "donjon_game.h"
#include "enemy.h"
#include "game_services.h"
#include "hud.h"
#include "level_builder.h"
#include "pebble.h"
#include "player.h"
#include "spike_trap.h"

using namespace godot;

void initialize_donjon3d_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	GDREGISTER_CLASS(DonjonGame);
	GDREGISTER_CLASS(GameServices);
	GDREGISTER_CLASS(LevelBuilder);
	GDREGISTER_CLASS(HUD);
	GDREGISTER_CLASS(Player);
	GDREGISTER_CLASS(Enemy);
	GDREGISTER_CLASS(Pebble);
	GDREGISTER_CLASS(SpikeTrap);
}

void uninitialize_donjon3d_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}

extern "C" {
GDExtensionBool GDE_EXPORT donjon3d_library_init(
		GDExtensionInterfaceGetProcAddress p_get_proc_address,
		const GDExtensionClassLibraryPtr p_library,
		GDExtensionInitialization *r_initialization) {
	GDExtensionBinding::InitObject init_obj(p_get_proc_address, p_library, r_initialization);

	init_obj.register_initializer(initialize_donjon3d_module);
	init_obj.register_terminator(uninitialize_donjon3d_module);
	init_obj.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);

	return init_obj.init();
}
}
