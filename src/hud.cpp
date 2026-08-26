#include <godot_cpp/classes/engine.hpp>
#include "hud.h"

#include <godot_cpp/classes/color_rect.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/core/math.hpp>

#include "common.h"

namespace godot {

// NOTE: this engine branch exposes several Control members as pure properties
// (offset_left, horizontal_alignment, ...), so they are set via Object::set().

static Label *make_label(Node *p_parent, const String &p_text, int p_font_size,
		const Color &p_color) {
	Label *l = memnew(Label);
	l->set_text(p_text);
	l->add_theme_font_size_override("font_size", p_font_size);
	l->add_theme_color_override("font_color", p_color);
	l->add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.85f));
	l->add_theme_constant_override("outline_size", 6);
	p_parent->add_child(l);
	return l;
}

static void place(Control *p_ctrl, Control::LayoutPreset p_preset,
		double p_left, double p_top, double p_right, double p_bottom) {
	p_ctrl->set_anchors_preset(p_preset);
	p_ctrl->set("offset_left", p_left);
	p_ctrl->set("offset_top", p_top);
	p_ctrl->set("offset_right", p_right);
	p_ctrl->set("offset_bottom", p_bottom);
}

HUD::HUD() {
}

void HUD::_ready() {
	// crosshair: tiny dot at screen center
	ColorRect *cross = memnew(ColorRect);
	cross->set_color(Color(1, 1, 1, 0.75f));
	place(cross, Control::PRESET_CENTER, -2, -2, 2, 2);
	add_child(cross);

	status = make_label(this, "", 16, Color(0.9f, 0.9f, 0.92f));
	place(status, Control::PRESET_TOP_LEFT, 14, 10, 500, 34);

	Label *hints = make_label(this,
			U("WASD 移动 · 鼠标 观察 · 左键/E 掷石 · Q 口哨 · Esc 鼠标 · R 重开"),
			14, Color(0.62f, 0.64f, 0.7f));
	place(hints, Control::PRESET_BOTTOM_LEFT, 14, -34, 900, -10);

	toast_label = make_label(this, "", 20, Color(1.0f, 0.78f, 0.3f));
	place(toast_label, Control::PRESET_CENTER_BOTTOM, -400, -110, 400, -76);
	toast_label->set("horizontal_alignment", HORIZONTAL_ALIGNMENT_CENTER);

	// end-of-run overlay (hidden until the run resolves)
	end_dim = memnew(ColorRect);
	end_dim->set_anchors_preset(Control::PRESET_FULL_RECT);
	end_dim->set_color(Color(0, 0, 0, 0.55f));
	end_dim->set_visible(false);
	add_child(end_dim);

	end_title = make_label(end_dim, "", 42, Color(1, 1, 1));
	place(end_title, Control::PRESET_CENTER, -320, -70, 320, 0);
	end_title->set("horizontal_alignment", HORIZONTAL_ALIGNMENT_CENTER);

	end_sub = make_label(end_dim, "", 20, Color(0.8f, 0.82f, 0.85f));
	place(end_sub, Control::PRESET_CENTER, -320, 10, 320, 50);
	end_sub->set("horizontal_alignment", HORIZONTAL_ALIGNMENT_CENTER);
}

void HUD::_process(double p_delta) {
	if (godot::Engine::get_singleton()->is_editor_hint()) {
		return;
	}

	if (toast_label == nullptr) {
		return;
	}
	if (fade_time > 0.0f) {
		fade_time -= (float)p_delta;
		float alpha = 1.0f;
		if (fade_time < 0.5f) {
			alpha = Math::max(0.0f, fade_time / 0.5f);
		}
		Color c(1.0f, 0.78f, 0.3f, alpha);
		toast_label->add_theme_color_override("font_color", c);
		if (fade_time <= 0.0f) {
			toast_label->set_text("");
			if (!queue.empty()) {
				push_toast(queue.front(), queue_hold.front());
				queue.erase(queue.begin());
				queue_hold.erase(queue_hold.begin());
			}
		}
	}
}

void HUD::set_status(int p_remaining, double p_time) {
	if (status == nullptr) {
		return;
	}
	int m = (int)(p_time / 60.0);
	int s = (int)Math::fmod(p_time, 60.0);
	status->set_text(U("剩余敌人 ") + String::num_int64(p_remaining)
			+ U("   用时 ") + String::num_int64(m).pad_zeros(2) + ":" + String::num_int64(s).pad_zeros(2));
}

void HUD::toast(const String &p_msg, float p_hold) {
	if (fade_time > 0.0f) {
		queue.push_back(p_msg);
		queue_hold.push_back(p_hold);
		// keep the queue bounded: drop the oldest if it grows silly
		if (queue.size() > 4) {
			queue.erase(queue.begin());
			queue_hold.erase(queue_hold.begin());
		}
		return;
	}
	push_toast(p_msg, p_hold);
}

void HUD::push_toast(const String &p_msg, float p_hold) {
	toast_label->set_text(p_msg);
	toast_label->add_theme_color_override("font_color", Color(1.0f, 0.78f, 0.3f, 1.0f));
	hold_time = p_hold;
	fade_time = p_hold;
}

void HUD::show_end(bool p_win, const char *p_reason_key, double p_time) {
	end_dim->set_visible(true);
	int m = (int)(p_time / 60.0);
	int s = (int)Math::fmod(p_time, 60.0);
	String time_str = String::num_int64(m).pad_zeros(2) + ":" + String::num_int64(s).pad_zeros(2);

	if (p_win) {
		end_title->set_text(U("区域已清剿"));
		end_title->add_theme_color_override("font_color", Color(0.55f, 1.0f, 0.6f));
		end_sub->set_text(U("用时 ") + time_str + U(" · 按 R 重新开始"));
	} else {
		end_title->set_text(
				String(p_reason_key) == "spike" ? U("你踩中了地刺") : U("你被抓住了"));
		end_title->add_theme_color_override("font_color", Color(1.0f, 0.4f, 0.35f));
		end_sub->set_text(U("按 R 重新开始"));
	}
}

} // namespace godot
