#pragma once
// Options -> Graphics -> Font: Victoria 2's bitmap fonts, Project Alice's own fonts, or one of the fonts the player
// copied into alice_extras/fonts (nations/custom_flags.hpp). Opened from the main menu's graphics page.

#include "gui_element_types.hpp"
#include "custom_flags.hpp"
#include "system_state.hpp"
#include "text.hpp"

namespace ui {

struct font_choice {
	std::string file;  // alice_extras/fonts file, empty for the two built-in choices
	std::string name;
	bool classic = false;
};

inline std::vector<font_choice> font_choices(sys::state& state) {
	std::vector<font_choice> result;
	result.push_back(font_choice{ std::string{}, text::produce_simple_string(state, "vanilla_font_classic"), true });
	result.push_back(font_choice{ std::string{}, text::produce_simple_string(state, "vanilla_font_alice"), false });
	for(auto const& f : nations::custom_flags::get(state).fonts)
		result.push_back(font_choice{ f.file, f.name, false });
	return result;
}

inline std::string current_font_file(sys::state& state) {
	auto const& s = state.user_settings;
	return std::string(s.custom_font, strnlen(s.custom_font, sizeof(s.custom_font)));
}

inline bool font_choice_is_current(sys::state& state, font_choice const& c) {
	if(c.classic || state.user_settings.use_classic_fonts)
		return c.classic == state.user_settings.use_classic_fonts;
	auto const current = current_font_file(state);
	if(c.file.empty()) // Project Alice's fonts: no extra font, or one that is no longer installed
		return current.empty() || nations::custom_flags::font_file(state, current).empty();
	return c.file == current;
}

inline std::string current_font_name(sys::state& state) {
	for(auto const& c : font_choices(state)) {
		if(font_choice_is_current(state, c))
			return c.name;
	}
	return std::string{};
}

inline void apply_font_choice(sys::state& state, font_choice const& c) {
	auto& s = state.user_settings;
	window::change_cursor(state, window::cursor_type::busy);
	s.use_classic_fonts = c.classic;
	std::memset(s.custom_font, 0, sizeof(s.custom_font));
	if(!c.classic && !c.file.empty())
		std::memcpy(s.custom_font, c.file.data(), std::min(c.file.size(), sizeof(s.custom_font) - 1));
	state.font_collection.change_locale(state, state.font_collection.get_current_locale());
	state.ui_state.for_each_root([&](ui::element_base& elm) {
		elm.impl_on_reset_text(state);
	});
	state.province_ownership_changed.store(true, std::memory_order::release); // map labels
	state.game_state_updated.store(true, std::memory_order::release);
	if(state.ui_state.tooltip)
		state.ui_state.tooltip->set_visible(state, false);
	state.ui_state.last_tooltip = nullptr;
	window::change_cursor(state, window::cursor_type::normal_cancel_busy);
	state.user_setting_changed = true;
}

class font_picker_text : public simple_text_element_base {
public:
	void on_create(sys::state& state) noexcept override {
		simple_text_element_base::on_create(state);
		black_text = false;
	}
};

struct font_picker_list {
	std::vector<font_choice> choices;
	int32_t first = 0;
};
inline font_picker_list font_picker;
inline constexpr int32_t font_picker_rows = 12;

class font_picker_row : public element_base {
public:
	int32_t place = 0;
	font_picker_text* label = nullptr;
	int32_t index() const {
		return font_picker.first + place;
	}
	bool has_entry() const {
		return index() < int32_t(font_picker.choices.size());
	}
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		return (type == mouse_probe_type::click && has_entry()) ? message_result::consumed : message_result::unseen;
	}
	void on_update(sys::state& state) noexcept override {
		if(label)
			label->set_text(state, has_entry() ? font_picker.choices[index()].name : std::string{});
	}
	message_result on_lbutton_down(sys::state& state, int32_t x, int32_t y, sys::key_modifiers mods) noexcept override {
		if(!has_entry())
			return message_result::consumed;
		sound::play_interface_sound(state, sound::get_click_sound(state), state.user_settings.interface_volume * state.user_settings.master_volume);
		auto const choice = font_picker.choices[index()];
		apply_font_choice(state, choice);
		if(parent)
			parent->impl_on_update(state);
		return message_result::consumed;
	}
	void render(sys::state& state, int32_t x, int32_t y) noexcept override {
		if(!has_entry())
			return;
		bool const current = font_choice_is_current(state, font_picker.choices[index()]);
		float const w = float(base_data.size.x), h = float(base_data.size.y);
		ogl::render_colored_rect(state, float(x), float(y), w, h, current ? 0.38f : 0.20f, current ? 0.30f : 0.20f, current ? 0.14f : 0.20f, ui::rotation::upright, false, false);
		if(current) {
			ogl::render_colored_rect(state, float(x), float(y), w, 2.0f, 0.95f, 0.80f, 0.30f, ui::rotation::upright, false, false);
			ogl::render_colored_rect(state, float(x), float(y) + h - 2.0f, w, 2.0f, 0.95f, 0.80f, 0.30f, ui::rotation::upright, false, false);
		}
	}
};

class font_picker_area : public element_base {
public:
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		return type == mouse_probe_type::scroll ? message_result::consumed : message_result::unseen;
	}
	int32_t touch_scroll_step() noexcept override {
		return 31;
	}
	message_result on_scroll(sys::state& state, int32_t x, int32_t y, float amount, sys::key_modifiers mods) noexcept override {
		font_picker.first = std::clamp(font_picker.first - int32_t(amount), 0, std::max(0, int32_t(font_picker.choices.size()) - font_picker_rows));
		if(parent)
			parent->impl_on_update(state);
		return message_result::consumed;
	}
};

class font_picker_title : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::produce_simple_string(state, "vanilla_font_title"));
	}
};

class font_picker_hint : public font_picker_text {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::produce_simple_string(state, nations::custom_flags::get(state).fonts.empty() ? "vanilla_font_no_extras" : "vanilla_font_hint"));
	}
};

class font_picker_close : public button_element_base {
public:
	void button_action(sys::state& state) noexcept override {
		if(parent)
			parent->set_visible(state, false);
	}
};

class font_picker_window : public window_element_base {
public:
	dcon::gui_def_id text_def{};
	void on_create(sys::state& state) noexcept override {
		window_element_base::on_create(state);
		auto area = std::make_unique<font_picker_area>();
		area->base_data.position.x = 40;
		area->base_data.position.y = 90;
		area->base_data.size.x = 420;
		area->base_data.size.y = int16_t(font_picker_rows * 31);
		add_child_to_front(std::move(area));
		for(int32_t p = 0; p < font_picker_rows; ++p) {
			auto row = std::make_unique<font_picker_row>();
			row->place = p;
			row->base_data.position.x = 40;
			row->base_data.position.y = int16_t(90 + p * 31);
			row->base_data.size.x = 420;
			row->base_data.size.y = 29;
			if(text_def) {
				auto t = make_element_by_type<font_picker_text>(state, text_def);
				t->base_data.position.x = 52;
				t->base_data.position.y = int16_t(90 + p * 31 + 5);
				t->base_data.size.x = 396;
				t->base_data.size.y = 20;
				row->label = t.get();
				add_child_to_front(std::move(row));
				add_child_to_front(std::move(t));
			} else {
				add_child_to_front(std::move(row));
			}
		}
	}
	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override {
		if(name == "background") {
			auto ptr = make_element_by_type<opaque_element_base>(state, id);
			ptr->base_data.size = base_data.size;
			return ptr;
		} else if(name == "banner") {
			return make_element_by_type<image_element_base>(state, id);
		} else if(name == "title") {
			return make_element_by_type<font_picker_title>(state, id);
		} else if(name == "hint") {
			text_def = id;
			return make_element_by_type<font_picker_hint>(state, id);
		} else if(name == "close") {
			return make_element_by_type<font_picker_close>(state, id);
		}
		return nullptr;
	}
};

// the pickers made so far, one per root (in game, lobby); the build has no RTTI, so they are found by pointer
inline std::vector<std::pair<element_base*, element_base*>> font_pickers;

// opens the font list over the window that asked for it (the options' graphics page)
inline void open_font_picker(sys::state& state, element_base* from) {
	element_base* root = from;
	while(root && root->parent)
		root = root->parent;
	if(!root)
		return;
	font_picker.choices = font_choices(state);
	font_picker.first = 0;
	element_base* picker = nullptr;
	for(auto& [r, p] : font_pickers) {
		if(r != root)
			continue;
		// still one of the root's windows?
		for(int32_t i = 0; auto* c = root->get_child_by_index(state, i); ++i) {
			if(c == p) {
				picker = p;
				break;
			}
		}
	}
	if(!picker) {
		auto key = state.lookup_key("alice_font_picker_window");
		auto it = state.ui_state.defs_by_name.find(key);
		if(it == state.ui_state.defs_by_name.end())
			return;
		auto window = make_element_by_type<font_picker_window>(state, it->second.definition);
		picker = window.get();
		root->add_child_to_front(std::move(window));
		std::erase_if(font_pickers, [&](auto const& e) { return e.first == root; });
		font_pickers.emplace_back(root, picker);
	}
	picker->set_visible(state, true);
	root->move_child_to_front(picker);
	picker->impl_on_update(state);
}

} // namespace ui
