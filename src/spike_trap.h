#ifndef DONJON_SPIKE_TRAP_H
#define DONJON_SPIKE_TRAP_H

#include <godot_cpp/classes/area3d.hpp>
#include <godot_cpp/variant/color.hpp>

#include <vector>

namespace godot {

class MeshInstance3D;
class StandardMaterial3D;

// A patch of floor spikes. Kills anything that steps on it -- enemy OR player.
// Bright emissive orange so traps read as danger at a glance; the pulse is
// just there to keep them noticeable in the dark.
class SpikeTrap : public Area3D {
	GDCLASS(SpikeTrap, Area3D)

public:
	SpikeTrap();

	void _ready() override;
	void _process(double p_delta) override;

protected:
	static void _bind_methods();

private:
	StandardMaterial3D *mat = nullptr;
	double phase = 0.0;
	bool dangerous = false;     // spikes extended -> kills on enter
	bool prev_dangerous = false;

	std::vector<MeshInstance3D *> spikes;
	std::vector<float> spike_h;

	void on_body_entered(Node *p_body);
};

} // namespace godot

#endif // DONJON_SPIKE_TRAP_H
