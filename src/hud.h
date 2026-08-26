#ifndef DONJON_HUD_H
#define DONJON_HUD_H

#include <godot_cpp/classes/canvas_layer.hpp>
#include <godot_cpp/variant/string.hpp>

#include <vector>

namespace godot {

class Label;
class ColorRect;

// In-game UI: crosshair, status line, control hints, toast messages and the
// end-of-run overlay. All built from code; text is Chinese (UTF-8).
class HUD : public CanvasLayer {
	GDCLASS(HUD, CanvasLayer)

public:
	HUD();

	void _ready() override;
	void _process(double p_delta) override;

	void set_status(int p_remaining, double p_time);
	void toast(const String &p_msg, float p_hold = 3.2f);
	void show_end(bool p_win, const char *p_reason_key, double p_time);

protected:
	static void _bind_methods() {}

private:
	Label *status = nullptr;
	Label *toast_label = nullptr;
	ColorRect *end_dim = nullptr;
	Label *end_title = nullptr;
	Label *end_sub = nullptr;

	std::vector<String> queue;
	std::vector<float> queue_hold;
	float hold_time = 0.0f;
	float fade_time = 0.0f;

	void push_toast(const String &p_msg, float p_hold);
};

} // namespace godot

#endif // DONJON_HUD_H
