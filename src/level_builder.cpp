#include "level_builder.h"

#include <godot_cpp/classes/box_mesh.hpp>
#include <godot_cpp/classes/box_shape3d.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/physics_direct_space_state3d.hpp>
#include <godot_cpp/classes/physics_ray_query_parameters3d.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/static_body3d.hpp>
#include <godot_cpp/classes/world3d.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>

namespace godot {

void LevelBuilder::build() {
	// fresh random seed per run (printed so runs can be reproduced)
	uint64_t seed = (uint64_t)std::chrono::steady_clock::now().time_since_epoch().count();
	dj::Rng rng;
	rng.set_seed((int64_t)seed);
	UtilityFunctions::print(String("[Level] seed: ") + String::num_int64((int64_t)seed));

	generate_map(rng);

	h = (int)cells.size();
	w = (int)cells[0].size();
	make_materials();
	scan_map();
	build_geometry();
	setup_astar();
	validate_connectivity();
}

Vector2i LevelBuilder::cell_of(const Vector3 &p_pos) const {
	return Vector2i((int)Math::floor(p_pos.x / dj::TILE), (int)Math::floor(p_pos.z / dj::TILE));
}

Vector3 LevelBuilder::world_of(const Vector2i &p_cell) const {
	// NOTE: AStarGrid2D point positions sit on cell TOP-LEFT corners (verified
	// against the engine) -- we never use get_point_path(); we only take
	// integer cell ids and convert to the cell CENTER ourselves right here.
	return Vector3((p_cell.x + 0.5f) * dj::TILE, 0.0f, (p_cell.y + 0.5f) * dj::TILE);
}

bool LevelBuilder::in_bounds(const Vector2i &p_cell) const {
	return p_cell.x >= 0 && p_cell.y >= 0 && p_cell.x < w && p_cell.y < h;
}

bool LevelBuilder::is_wall(const Vector2i &p_cell) const {
	if (!in_bounds(p_cell)) {
		return true;
	}
	return cells[p_cell.y][p_cell.x] == '#';
}

bool LevelBuilder::is_room(const Vector2i &p_cell) const {
	if (!in_bounds(p_cell)) {
		return false;
	}
	return room_flags[p_cell.y * w + p_cell.x] != 0;
}

std::vector<Vector2i> LevelBuilder::find_path_cells(const Vector2i &p_from, const Vector2i &p_to) const {
	std::vector<Vector2i> out;
	if (!in_bounds(p_from) || !in_bounds(p_to)) {
		return out;
	}
	if (astar->is_point_solid(p_to)) {
		return out;
	}
	if (p_from == p_to) {
		out.push_back(p_to);
		return out;
	}
	TypedArray<Vector2i> ids = astar->get_id_path(p_from, p_to);
	out.reserve(ids.size());
	for (int i = 0; i < ids.size(); i++) {
		out.push_back(ids[i]);
	}
	return out;
}

bool LevelBuilder::has_los(const Vector3 &p_a, const Vector3 &p_b) {
	Ref<PhysicsRayQueryParameters3D> q = PhysicsRayQueryParameters3D::create(
			p_a + Vector3(0, 1.3, 0), p_b + Vector3(0, 1.3, 0), dj::L_WORLD);
	Dictionary hit = get_world_3d()->get_direct_space_state()->intersect_ray(q);
	return hit.is_empty();
}

Vector2i LevelBuilder::random_floor_cell(dj::Rng &p_rng, const Vector2i &p_near,
		int p_min_dist, int p_max_dist) const {
	for (int attempt = 0; attempt < 40; attempt++) {
		const Vector2i &c = floor_cells[p_rng.range_int(0, (int)floor_cells.size() - 1)];
		int d = Math::abs(c.x - p_near.x) + Math::abs(c.y - p_near.y);
		if (d >= p_min_dist && d <= p_max_dist && !astar->is_point_solid(c)) {
			return c;
		}
	}
	return p_near;
}

// -- procedural layout --------------------------------------------------------
//
// 1. place 6..7 rooms (2-3 tiles, non-overlapping with a 1-tile margin)
// 2. connect rooms with a minimum spanning tree (Prim) => every room reachable
// 3. add a few extra corridor edges for loops
// 4. corridors are L-shaped and always terminate inside a room, and rooms are
//    >= 2x2 => no dead ends exist by construction
// 5. player spawns in the most isolated room, enemies spread over the rest,
//    spikes sit on corridor tiles (the natural lure path)

void LevelBuilder::generate_map(dj::Rng &p_rng) {
	cells.assign(GEN_H, std::string(GEN_W, '#'));
	room_flags.assign(GEN_W * GEN_H, 0);

	struct Room {
		Rect2i rect;
	};
	std::vector<Room> rooms;

	auto overlaps = [&](const Rect2i &r) -> bool {
		Rect2i grown = r.grow(1);
		for (const Room &other : rooms) {
			if (grown.intersects(other.rect)) {
				return true;
			}
		}
		return false;
	};

	int target_rooms = p_rng.range_int(6, 7);
	for (int attempt = 0; attempt < 500 && (int)rooms.size() < target_rooms; attempt++) {
		int rw = p_rng.range_int(2, 3);
		int rh = p_rng.range_int(2, 3);
		Rect2i r(p_rng.range_int(1, GEN_W - rw - 2), p_rng.range_int(1, GEN_H - rh - 2), rw, rh);
		if (overlaps(r)) {
			continue;
		}
		rooms.push_back({ r });
	}
	if (rooms.size() < 4) {
		// safety net: fixed half-and-half layout so the grid always works
		rooms.clear();
		rooms.push_back({ Rect2i(3, 3, 3, 3) });
		rooms.push_back({ Rect2i(17, 3, 3, 3) });
		rooms.push_back({ Rect2i(3, 9, 3, 2) });
		rooms.push_back({ Rect2i(17, 9, 3, 2) });
		rooms.push_back({ Rect2i(10, 6, 3, 3) });
	}

	for (const Room &r : rooms) {
		for (int y = r.rect.position.y; y < r.rect.position.y + r.rect.size.y; y++) {
			for (int x = r.rect.position.x; x < r.rect.position.x + r.rect.size.x; x++) {
				cells[y][x] = '.';
				room_flags[y * GEN_W + x] = 1;
			}
		}
	}

	auto center = [&](const Room &r) -> Vector2i {
		return Vector2i(r.rect.position.x + r.rect.size.x / 2,
				r.rect.position.y + r.rect.size.y / 2);
	};
	auto dist_rooms = [&](int a, int b) -> int {
		Vector2i ca = center(rooms[a]);
		Vector2i cb = center(rooms[b]);
		return Math::abs(ca.x - cb.x) + Math::abs(ca.y - cb.y);
	};
	auto carve_l_corridor = [&](Vector2i a, Vector2i b) {
		int x = a.x, y = a.y;
		int step_x = b.x > a.x ? 1 : -1;
		while (x != b.x) {
			if (y >= 0 && y < GEN_H && x >= 0 && x < GEN_W) {
				cells[y][x] = '.';
			}
			x += step_x;
		}
		int step_y = b.y > a.y ? 1 : -1;
		while (y != b.y) {
			if (y >= 0 && y < GEN_H && x >= 0 && x < GEN_W) {
				cells[y][x] = '.';
			}
			y += step_y;
		}
		if (y >= 0 && y < GEN_H && x >= 0 && x < GEN_W) {
			cells[y][x] = '.';
		}
	};

	// Prim's MST over room centers
	int n = (int)rooms.size();
	std::vector<char> in_tree(n, 0);
	std::vector<int> min_d(n, -1);
	std::vector<int> min_from(n, 0);
	in_tree[0] = 1;
	for (int i = 1; i < n; i++) {
		min_d[i] = dist_rooms(0, i);
		min_from[i] = 0;
	}
	std::vector<Vector2i> edges;
	for (int k = 1; k < n; k++) {
		int pick = -1;
		int best = 1 << 30;
		for (int i = 0; i < n; i++) {
			if (!in_tree[i] && min_d[i] >= 0 && min_d[i] < best) {
				best = min_d[i];
				pick = i;
			}
		}
		if (pick < 0) {
			break; // shouldn't happen with the safety-net rooms
		}
		in_tree[pick] = 1;
		edges.push_back(Vector2i(min_from[pick], pick));
		for (int i = 0; i < n; i++) {
			if (!in_tree[i]) {
				int d = dist_rooms(pick, i);
				if (min_d[i] < 0 || d < min_d[i]) {
					min_d[i] = d;
					min_from[i] = pick;
				}
			}
		}
	}
	// couple of extra edges => loops, more interesting sneaking routes
	for (int extra = 0; extra < 2; extra++) {
		int a = p_rng.range_int(0, n - 1);
		int b = p_rng.range_int(0, n - 1);
		if (a != b) {
			edges.push_back(Vector2i(a, b));
		}
	}
	for (const Vector2i &e : edges) {
		carve_l_corridor(center(rooms[e.x]), center(rooms[e.y]));
	}

	// -- placement ---------------------------------------------------------

	// player: the room farthest from every other room (quietest corner)
	int player_room = 0;
	int worst = -1;
	for (int i = 0; i < n; i++) {
		int total = 0;
		for (int j = 0; j < n; j++) {
			total += dist_rooms(i, j);
		}
		if (total > worst) {
			worst = total;
			player_room = i;
		}
	}
	Room &pr = rooms[player_room];
	player_start = center(pr);

	// enemies: one per room (farthest rooms first), never the player room
	std::vector<int> order;
	for (int i = 0; i < n; i++) {
		if (i != player_room) {
			order.push_back(i);
		}
	}
	std::stable_sort(order.begin(), order.end(),
			[&](int a, int b) { return dist_rooms(a, player_room) > dist_rooms(b, player_room); });
	const char enemy_types[3] = { 'g', 's', 'b' };
	int enemies_left = 5;
	for (int idx : order) {
		if (enemies_left <= 0) {
			break;
		}
		Room &r = rooms[idx];
		Vector2i cell(r.rect.position.x + p_rng.range_int(0, r.rect.size.x - 1),
				r.rect.position.y + p_rng.range_int(0, r.rect.size.y - 1));
		enemy_placements.push_back({ enemy_types[p_rng.range_int(0, 2)], cell });
		enemies_left--;
	}
	while (enemies_left > 0) {
		const Room &r = rooms[order[p_rng.range_int(0, (int)order.size() - 1)]];
		Vector2i cell(r.rect.position.x + p_rng.range_int(0, r.rect.size.x - 1),
				r.rect.position.y + p_rng.range_int(0, r.rect.size.y - 1));
		enemy_placements.push_back({ enemy_types[p_rng.range_int(0, 2)], cell });
		enemies_left--;
	}

	// spikes: corridor tiles only (the natural lure path), 5 distinct ones
	std::vector<Vector2i> corridor_tiles;
	for (int y = 0; y < GEN_H; y++) {
		for (int x = 0; x < GEN_W; x++) {
			if (cells[y][x] == '.' && room_flags[y * GEN_W + x] == 0) {
				corridor_tiles.push_back(Vector2i(x, y));
			}
		}
	}
	int spike_count = Math::min(5, (int)corridor_tiles.size());
	for (int i = 0; i < spike_count; i++) {
		int k = p_rng.range_int(0, (int)corridor_tiles.size() - 1);
		Vector2i c = corridor_tiles[k];
		corridor_tiles.erase(corridor_tiles.begin() + k);
		cells[c.y][c.x] = 'x'; // scan_map() collects these into spike_cells
	}
}

void LevelBuilder::make_materials() {
	mat_floor.instantiate();
	mat_floor->set("albedo_color", Color(0.09, 0.09, 0.11));
	mat_floor->set_roughness(1.0);

	mat_wall_a.instantiate();
	mat_wall_a->set("albedo_color", Color(0.135, 0.135, 0.165));
	mat_wall_a->set_roughness(0.95);
	mat_wall_b.instantiate();
	mat_wall_b->set("albedo_color", Color(0.16, 0.16, 0.195));
	mat_wall_b->set_roughness(0.95);

	mat_ceiling.instantiate();
	mat_ceiling->set("albedo_color", Color(0.055, 0.055, 0.075));
	mat_ceiling->set_roughness(1.0);
}

void LevelBuilder::scan_map() {
	// spike placements come from the map tiles; enemies come from the
	// generator (they never write characters into the map), so only clear
	// the spike/floor sets here.
	spike_cells.clear();
	floor_cells.clear();
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			char ch = cells[y][x];
			Vector2i cell(x, y);
			switch (ch) {
				case 'g':
				case 's':
				case 'b':
					enemy_placements.push_back({ ch, cell });
					floor_cells.push_back(cell);
					break;
				case 'x':
					spike_cells.push_back(cell);
					break;
				default:
					if (ch == '.') {
						floor_cells.push_back(cell);
					}
					break;
			}
		}
	}
}

void LevelBuilder::build_geometry() {
	// Floor & ceiling: single slabs over the whole map.
	add_box(Vector3(w * dj::TILE, 0.2f, h * dj::TILE),
			Vector3(w * dj::TILE * 0.5f, -0.1f, h * dj::TILE * 0.5f), mat_floor);
	add_box(Vector3(w * dj::TILE, 0.2f, h * dj::TILE),
			Vector3(w * dj::TILE * 0.5f, dj::WALL_H + 0.1f, h * dj::TILE * 0.5f), mat_ceiling);

	// Walls merged into horizontal runs to keep node count low.
	for (int y = 0; y < h; y++) {
		int x = 0;
		while (x < w) {
			if (cells[y][x] == '#') {
				int run_start = x;
				while (x < w && cells[y][x] == '#') {
					x++;
				}
				int run_len = x - run_start;
				const Ref<StandardMaterial3D> &mat = (y % 2 == 0) ? mat_wall_a : mat_wall_b;
				add_box(Vector3(run_len * dj::TILE, dj::WALL_H, dj::TILE),
						Vector3((run_start + run_len * 0.5f) * dj::TILE, dj::WALL_H * 0.5f,
								(y + 0.5f) * dj::TILE),
						mat);
			} else {
				x++;
			}
		}
	}
}

void LevelBuilder::add_box(const Vector3 &p_size, const Vector3 &p_center,
		const Ref<StandardMaterial3D> &p_mat) {
	StaticBody3D *body = memnew(StaticBody3D);
	body->set("collision_layer", dj::L_WORLD);
	body->set("collision_mask", 0);

	MeshInstance3D *mesh = memnew(MeshInstance3D);
	Ref<BoxMesh> box;
	box.instantiate();
	box->set_size(p_size);
	box->set_material(p_mat);
	mesh->set_mesh(box);
	body->add_child(mesh);

	CollisionShape3D *col = memnew(CollisionShape3D);
	Ref<BoxShape3D> shape;
	shape.instantiate();
	shape->set_size(p_size);
	col->set_shape(shape);
	body->add_child(col);

	body->set_position(p_center);
	add_child(body);
}

void LevelBuilder::setup_astar() {
	astar.instantiate();
	astar->set_region(Rect2i(0, 0, w, h));
	astar->set_cell_size(Vector2(1, 1));
	// 4-directional pathing: enemies walk square grid lines -- no diagonal
	// corner-cutting through walls, no "two obstacles dead-lock" edge cases
	astar->set_diagonal_mode(AStarGrid2D::DIAGONAL_MODE_NEVER);
	astar->set_default_compute_heuristic(AStarGrid2D::HEURISTIC_MANHATTAN);
	astar->set_default_estimate_heuristic(AStarGrid2D::HEURISTIC_MANHATTAN);
	astar->update();

	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			if (cells[y][x] == '#') {
				astar->set_point_solid(Vector2i(x, y), true);
			}
		}
	}
	// Spike tiles are pathing-blocked (AI routes around them) but remain
	// physically enterable -- the Area3D on the trap does the killing.
	for (const Vector2i &c : spike_cells) {
		astar->set_point_solid(c, true);
	}
}

// Dev safety net: BFS from the player start over every non-wall tile;
// anything unreachable gets reported instead of silently breaking the run.
void LevelBuilder::validate_connectivity() {
	std::vector<char> visited(w * h, 0);
	std::vector<Vector2i> queue;
	Vector2i start = player_start;
	visited[start.y * w + start.x] = 1;
	queue.push_back(start);
	while (!queue.empty()) {
		Vector2i c = queue.back();
		queue.pop_back();
		static const Vector2i dirs[4] = { Vector2i(1, 0), Vector2i(-1, 0), Vector2i(0, 1), Vector2i(0, -1) };
		for (const Vector2i &d : dirs) {
			Vector2i n = c + d;
			if (in_bounds(n) && !visited[n.y * w + n.x] && !is_wall(n)) {
				visited[n.y * w + n.x] = 1;
				queue.push_back(n);
			}
		}
	}

	std::vector<String> bad;
	char buf[128];
	for (const Placement &p : enemy_placements) {
		if (!visited[p.cell.y * w + p.cell.x]) {
			snprintf(buf, sizeof(buf), "enemy '%c' @ %d,%d", p.type, p.cell.x, p.cell.y);
			bad.push_back(String::utf8(buf));
		}
	}
	for (const Vector2i &c : spike_cells) {
		if (!visited[c.y * w + c.x]) {
			snprintf(buf, sizeof(buf), "spike @ %d,%d", c.x, c.y);
			bad.push_back(String::utf8(buf));
		}
	}
	if (bad.empty()) {
		UtilityFunctions::print(String("[Level] map OK: ") + String::num_int64(enemy_placements.size())
				+ " enemies, " + String::num_int64(spike_cells.size()) + " spikes, all reachable");
	} else {
		String joined;
		for (size_t i = 0; i < bad.size(); i++) {
			if (i > 0) {
				joined += ", ";
			}
			joined += bad[i];
		}
		UtilityFunctions::push_error(String("[Level] unreachable placements: ") + joined);
	}
}

} // namespace godot
