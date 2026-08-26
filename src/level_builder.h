#ifndef DONJON_LEVEL_BUILDER_H
#define DONJON_LEVEL_BUILDER_H

#include <godot_cpp/classes/a_star_grid2d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/variant/vector2i.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <string>
#include <vector>

#include "common.h"

namespace godot {

class StandardMaterial3D;

// Builds the dungeon and owns grid <-> world conversion plus A* pathfinding.
//
// The map is GENERATED (rooms + corridors): a minimum spanning tree over the
// rooms guarantees every room is reachable, extra corridor edges add loops,
// and corridors always terminate in rooms -- so no dead ends exist by
// construction. A BFS sanity check still runs at build time.
class LevelBuilder : public Node3D {
	GDCLASS(LevelBuilder, Node3D)

public:
	struct Placement {
		char type;
		Vector2i cell;
	};

	void build();

	Vector2i cell_of(const Vector3 &p_pos) const;
	Vector3 world_of(const Vector2i &p_cell) const;
	bool in_bounds(const Vector2i &p_cell) const;
	bool is_wall(const Vector2i &p_cell) const;
	bool is_room(const Vector2i &p_cell) const;

	// Grid path avoiding walls *and* spike tiles: enemies won't willingly
	// route across traps -- luring them across one is exactly the player's job.
	std::vector<Vector2i> find_path_cells(const Vector2i &p_from, const Vector2i &p_to) const;
	bool astar_is_solid(const Vector2i &p_cell) const { return astar->is_point_solid(p_cell); }

	bool has_los(const Vector3 &p_a, const Vector3 &p_b);

	Vector2i random_floor_cell(dj::Rng &p_rng, const Vector2i &p_near,
			int p_min_dist, int p_max_dist) const;

	const Vector2i &get_player_start() const { return player_start; }
	const std::vector<Placement> &get_enemy_placements() const { return enemy_placements; }
	const std::vector<Vector2i> &get_spike_cells() const { return spike_cells; }

protected:
	static void _bind_methods() {}

private:
	static constexpr int GEN_W = 24;
	static constexpr int GEN_H = 14;

	int w = 0;
	int h = 0;
	std::vector<std::string> cells; // generated map, '#' / '.'
	std::vector<char> room_flags; // w*h, 1 = inside a room
	Vector2i player_start;
	std::vector<Placement> enemy_placements;
	std::vector<Vector2i> spike_cells;
	std::vector<Vector2i> floor_cells;

	Ref<AStarGrid2D> astar;

	Ref<StandardMaterial3D> mat_floor;
	Ref<StandardMaterial3D> mat_wall_a;
	Ref<StandardMaterial3D> mat_wall_b;
	Ref<StandardMaterial3D> mat_ceiling;

	void generate_map(dj::Rng &p_rng);
	void make_materials();
	void scan_map();
	void build_geometry();
	void add_box(const Vector3 &p_size, const Vector3 &p_center, const Ref<StandardMaterial3D> &p_mat);
	void setup_astar();
	void validate_connectivity();
};

} // namespace godot

#endif // DONJON_LEVEL_BUILDER_H
