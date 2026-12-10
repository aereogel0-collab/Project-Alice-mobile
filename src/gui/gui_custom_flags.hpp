#pragma once
// Custom satellites' flags from the add-on assets in alice_extras/ (nations/custom_flags.hpp):
//  - the flag designer: a pattern with its colours and up to four symbols, each with its own colour, size and place
//    (dragged on the big preview), like Age of History 2's flag editor;
//  - "Search more": every flag of the library as (flag) - name blocks under a search box.
// Both open from the custom release panel (gui_custom_release.hpp) and write into its draft.

#include "gui_element_types.hpp"
#include "custom_nations.hpp"
#include "custom_flags.hpp"
#include "simple_fs.hpp"
#include "text.hpp"

namespace ui {

inline void custom_release_refresh(sys::state& state) {
	if(state.ui_state.custom_release_root)
		state.ui_state.custom_release_root->impl_on_update(state);
}

inline void custom_release_click_sound(sys::state& state) {
	sound::play_interface_sound(state, sound::get_click_sound(state), state.user_settings.interface_volume * state.user_settings.master_volume);
}

inline void custom_release_frame(sys::state& state, float x, float y, float w, float h, float t, float r, float g, float b) {
	ogl::render_colored_rect(state, x, y, w, t, r, g, b, ui::rotation::upright, false, false);
	ogl::render_colored_rect(state, x, y + h - t, w, t, r, g, b, ui::rotation::upright, false, false);
	ogl::render_colored_rect(state, x, y, t, h, r, g, b, ui::rotation::upright, false, false);
	ogl::render_colored_rect(state, x + w - t, y, t, h, r, g, b, ui::rotation::upright, false, false);
}

inline void custom_release_fill(sys::state& state, float x, float y, float w, float h, uint32_t c) {
	ogl::render_colored_rect(state, x, y, w, h, float(c & 0xFF) / 255.0f, float((c >> 8) & 0xFF) / 255.0f,
		float((c >> 16) & 0xFF) / 255.0f, ui::rotation::upright, false, false);
}

class custom_release_key_text : public simple_text_element_base {
public:
	std::string_view key;
	void on_create(sys::state& state) noexcept override {
		simple_text_element_base::on_create(state);
		black_text = false;
	}
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::produce_simple_string(state, key));
	}
};

// a wider palette than the satellite's map colours: heraldic and modern flag colours
inline constexpr std::array<uint32_t, 32> flag_palette = {
	nations::custom::rgb(255, 255, 255), nations::custom::rgb(0, 0, 0), nations::custom::rgb(206, 17, 38), nations::custom::rgb(140, 20, 30),
	nations::custom::rgb(0, 56, 168), nations::custom::rgb(0, 33, 71), nations::custom::rgb(100, 160, 225), nations::custom::rgb(0, 122, 61),
	nations::custom::rgb(0, 70, 40), nations::custom::rgb(252, 209, 22), nations::custom::rgb(212, 160, 30), nations::custom::rgb(240, 120, 20),
	nations::custom::rgb(110, 40, 140), nations::custom::rgb(110, 70, 35), nations::custom::rgb(128, 128, 128), nations::custom::rgb(200, 200, 200),
	nations::custom::rgb(128, 0, 32), nations::custom::rgb(220, 20, 60), nations::custom::rgb(0, 160, 200), nations::custom::rgb(0, 128, 128),
	nations::custom::rgb(128, 128, 0), nations::custom::rgb(120, 200, 60), nations::custom::rgb(240, 150, 180), nations::custom::rgb(200, 30, 140),
	nations::custom::rgb(210, 180, 140), nations::custom::rgb(245, 235, 200), nations::custom::rgb(60, 60, 60), nations::custom::rgb(80, 220, 220),
	nations::custom::rgb(60, 40, 130), nations::custom::rgb(34, 90, 34), nations::custom::rgb(255, 153, 51), nations::custom::rgb(90, 0, 0),
};

// ---------------------------------------------------------------------------------------------------------------------
// shared bits

// a GL texture from straight-alpha pixels (mipmapped), 0 if empty
inline GLuint custom_flags_upload(nations::custom_flags::image const& img) {
	if(!img.valid())
		return 0;
	auto handle = ogl::make_gl_texture(const_cast<uint8_t*>(img.rgba.data()), uint32_t(img.w), uint32_t(img.h), 4);
	if(handle)
		ogl::set_gltex_parameters(handle, GL_TEXTURE_2D, GL_LINEAR_MIPMAP_NEAREST, GL_CLAMP_TO_EDGE);
	return handle;
}

inline void custom_flags_delete(GLuint& handle) {
	if(handle)
		glDeleteTextures(1, &handle);
	handle = 0;
}

// the satellite's flag as it will look (used by the panel's preview): designer, library, copied or pattern
inline uint64_t custom_flags_key(sys::custom_nation_design const& d, sys::custom_flag_design const& f) {
	uint64_t key = 1469598103934665603ull;
	auto mix = [&](void const* p, size_t n) {
		auto const* b = static_cast<uint8_t const*>(p);
		for(size_t i = 0; i < n; ++i)
			key = (key ^ b[i]) * 1099511628211ull;
	};
	mix(&f, sizeof(f));
	mix(&d.flag_colors, sizeof(d.flag_colors));
	mix(&d.flag_pattern, sizeof(d.flag_pattern));
	mix(&d.flag_copy_of, sizeof(d.flag_copy_of));
	return key;
}

class custom_flags_text : public simple_text_element_base {
public:
	void on_create(sys::state& state) noexcept override {
		simple_text_element_base::on_create(state);
		black_text = false;
	}
};

// a text element made from another text definition of the same window, placed and sized here
inline std::unique_ptr<custom_flags_text> custom_flags_make_text(sys::state& state, dcon::gui_def_id def, int16_t x, int16_t y, int16_t w, int16_t h) {
	auto t = make_element_by_type<custom_flags_text>(state, def);
	t->base_data.position.x = x;
	t->base_data.position.y = y;
	t->base_data.size.x = w;
	t->base_data.size.y = h;
	return t;
}

// ---------------------------------------------------------------------------------------------------------------------
// flag designer

struct flag_designer_state {
	sys::custom_flag_design work;
	uint8_t target = 0;      // colour being painted: 0 background, 1..5 pattern layers, 6 the selected symbol
	int8_t selected = -1;    // symbol slot being edited
	uint8_t tab = 0;         // 0 patterns, 1 symbols
	int32_t first_row[2] = { 0, 0 };
};
inline flag_designer_state flag_designer;

inline uint32_t flag_designer_layer_count(sys::state& state) {
	auto const& w = flag_designer.work;
	if(!w.division)
		return 0;
	auto const* info = nations::custom_flags::find_division(state, uint16_t(w.division - 1));
	return info ? std::min(uint32_t(info->layers) - 1, sys::custom_flag_design::max_layers) : 0;
}

inline uint32_t& flag_designer_target_color(sys::state& state) {
	auto& w = flag_designer.work;
	auto t = flag_designer.target;
	if(t == 6 && flag_designer.selected >= 0 && w.symbols[flag_designer.selected].symbol)
		return w.symbols[flag_designer.selected].color;
	if(t >= 1 && t <= 5 && uint32_t(t) <= flag_designer_layer_count(state))
		return w.layer_colors[t - 1];
	return w.background;
}

inline void flag_designer_refresh(sys::state& state) {
	if(state.ui_state.flag_designer_window)
		state.ui_state.flag_designer_window->impl_on_update(state);
}

inline int32_t flag_designer_symbol_count() {
	int32_t n = 0;
	for(auto const& s : flag_designer.work.symbols)
		n += s.symbol ? 1 : 0;
	return n;
}

// the big preview: tap or drag to move the selected symbol
class flag_designer_preview : public element_base {
	GLuint texture = 0;
	uint64_t key = 0;
public:
	~flag_designer_preview() {
		custom_flags_delete(texture);
	}
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		return (type == mouse_probe_type::click) ? message_result::consumed : message_result::unseen;
	}
	bool keeps_touch_drag() noexcept override {
		return true;
	}
	void move_to(sys::state& state, int32_t x, int32_t y) {
		auto& d = flag_designer;
		if(d.selected < 0 || !d.work.symbols[d.selected].symbol)
			return;
		auto& s = d.work.symbols[d.selected];
		s.x = int16_t(std::clamp(int32_t(float(x) * 1000.0f / float(base_data.size.x)), 0, 1000));
		s.y = int16_t(std::clamp(int32_t(float(y) * 1000.0f / float(base_data.size.y)), 0, 1000));
		flag_designer_refresh(state);
	}
	message_result on_lbutton_down(sys::state& state, int32_t x, int32_t y, sys::key_modifiers mods) noexcept override {
		state.ui_state.drag_target = this;
		move_to(state, x, y);
		return message_result::consumed;
	}
	void on_drag(sys::state& state, int32_t oldx, int32_t oldy, int32_t x, int32_t y, sys::key_modifiers mods) noexcept override {
		auto loc = get_absolute_location(state, *this);
		move_to(state, x - loc.x, y - loc.y);
	}
	void render(sys::state& state, int32_t x, int32_t y) noexcept override {
		auto const& w = flag_designer.work;
		uint64_t k = custom_flags_key(sys::custom_nation_design{}, w);
		if(k != key || !texture) {
			custom_flags_delete(texture);
			texture = custom_flags_upload(nations::custom_flags::compose(state, w));
			key = k;
		}
		float const fw = float(base_data.size.x), fh = float(base_data.size.y);
		custom_release_fill(state, float(x) - 3.0f, float(y) - 3.0f, fw + 6.0f, fh + 6.0f, 0x00141414);
		if(texture)
			ogl::render_textured_rect(state, ogl::color_modification::none, float(x), float(y), fw, fh, texture, ui::rotation::upright, false, false);
		// where the selected symbol sits
		if(flag_designer.selected >= 0 && w.symbols[flag_designer.selected].symbol) {
			auto const& s = w.symbols[flag_designer.selected];
			float sh = float(s.size) / 1000.0f * fh;
			float sw = sh;
			if(auto const* pic = nations::custom_flags::symbol_picture(state, uint16_t(s.symbol - 1)))
				sw = sh * float(pic->w) / float(pic->h);
			float const cx = float(x) + float(s.x) / 1000.0f * fw, cy = float(y) + float(s.y) / 1000.0f * fh;
			float const l = std::max(float(x), cx - sw / 2.0f - 2.0f), t = std::max(float(y), cy - sh / 2.0f - 2.0f);
			float const r = std::min(float(x) + fw, cx + sw / 2.0f + 2.0f), b = std::min(float(y) + fh, cy + sh / 2.0f + 2.0f);
			if(r > l && b > t)
				custom_release_frame(state, l, t, r - l, b - t, 2.0f, 0.95f, 0.80f, 0.30f);
		}
	}
};

// the colours being painted: background, each pattern layer, the selected symbol
class flag_designer_target_chip : public element_base {
public:
	uint8_t target = 0;
	bool active(sys::state& state) const {
		if(target == 0)
			return true;
		if(target == 6)
			return flag_designer.selected >= 0 && flag_designer.work.symbols[flag_designer.selected].symbol;
		return uint32_t(target) <= flag_designer_layer_count(state);
	}
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		if(!active(state))
			return message_result::unseen;
		return (type == mouse_probe_type::click || type == mouse_probe_type::tooltip) ? message_result::consumed : message_result::unseen;
	}
	message_result on_lbutton_down(sys::state& state, int32_t x, int32_t y, sys::key_modifiers mods) noexcept override {
		flag_designer.target = target;
		custom_release_click_sound(state);
		flag_designer_refresh(state);
		return message_result::consumed;
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto box = text::open_layout_box(contents, 0);
		std::string t = target == 0 ? text::produce_simple_string(state, "vanilla_flag_background")
			: target == 6 ? text::produce_simple_string(state, "vanilla_flag_symbol_colour")
			: text::produce_simple_string(state, "vanilla_flag_layer") + " " + std::to_string(target);
		text::add_to_layout_box(state, contents, box, t);
		text::close_layout_box(contents, box);
	}
	void render(sys::state& state, int32_t x, int32_t y) noexcept override {
		if(!active(state))
			return;
		auto& w = flag_designer.work;
		uint32_t c = target == 0 ? w.background : target == 6 ? w.symbols[flag_designer.selected].color : w.layer_colors[target - 1];
		float const fw = float(base_data.size.x), fh = float(base_data.size.y);
		if(flag_designer.target == target)
			custom_release_frame(state, float(x) - 2.0f, float(y) - 2.0f, fw + 4.0f, fh + 4.0f, 3.0f, 0.95f, 0.80f, 0.30f);
		custom_release_fill(state, float(x), float(y), fw, fh, 0x00141414);
		custom_release_fill(state, float(x) + 2.0f, float(y) + 2.0f, fw - 4.0f, fh - 4.0f, c);
		// a small mark tells what the chip paints: the symbol for the symbol colour, a band for the layers
		if(target == 6) {
			custom_release_fill(state, float(x) + fw / 2.0f - 4.0f, float(y) + fh / 2.0f - 4.0f, 8.0f, 8.0f, (c & 0xFF) + ((c >> 8) & 0xFF) + ((c >> 16) & 0xFF) > 380 ? 0x00202020 : 0x00F0F0F0);
		} else if(target > 0) {
			custom_release_fill(state, float(x) + 2.0f, float(y) + fh - 6.0f, fw - 4.0f, 4.0f, 0x00202020);
		}
	}
};

class flag_designer_swatch : public element_base {
public:
	uint8_t index = 0;
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		return type == mouse_probe_type::click ? message_result::consumed : message_result::unseen;
	}
	message_result on_lbutton_down(sys::state& state, int32_t x, int32_t y, sys::key_modifiers mods) noexcept override {
		flag_designer_target_color(state) = flag_palette[index];
		custom_release_click_sound(state);
		flag_designer_refresh(state);
		return message_result::consumed;
	}
	void render(sys::state& state, int32_t x, int32_t y) noexcept override {
		auto const c = flag_palette[index];
		bool const chosen = flag_designer_target_color(state) == c;
		float const fw = float(base_data.size.x), fh = float(base_data.size.y);
		custom_release_fill(state, float(x), float(y), fw, fh, chosen ? 0x00F0F0F0 : 0x00141414);
		custom_release_fill(state, float(x) + 2.0f, float(y) + 2.0f, fw - 4.0f, fh - 4.0f, c);
	}
};

// symbol slots: tap one to edit it, an empty one adds a symbol; the last chip removes the selected one
class flag_designer_slot : public element_base {
	GLuint texture = 0;
	uint16_t texture_symbol = 0;
public:
	int8_t slot = 0; // -1: remove button
	~flag_designer_slot() {
		custom_flags_delete(texture);
	}
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		return (type == mouse_probe_type::click || type == mouse_probe_type::tooltip) ? message_result::consumed : message_result::unseen;
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto box = text::open_layout_box(contents, 0);
		if(slot < 0)
			text::add_to_layout_box(state, contents, box, text::produce_simple_string(state, "vanilla_flag_remove_symbol"));
		else if(flag_designer.work.symbols[slot].symbol)
			text::add_to_layout_box(state, contents, box, text::produce_simple_string(state, "vanilla_flag_symbol") + " " + std::to_string(slot + 1));
		else
			text::add_to_layout_box(state, contents, box, text::produce_simple_string(state, "vanilla_flag_add_symbol"));
		text::close_layout_box(contents, box);
	}
	message_result on_lbutton_down(sys::state& state, int32_t x, int32_t y, sys::key_modifiers mods) noexcept override {
		auto& d = flag_designer;
		if(slot < 0) {
			if(d.selected >= 0) {
				d.work.symbols[d.selected] = sys::custom_flag_symbol{};
				d.work.symbols[d.selected].symbol = 0;
				d.selected = -1;
				for(int8_t i = 0; i < int8_t(sys::custom_flag_design::max_symbols); ++i) {
					if(d.work.symbols[i].symbol) {
						d.selected = i;
						break;
					}
				}
				if(d.target == 6 && d.selected < 0)
					d.target = 0;
			}
		} else if(d.work.symbols[slot].symbol) {
			d.selected = slot;
			d.target = 6;
			d.tab = 1;
		} else {
			// a new symbol: the first one of the list, white, in the middle; then the list to change it
			auto const& symbols = nations::custom_flags::get(state).symbols;
			if(!symbols.empty()) {
				d.work.symbols[slot] = nations::custom_flags::default_symbol(state, symbols.front().number, flag_palette[0]);
				d.selected = slot;
				d.target = 6;
				d.tab = 1;
			}
		}
		custom_release_click_sound(state);
		flag_designer_refresh(state);
		return message_result::consumed;
	}
	void render(sys::state& state, int32_t x, int32_t y) noexcept override {
		auto const& d = flag_designer;
		float const fw = float(base_data.size.x), fh = float(base_data.size.y);
		bool const selected = slot >= 0 && d.selected == slot;
		if(selected)
			custom_release_frame(state, float(x) - 2.0f, float(y) - 2.0f, fw + 4.0f, fh + 4.0f, 3.0f, 0.95f, 0.80f, 0.30f);
		custom_release_fill(state, float(x), float(y), fw, fh, 0x00141414);
		custom_release_fill(state, float(x) + 2.0f, float(y) + 2.0f, fw - 4.0f, fh - 4.0f, 0x00404040);
		float const cx = float(x) + fw / 2.0f, cy = float(y) + fh / 2.0f;
		if(slot < 0) { // minus
			custom_release_fill(state, cx - 8.0f, cy - 1.5f, 16.0f, 3.0f, d.selected >= 0 ? 0x00F0F0F0 : 0x00808080);
			return;
		}
		auto const& s = d.work.symbols[slot];
		if(!s.symbol) { // plus
			custom_release_fill(state, cx - 7.0f, cy - 1.5f, 14.0f, 3.0f, 0x00C0C0C0);
			custom_release_fill(state, cx - 1.5f, cy - 7.0f, 3.0f, 14.0f, 0x00C0C0C0);
			return;
		}
		if(texture_symbol != s.symbol || !texture) {
			custom_flags_delete(texture);
			if(auto const* pic = nations::custom_flags::symbol_picture(state, uint16_t(s.symbol - 1)))
				texture = custom_flags_upload(*pic);
			texture_symbol = s.symbol;
		}
		if(texture)
			ogl::render_textured_rect(state, ogl::color_modification::none, float(x) + 4.0f, float(y) + 4.0f, fw - 8.0f, fh - 8.0f, texture, ui::rotation::upright, false, false);
	}
};

// patterns (in the current colours) or symbols, a page at a time; drag up/down to scroll
class flag_designer_grid : public element_base {
	std::unordered_map<uint32_t, GLuint> symbol_textures;
	std::unordered_map<uint32_t, GLuint> pattern_textures;
	uint64_t pattern_colours = 0;
public:
	~flag_designer_grid() {
		for(auto& [k, t] : symbol_textures)
			custom_flags_delete(t);
		for(auto& [k, t] : pattern_textures)
			custom_flags_delete(t);
	}
	int32_t cols() const {
		return flag_designer.tab == 0 ? 5 : 10;
	}
	int32_t rows() const {
		return flag_designer.tab == 0 ? 6 : 8;
	}
	int32_t cell_w() const {
		return base_data.size.x / cols();
	}
	int32_t cell_h() const {
		return base_data.size.y / rows();
	}
	int32_t item_count(sys::state& state) const {
		auto& c = nations::custom_flags::get(state);
		return flag_designer.tab == 0 ? int32_t(c.divisions.size()) + 1 : int32_t(c.symbols.size());
	}
	int32_t total_rows(sys::state& state) const {
		return (item_count(state) + cols() - 1) / cols();
	}
	void clamp_rows(sys::state& state) {
		auto& r = flag_designer.first_row[flag_designer.tab];
		r = std::clamp(r, 0, std::max(0, total_rows(state) - rows()));
	}
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		return (type == mouse_probe_type::click || type == mouse_probe_type::scroll) ? message_result::consumed : message_result::unseen;
	}
	int32_t touch_scroll_step() noexcept override {
		return cell_h();
	}
	message_result on_scroll(sys::state& state, int32_t x, int32_t y, float amount, sys::key_modifiers mods) noexcept override {
		flag_designer.first_row[flag_designer.tab] -= int32_t(amount);
		clamp_rows(state);
		flag_designer_refresh(state);
		return message_result::consumed;
	}
	message_result on_lbutton_down(sys::state& state, int32_t x, int32_t y, sys::key_modifiers mods) noexcept override {
		auto& d = flag_designer;
		int32_t const col = x / cell_w(), row = y / cell_h();
		if(col < 0 || col >= cols() || row < 0 || row >= rows())
			return message_result::consumed;
		int32_t const index = (d.first_row[d.tab] + row) * cols() + col;
		if(index >= item_count(state))
			return message_result::consumed;
		auto& c = nations::custom_flags::get(state);
		if(d.tab == 0) {
			// index 0 is the plain background
			d.work.division = index == 0 ? uint16_t(0) : uint16_t(c.divisions[index - 1].number + 1);
			if(d.target >= 1 && d.target <= 5 && uint32_t(d.target) > flag_designer_layer_count(state))
				d.target = 0;
		} else {
			auto const number = c.symbols[index].number;
			if(d.selected < 0 || !d.work.symbols[d.selected].symbol) {
				for(int8_t i = 0; i < int8_t(sys::custom_flag_design::max_symbols); ++i) {
					if(!d.work.symbols[i].symbol) {
						d.selected = i;
						d.work.symbols[i] = nations::custom_flags::default_symbol(state, number, flag_palette[0]);
						break;
					}
				}
			} else {
				// a different symbol in the same place and colour
				auto& s = d.work.symbols[d.selected];
				auto fresh = nations::custom_flags::default_symbol(state, number, s.color);
				s.symbol = fresh.symbol;
				s.size = fresh.size;
			}
			d.target = 6;
		}
		custom_release_click_sound(state);
		flag_designer_refresh(state);
		return message_result::consumed;
	}
	GLuint pattern_texture(sys::state& state, int32_t index) {
		auto& w = flag_designer.work;
		uint64_t colours = 1469598103934665603ull;
		auto mix = [&](uint32_t v) { colours = (colours ^ v) * 1099511628211ull; };
		mix(w.background);
		for(auto c : w.layer_colors)
			mix(c);
		if(colours != pattern_colours) {
			for(auto& [k, t] : pattern_textures)
				custom_flags_delete(t);
			pattern_textures.clear();
			pattern_colours = colours;
		}
		if(auto it = pattern_textures.find(uint32_t(index)); it != pattern_textures.end())
			return it->second;
		auto& c = nations::custom_flags::get(state);
		sys::custom_flag_design sample;
		sample.background = w.background;
		for(uint32_t i = 0; i < sys::custom_flag_design::max_layers; ++i)
			sample.layer_colors[i] = w.layer_colors[i];
		sample.division = index == 0 ? uint16_t(0) : uint16_t(c.divisions[index - 1].number + 1);
		auto handle = custom_flags_upload(nations::custom_flags::compose(state, sample, 68, 44));
		pattern_textures.insert_or_assign(uint32_t(index), handle);
		return handle;
	}
	GLuint symbol_texture(sys::state& state, uint16_t number) {
		if(auto it = symbol_textures.find(number); it != symbol_textures.end())
			return it->second;
		GLuint handle = 0;
		if(auto const* pic = nations::custom_flags::symbol_picture(state, number))
			handle = custom_flags_upload(*pic);
		symbol_textures.insert_or_assign(number, handle);
		return handle;
	}
	void render(sys::state& state, int32_t x, int32_t y) noexcept override {
		auto& d = flag_designer;
		clamp_rows(state);
		auto& c = nations::custom_flags::get(state);
		int32_t const cw = cell_w(), ch = cell_h();
		custom_release_fill(state, float(x) - 2.0f, float(y) - 2.0f, float(base_data.size.x) + 4.0f, float(base_data.size.y) + 4.0f, 0x00262626);
		for(int32_t row = 0; row < rows(); ++row) {
			for(int32_t col = 0; col < cols(); ++col) {
				int32_t const index = (d.first_row[d.tab] + row) * cols() + col;
				if(index >= item_count(state))
					return;
				float const cx = float(x + col * cw), cy = float(y + row * ch);
				bool chosen = false;
				GLuint tex = 0;
				float tw = float(cw - 8), th = float(ch - 8);
				if(d.tab == 0) {
					uint16_t const div = index == 0 ? uint16_t(0) : uint16_t(c.divisions[index - 1].number + 1);
					chosen = d.work.division == div;
					tex = pattern_texture(state, index);
					th = std::min(th, tw * 44.0f / 68.0f);
					tw = th * 68.0f / 44.0f;
				} else {
					auto const number = c.symbols[index].number;
					chosen = d.selected >= 0 && d.work.symbols[d.selected].symbol == number + 1;
					tex = symbol_texture(state, number);
					if(auto const* pic = nations::custom_flags::symbol_picture(state, number)) {
						float const ar = float(pic->w) / float(pic->h);
						if(ar > 1.0f)
							th = tw / ar;
						else
							tw = th * ar;
					}
				}
				float const ox = cx + (float(cw) - tw) / 2.0f, oy = cy + (float(ch) - th) / 2.0f;
				if(chosen)
					custom_release_frame(state, ox - 3.0f, oy - 3.0f, tw + 6.0f, th + 6.0f, 2.0f, 0.95f, 0.80f, 0.30f);
				if(tex)
					ogl::render_textured_rect(state, ogl::color_modification::none, ox, oy, tw, th, tex, ui::rotation::upright, false, false);
			}
		}
	}
};

class flag_designer_title : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::produce_simple_string(state, "vanilla_flag_designer"));
	}
};

class flag_designer_size_text : public custom_release_key_text {
public:
	void on_update(sys::state& state) noexcept override {
		auto const& d = flag_designer;
		if(d.selected >= 0 && d.work.symbols[d.selected].symbol)
			set_text(state, text::produce_simple_string(state, "vanilla_flag_size") + " " + std::to_string((d.work.symbols[d.selected].size + 5) / 10) + "%");
		else
			set_text(state, text::produce_simple_string(state, "vanilla_flag_size") + " -");
	}
};

template<int32_t Step>
class flag_designer_size_button : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		disabled = flag_designer.selected < 0 || !flag_designer.work.symbols[flag_designer.selected].symbol;
	}
	void button_action(sys::state& state) noexcept override {
		auto& d = flag_designer;
		if(d.selected < 0 || !d.work.symbols[d.selected].symbol)
			return;
		auto& s = d.work.symbols[d.selected];
		// finer steps for small symbols
		int32_t const step = s.size < 200 ? 10 : s.size < 600 ? 25 : 50;
		s.size = uint16_t(std::clamp(int32_t(s.size) + Step * step, 30, 2000));
		flag_designer_refresh(state);
	}
};

class flag_designer_centre_button : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		disabled = flag_designer.selected < 0 || !flag_designer.work.symbols[flag_designer.selected].symbol;
	}
	void button_action(sys::state& state) noexcept override {
		auto& d = flag_designer;
		if(d.selected < 0)
			return;
		d.work.symbols[d.selected].x = 500;
		d.work.symbols[d.selected].y = 500;
		flag_designer_refresh(state);
	}
};

template<uint8_t Tab>
class flag_designer_tab_button : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		disabled = flag_designer.tab == Tab; // the open list
	}
	void button_action(sys::state& state) noexcept override {
		flag_designer.tab = Tab;
		flag_designer_refresh(state);
	}
};

class flag_designer_page_text : public custom_release_key_text {
public:
	flag_designer_grid* grid = nullptr;
	void on_update(sys::state& state) noexcept override {
		if(!grid)
			return;
		int32_t const per = grid->rows();
		int32_t const pages = std::max(1, (grid->total_rows(state) + per - 1) / per);
		int32_t const page = std::min(pages, flag_designer.first_row[flag_designer.tab] / per + 1);
		set_text(state, text::produce_simple_string(state, "vanilla_flag_page") + " " + std::to_string(page) + "/" + std::to_string(pages));
	}
};

template<int32_t Dir>
class flag_designer_page_button : public button_element_base {
public:
	flag_designer_grid* grid = nullptr;
	void button_action(sys::state& state) noexcept override {
		if(!grid)
			return;
		flag_designer.first_row[flag_designer.tab] += Dir * grid->rows();
		grid->clamp_rows(state);
		flag_designer_refresh(state);
	}
};

class flag_designer_done_button : public button_element_base {
public:
	void button_action(sys::state& state) noexcept override {
		auto& f = nations::custom::draft.data.flag;
		f = flag_designer.work;
		f.mode = 1;
		nations::custom::draft.picking_flag = false;
		if(parent)
			parent->set_visible(state, false);
		if(state.ui_state.custom_release_window)
			state.ui_state.custom_release_window->set_visible(state, true);
		custom_release_refresh(state);
	}
};

class custom_flags_cancel_button : public button_element_base {
public:
	void button_action(sys::state& state) noexcept override {
		if(parent)
			parent->set_visible(state, false);
		if(state.ui_state.custom_release_window)
			state.ui_state.custom_release_window->set_visible(state, true);
		custom_release_refresh(state);
	}
};

class flag_designer_window : public window_element_base {
public:
	flag_designer_grid* grid = nullptr;
	flag_designer_page_text* page_text = nullptr;
	flag_designer_page_button<-1>* page_prev = nullptr;
	flag_designer_page_button<1>* page_next = nullptr;

	void on_create(sys::state& state) noexcept override {
		window_element_base::on_create(state);
		auto add = [&](std::unique_ptr<element_base> e, int16_t px, int16_t py, int16_t w, int16_t h) {
			e->base_data.position.x = px;
			e->base_data.position.y = py;
			e->base_data.size.x = w;
			e->base_data.size.y = h;
			add_child_to_front(std::move(e));
		};
		add(std::make_unique<flag_designer_preview>(), 37, 96, 300, 194);
		for(uint8_t t = 0; t < 7; ++t) {
			auto chip = std::make_unique<flag_designer_target_chip>();
			chip->target = t;
			add(std::move(chip), int16_t(36 + t * 43), 330, 38, 26);
		}
		for(uint8_t i = 0; i < uint8_t(flag_palette.size()); ++i) {
			auto sw = std::make_unique<flag_designer_swatch>();
			sw->index = i;
			add(std::move(sw), int16_t(34 + (i % 8) * 38), int16_t(368 + (i / 8) * 25), 36, 23);
		}
		for(int8_t s = 0; s < int8_t(sys::custom_flag_design::max_symbols); ++s) {
			auto slot = std::make_unique<flag_designer_slot>();
			slot->slot = s;
			add(std::move(slot), int16_t(146 + s * 40), 468, 36, 32);
		}
		{
			auto remove = std::make_unique<flag_designer_slot>();
			remove->slot = -1;
			add(std::move(remove), 310, 468, 30, 32);
		}
		auto g = std::make_unique<flag_designer_grid>();
		grid = g.get();
		add(std::move(g), 370, 140, 500, 396);
		if(page_text)
			page_text->grid = grid;
		if(page_prev)
			page_prev->grid = grid;
		if(page_next)
			page_next->grid = grid;
	}

	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override {
		auto key_text = [&](std::string_view key) {
			auto ptr = make_element_by_type<custom_release_key_text>(state, id);
			ptr->key = key;
			return ptr;
		};
		if(name == "background") {
			auto ptr = make_element_by_type<opaque_element_base>(state, id);
			ptr->base_data.size = base_data.size;
			return ptr;
		} else if(name == "banner") {
			return make_element_by_type<image_element_base>(state, id);
		} else if(name == "title") {
			return make_element_by_type<flag_designer_title>(state, id);
		} else if(name == "colours_label") {
			return key_text("vanilla_flag_colours");
		} else if(name == "symbols_label") {
			return key_text("vanilla_flag_symbols_label");
		} else if(name == "size_minus") {
			return make_element_by_type<flag_designer_size_button<-1>>(state, id);
		} else if(name == "size_plus") {
			return make_element_by_type<flag_designer_size_button<1>>(state, id);
		} else if(name == "size_value") {
			return make_element_by_type<flag_designer_size_text>(state, id);
		} else if(name == "centre_symbol") {
			return make_element_by_type<flag_designer_centre_button>(state, id);
		} else if(name == "tab_patterns") {
			return make_element_by_type<flag_designer_tab_button<0>>(state, id);
		} else if(name == "tab_symbols") {
			return make_element_by_type<flag_designer_tab_button<1>>(state, id);
		} else if(name == "page_prev") {
			auto ptr = make_element_by_type<flag_designer_page_button<-1>>(state, id);
			page_prev = ptr.get();
			return ptr;
		} else if(name == "page_next") {
			auto ptr = make_element_by_type<flag_designer_page_button<1>>(state, id);
			page_next = ptr.get();
			return ptr;
		} else if(name == "page_text") {
			auto ptr = make_element_by_type<flag_designer_page_text>(state, id);
			page_text = ptr.get();
			return ptr;
		} else if(name == "hint") {
			return key_text("vanilla_flag_designer_hint");
		} else if(name == "cancel") {
			return make_element_by_type<custom_flags_cancel_button>(state, id);
		} else if(name == "done") {
			return make_element_by_type<flag_designer_done_button>(state, id);
		}
		return nullptr;
	}
};

// starts from the satellite's designer flag if it has one, otherwise from its current colours
inline void open_flag_designer(sys::state& state) {
	if(!state.ui_state.flag_designer_window || !nations::custom_flags::editor_available(state))
		return;
	auto& d = flag_designer;
	auto const& draft = nations::custom::draft.data;
	d = flag_designer_state{};
	if(draft.flag.mode == 1) {
		d.work = draft.flag;
	} else {
		d.work = sys::custom_flag_design{};
		d.work.background = draft.design.flag_colors[0];
		d.work.layer_colors[0] = draft.design.flag_colors[1];
		d.work.layer_colors[1] = draft.design.flag_colors[2];
		d.work.layer_colors[2] = flag_palette[1];
		d.work.layer_colors[3] = flag_palette[9];
		d.work.layer_colors[4] = flag_palette[7];
		for(auto& s : d.work.symbols)
			s.symbol = 0;
	}
	for(int8_t i = 0; i < int8_t(sys::custom_flag_design::max_symbols); ++i) {
		if(d.work.symbols[i].symbol) {
			d.selected = i;
			break;
		}
	}
	nations::custom::draft.picking_flag = false;
	if(state.ui_state.custom_release_window)
		state.ui_state.custom_release_window->set_visible(state, false);
	state.ui_state.flag_designer_window->set_visible(state, true);
	state.ui_state.custom_release_root->move_child_to_front(state.ui_state.flag_designer_window);
	state.ui_state.flag_designer_window->impl_on_update(state);
}

// ---------------------------------------------------------------------------------------------------------------------
// flag library ("Search more")

struct flag_library_state {
	std::vector<uint32_t> results; // indexes into the catalogue's library
	std::string query;
	int32_t first_row = 0;
};
inline flag_library_state flag_library;

inline constexpr int32_t flag_library_cols = 3;
inline constexpr int32_t flag_library_rows = 7;

inline void flag_library_filter(sys::state& state) {
	auto& c = nations::custom_flags::get(state);
	nations::custom_flags::refresh_library_names(state);
	auto& r = flag_library.results;
	r.clear();
	std::string q;
	for(char ch : flag_library.query)
		q.push_back((ch >= 'A' && ch <= 'Z') ? char(ch - 'A' + 'a') : ch);
	while(!q.empty() && q.back() == ' ')
		q.pop_back();
	for(uint32_t i = 0; i < c.library.size(); ++i) {
		if(q.empty() || c.library[i].search.find(q) != std::string::npos)
			r.push_back(i);
	}
	// by name
	std::stable_sort(r.begin(), r.end(), [&](uint32_t a, uint32_t b) {
		return c.library[a].display < c.library[b].display;
	});
	flag_library.first_row = 0;
}

inline void flag_library_refresh(sys::state& state) {
	if(state.ui_state.flag_library_window)
		state.ui_state.flag_library_window->impl_on_update(state);
}

inline int32_t flag_library_total_rows() {
	return (int32_t(flag_library.results.size()) + flag_library_cols - 1) / flag_library_cols;
}

inline void flag_library_clamp() {
	flag_library.first_row = std::clamp(flag_library.first_row, 0, std::max(0, flag_library_total_rows() - flag_library_rows));
}

// one (flag) - name block; its place in the grid decides which result it shows
class flag_library_block : public element_base {
public:
	int32_t place = 0;
	custom_flags_text* name = nullptr;
	GLuint texture = 0;
	uint32_t texture_hash = 0;
	~flag_library_block() {
		custom_flags_delete(texture);
	}
	int32_t result_index() const {
		return flag_library.first_row * flag_library_cols + place;
	}
	bool has_entry() const {
		return result_index() < int32_t(flag_library.results.size());
	}
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		if(type == mouse_probe_type::scroll)
			return message_result::unseen;
		return (type == mouse_probe_type::click && has_entry()) ? message_result::consumed : message_result::unseen;
	}
	void on_update(sys::state& state) noexcept override {
		if(!name)
			return;
		if(has_entry()) {
			auto const& e = nations::custom_flags::get(state).library[flag_library.results[result_index()]];
			name->set_text(state, e.display);
		} else {
			name->set_text(state, std::string{});
		}
	}
	message_result on_lbutton_down(sys::state& state, int32_t x, int32_t y, sys::key_modifiers mods) noexcept override {
		if(!has_entry())
			return message_result::consumed;
		auto const& e = nations::custom_flags::get(state).library[flag_library.results[result_index()]];
		auto& f = nations::custom::draft.data.flag;
		f = sys::custom_flag_design{};
		f.mode = 2;
		f.library_flag = e.hash;
		nations::custom::draft.picking_flag = false;
		custom_release_click_sound(state);
		if(state.ui_state.flag_library_window)
			state.ui_state.flag_library_window->set_visible(state, false);
		if(state.ui_state.custom_release_window)
			state.ui_state.custom_release_window->set_visible(state, true);
		custom_release_refresh(state);
		return message_result::consumed;
	}
	void render(sys::state& state, int32_t x, int32_t y) noexcept override {
		if(!has_entry())
			return;
		auto const& e = nations::custom_flags::get(state).library[flag_library.results[result_index()]];
		if(texture_hash != e.hash || !texture) {
			custom_flags_delete(texture);
			texture = custom_flags_upload(nations::custom_flags::library_picture(state, e.hash));
			texture_hash = e.hash;
		}
		float const fw = float(base_data.size.x), fh = float(base_data.size.y);
		custom_release_fill(state, float(x), float(y), fw, fh, 0x00303030);
		custom_release_frame(state, float(x), float(y), fw, fh, 1.0f, 0.45f, 0.40f, 0.30f);
		float const flag_h = fh - 12.0f, flag_w = flag_h * 1.5f;
		custom_release_fill(state, float(x) + 5.0f, float(y) + 5.0f, flag_w + 2.0f, flag_h + 2.0f, 0x00101010);
		if(texture)
			ogl::render_textured_rect(state, ogl::color_modification::none, float(x) + 6.0f, float(y) + 6.0f, flag_w, flag_h, texture, ui::rotation::upright, false, false);
	}
};

class flag_library_grid : public element_base {
public:
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		return type == mouse_probe_type::scroll ? message_result::consumed : message_result::unseen;
	}
	int32_t touch_scroll_step() noexcept override {
		return base_data.size.y / flag_library_rows;
	}
	message_result on_scroll(sys::state& state, int32_t x, int32_t y, float amount, sys::key_modifiers mods) noexcept override {
		flag_library.first_row -= int32_t(amount);
		flag_library_clamp();
		flag_library_refresh(state);
		return message_result::consumed;
	}
};

class flag_library_search : public edit_box_element_base {
public:
	void edit_box_update(sys::state& state, std::u16string_view s) noexcept override {
		flag_library.query = simple_fs::utf16_to_utf8(s);
		flag_library_filter(state);
		flag_library_refresh(state);
	}
};

class flag_library_title : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::produce_simple_string(state, "vanilla_flag_library"));
	}
};

class flag_library_count : public custom_release_key_text {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, std::to_string(flag_library.results.size()) + " " + text::produce_simple_string(state, "vanilla_flag_results"));
	}
};

class flag_library_page_text : public custom_release_key_text {
public:
	void on_update(sys::state& state) noexcept override {
		int32_t const pages = std::max(1, (flag_library_total_rows() + flag_library_rows - 1) / flag_library_rows);
		int32_t const page = std::min(pages, flag_library.first_row / flag_library_rows + 1);
		set_text(state, text::produce_simple_string(state, "vanilla_flag_page") + " " + std::to_string(page) + "/" + std::to_string(pages));
	}
};

template<int32_t Dir>
class flag_library_page_button : public button_element_base {
public:
	void button_action(sys::state& state) noexcept override {
		flag_library.first_row += Dir * flag_library_rows;
		flag_library_clamp();
		flag_library_refresh(state);
	}
};

class flag_library_window : public window_element_base {
public:
	dcon::gui_def_id text_def{};
	flag_library_search* search = nullptr;

	void on_create(sys::state& state) noexcept override {
		window_element_base::on_create(state);
		auto grid = std::make_unique<flag_library_grid>();
		grid->base_data.position.x = 30;
		grid->base_data.position.y = 140;
		grid->base_data.size.x = 840;
		grid->base_data.size.y = int16_t(flag_library_rows * 57);
		add_child_to_front(std::move(grid));
		for(int32_t p = 0; p < flag_library_cols * flag_library_rows; ++p) {
			auto block = std::make_unique<flag_library_block>();
			int16_t const bx = int16_t(30 + (p % flag_library_cols) * 282), by = int16_t(140 + (p / flag_library_cols) * 57);
			block->place = p;
			block->base_data.position.x = bx;
			block->base_data.position.y = by;
			block->base_data.size.x = 274;
			block->base_data.size.y = 52;
			auto* b = block.get();
			add_child_to_front(std::move(block)); // the block first: it paints its box, so the name goes in front of it
			if(text_def) {
				auto t = custom_flags_make_text(state, text_def, int16_t(bx + 76), int16_t(by + 16), 194, 20);
				b->name = t.get();
				add_child_to_front(std::move(t));
			}
		}
	}

	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override {
		auto key_text = [&](std::string_view key) {
			auto ptr = make_element_by_type<custom_release_key_text>(state, id);
			ptr->key = key;
			return ptr;
		};
		if(name == "background") {
			auto ptr = make_element_by_type<opaque_element_base>(state, id);
			ptr->base_data.size = base_data.size;
			return ptr;
		} else if(name == "banner") {
			return make_element_by_type<image_element_base>(state, id);
		} else if(name == "title") {
			return make_element_by_type<flag_library_title>(state, id);
		} else if(name == "search_label") {
			return key_text("vanilla_flag_search");
		} else if(name == "search_edit") {
			auto ptr = make_element_by_type<flag_library_search>(state, id);
			search = ptr.get();
			return ptr;
		} else if(name == "result_count") {
			return make_element_by_type<flag_library_count>(state, id);
		} else if(name == "hint") {
			text_def = id;
			return key_text("vanilla_flag_library_hint");
		} else if(name == "page_prev") {
			return make_element_by_type<flag_library_page_button<-1>>(state, id);
		} else if(name == "page_next") {
			return make_element_by_type<flag_library_page_button<1>>(state, id);
		} else if(name == "page_text") {
			return make_element_by_type<flag_library_page_text>(state, id);
		} else if(name == "cancel") {
			return make_element_by_type<custom_flags_cancel_button>(state, id);
		}
		return nullptr;
	}
};

inline void open_flag_library(sys::state& state) {
	if(!state.ui_state.flag_library_window || !nations::custom_flags::library_available(state))
		return;
	auto* w = static_cast<flag_library_window*>(state.ui_state.flag_library_window);
	flag_library.query.clear();
	if(w->search)
		w->search->set_text(state, std::u16string{});
	flag_library_filter(state);
	nations::custom::draft.picking_flag = false;
	if(state.ui_state.custom_release_window)
		state.ui_state.custom_release_window->set_visible(state, false);
	w->set_visible(state, true);
	state.ui_state.custom_release_root->move_child_to_front(w);
	w->impl_on_update(state);
}

} // namespace ui
