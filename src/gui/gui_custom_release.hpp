#pragma once
// Release nations -> "Custom releasable": the panel of the custom release scene. The player taps provinces on the
// map (game_scene::custom_release_province_tapped) and designs the satellite here: name, map colour, ruling party
// and a flag drawn from a pattern or copied from another country. Time is paused while the scene is open.

#include "gui_element_types.hpp"
#include "custom_nations.hpp"
#include "commands.hpp"
#include "game_scene.hpp"
#include "simple_fs.hpp"
#include "map_modes.hpp"
#include "culture.hpp"
#include "gui_custom_flags.hpp"

namespace ui {

// the colour a palette tap paints: map colour or one of the flag's three colours
inline uint32_t& custom_release_target_color(uint8_t target) {
	auto& d = nations::custom::draft.data.design;
	return target == 0 ? d.map_color : d.flag_colors[std::min(uint8_t(target - 1), uint8_t(2))];
}

// why "Create" is not possible yet (empty: it is)
inline std::string custom_release_problem(sys::state& state) {
	auto const& data = nations::custom::draft.data;
	if(auto target = nations::custom::draft.edit_target) { // editing a satellite: only its name matters
		if(!nations::custom::is_editable_by(state, state.local_player_nation, target))
			return text::produce_simple_string(state, "vanilla_custom_err_gone");
		if(nations::custom::get_name(data.design).empty())
			return text::produce_simple_string(state, "vanilla_custom_err_name");
		return std::string{};
	}
	if(state.world.nation_get_is_at_war(state.local_player_nation))
		return text::produce_simple_string(state, "vanilla_custom_err_war");
	if(!nations::custom::free_identity(state))
		return text::produce_simple_string(state, "vanilla_custom_err_slots");
	if(data.province_count == 0)
		return text::produce_simple_string(state, "vanilla_custom_err_provinces");
	if(nations::custom::get_name(data.design).empty())
		return text::produce_simple_string(state, "vanilla_custom_err_name");
	if(!data.ruling_ideology)
		return text::produce_simple_string(state, "vanilla_custom_err_party");
	if(!nations::custom::can_release(state, state.local_player_nation, data))
		return text::produce_simple_string(state, "vanilla_custom_err_provinces");
	return std::string{};
}

class custom_release_title : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::produce_simple_string(state, nations::custom::draft.edit_target ? "vanilla_custom_edit_title" : "vanilla_custom_title"));
	}
};

class custom_release_hint : public custom_release_key_text {
public:
	void on_update(sys::state& state) noexcept override {
		auto const& draft = nations::custom::draft;
		set_text(state, text::produce_simple_string(state, draft.picking_flag ? "vanilla_custom_hint_flag"
			: draft.edit_target ? "vanilla_custom_edit_hint" : "vanilla_custom_hint"));
	}
};

class custom_release_province_count : public custom_release_key_text {
public:
	void on_update(sys::state& state) noexcept override {
		if(nations::custom::draft.edit_target) { // the land does not change when editing
			set_text(state, std::string{});
			return;
		}
		set_text(state, text::produce_simple_string(state, "vanilla_custom_provinces") + " " + std::to_string(nations::custom::draft.data.province_count)
			+ " / " + std::to_string(nations::custom::max_provinces));
	}
};

class custom_release_name_edit : public edit_box_element_base {
public:
	void edit_box_update(sys::state& state, std::u16string_view s) noexcept override {
		auto utf8 = simple_fs::utf16_to_utf8(s);
		auto first = utf8.find_first_not_of(" \t");
		auto last = utf8.find_last_not_of(" \t");
		nations::custom::set_name(nations::custom::draft.data.design, first == std::string::npos ? std::string_view{} : std::string_view(utf8).substr(first, last - first + 1));
		if(parent)
			parent->impl_on_update(state);
	}
};

// the four colours being chosen: tap one, then a palette colour
class custom_release_target_chip : public element_base {
public:
	uint8_t target = 0;
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		return (type == mouse_probe_type::click || type == mouse_probe_type::tooltip) ? message_result::consumed : message_result::unseen;
	}
	message_result on_lbutton_down(sys::state& state, int32_t x, int32_t y, sys::key_modifiers mods) noexcept override {
		nations::custom::draft.paint_target = target;
		custom_release_click_sound(state);
		custom_release_refresh(state);
		return message_result::consumed;
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto box = text::open_layout_box(contents, 0);
		text::add_to_layout_box(state, contents, box, text::produce_simple_string(state, target == 0 ? "vanilla_custom_map_colour" : "vanilla_custom_flag_colour")
			+ (target == 0 ? std::string{} : " " + std::to_string(target)));
		text::close_layout_box(contents, box);
	}
	void render(sys::state& state, int32_t x, int32_t y) noexcept override {
		bool const selected = nations::custom::draft.paint_target == target;
		float const w = float(base_data.size.x), h = float(base_data.size.y);
		if(selected)
			custom_release_frame(state, float(x) - 2.0f, float(y) - 2.0f, w + 4.0f, h + 4.0f, 3.0f, 0.95f, 0.80f, 0.30f);
		custom_release_fill(state, float(x), float(y), w, h, 0x00141414);
		custom_release_fill(state, float(x) + 2.0f, float(y) + 2.0f, w - 4.0f, h - 4.0f, custom_release_target_color(target));
	}
};

class custom_release_swatch : public element_base {
public:
	uint8_t index = 0;
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		return type == mouse_probe_type::click ? message_result::consumed : message_result::unseen;
	}
	message_result on_lbutton_down(sys::state& state, int32_t x, int32_t y, sys::key_modifiers mods) noexcept override {
		auto& draft = nations::custom::draft;
		custom_release_target_color(draft.paint_target) = nations::custom::palette[index];
		if(draft.paint_target == 0) {
			map_mode::set_map_mode(state, map_mode::mode::custom_release_select);
		} else {
			draft.data.design.flag_copy_of = 0; // painting the flag: back to the pattern
			draft.data.flag.mode = 0;
			draft.picking_flag = false;
		}
		custom_release_click_sound(state);
		custom_release_refresh(state);
		return message_result::consumed;
	}
	void render(sys::state& state, int32_t x, int32_t y) noexcept override {
		auto const c = nations::custom::palette[index];
		bool const chosen = custom_release_target_color(nations::custom::draft.paint_target) == c;
		float const w = float(base_data.size.x), h = float(base_data.size.y);
		custom_release_fill(state, float(x), float(y), w, h, chosen ? 0x00F0F0F0 : 0x00141414);
		custom_release_fill(state, float(x) + 2.0f, float(y) + 2.0f, w - 4.0f, h - 4.0f, c);
	}
};

// the flag as it will look: designer or library flag, the copied country's flag, or the pattern in its colours
class custom_release_flag_preview : public element_base {
	GLuint texture = 0;
	uint64_t texture_key = 0;
public:
	~custom_release_flag_preview() {
		custom_flags_delete(texture);
	}
	void render(sys::state& state, int32_t x, int32_t y) noexcept override {
		auto const& d = nations::custom::draft.data.design;
		auto const& f = nations::custom::draft.data.flag;
		GLuint handle = 0;
		if(f.mode == 0 && d.flag_copy_of) {
			auto copied = dcon::national_identity_id(dcon::national_identity_id::value_base_t(d.flag_copy_of - 1));
			if(state.world.national_identity_is_valid(copied))
				handle = ogl::get_flag_handle(state, copied, culture::get_current_flag_type(state, copied));
		} else {
			auto const key = custom_flags_key(d, f);
			if(key != texture_key || !texture) {
				custom_flags_delete(texture);
				nations::custom_flags::image img;
				if(f.mode == 1)
					img = nations::custom_flags::compose(state, f);
				else if(f.mode == 2)
					img = nations::custom_flags::library_picture(state, f.library_flag);
				if(!img.valid()) {
					auto pixels = nations::custom::paint_flag(d);
					img.w = nations::custom::flag_width;
					img.h = nations::custom::flag_height;
					img.rgba.assign(pixels.begin(), pixels.end());
				}
				texture = custom_flags_upload(img);
				texture_key = key;
			}
			handle = texture;
		}
		float const w = float(base_data.size.x), h = float(base_data.size.y);
		custom_release_fill(state, float(x) - 2.0f, float(y) - 2.0f, w + 4.0f, h + 4.0f, 0x00141414);
		if(handle)
			ogl::render_textured_rect(state, ogl::color_modification::none, float(x), float(y), w, h, handle, ui::rotation::upright, false, false);
	}
};

// ruling party: the ideologies whose party exists for satellites today
inline void custom_release_cycle_party(sys::state& state, int32_t step) {
	if(nations::custom::draft.edit_target) // its party is a matter of its own politics once it exists
		return;
	auto ideologies = nations::custom::available_ideologies(state);
	if(ideologies.empty())
		return;
	auto& current = nations::custom::draft.data.ruling_ideology;
	int32_t at = 0;
	for(int32_t i = 0; i < int32_t(ideologies.size()); ++i) {
		if(ideologies[i] == current)
			at = i;
	}
	at = (at + step + int32_t(ideologies.size())) % int32_t(ideologies.size());
	current = ideologies[at];
	custom_release_refresh(state);
}

inline void custom_release_cycle_pattern(sys::state& state, int32_t step) {
	auto& d = nations::custom::draft.data.design;
	auto& f = nations::custom::draft.data.flag;
	int32_t const n = int32_t(nations::custom::flag_pattern::count);
	if(f.mode != 0) // leaving the designer or library flag: back to the current pattern
		f.mode = 0;
	else if(d.flag_copy_of) // leaving the copied flag: back to the current pattern
		d.flag_copy_of = 0;
	else
		d.flag_pattern = uint8_t((int32_t(d.flag_pattern) + step + n) % n);
	nations::custom::draft.picking_flag = false;
	custom_release_refresh(state);
}

template<bool Next>
class custom_release_party_arrow : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		disabled = bool(nations::custom::draft.edit_target);
	}
	void button_action(sys::state& state) noexcept override {
		custom_release_cycle_party(state, Next ? 1 : -1);
	}
};

template<bool Next>
class custom_release_pattern_arrow : public button_element_base {
public:
	void button_action(sys::state& state) noexcept override {
		custom_release_cycle_pattern(state, Next ? 1 : -1);
	}
};

// the names are tappable too (the arrows are small on a phone): tapping steps forward
class custom_release_party_name : public custom_release_key_text {
public:
	void on_update(sys::state& state) noexcept override {
		auto i = nations::custom::draft.data.ruling_ideology;
		set_text(state, i ? text::produce_simple_string(state, state.world.ideology_get_name(i)) : std::string("-"));
	}
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		return type == mouse_probe_type::click ? message_result::consumed : message_result::unseen;
	}
	message_result on_lbutton_down(sys::state& state, int32_t x, int32_t y, sys::key_modifiers mods) noexcept override {
		custom_release_click_sound(state);
		custom_release_cycle_party(state, 1);
		return message_result::consumed;
	}
};

class custom_release_pattern_name : public custom_release_key_text {
public:
	void on_update(sys::state& state) noexcept override {
		auto const& d = nations::custom::draft.data.design;
		auto const& f = nations::custom::draft.data.flag;
		if(f.mode == 1)
			set_text(state, text::produce_simple_string(state, "vanilla_flag_designed"));
		else if(f.mode == 2)
			set_text(state, text::produce_simple_string(state, "vanilla_flag_from_library"));
		else if(d.flag_copy_of)
			set_text(state, text::produce_simple_string(state, "vanilla_custom_pattern_copied"));
		else
			set_text(state, text::produce_simple_string(state, "vanilla_custom_pattern_" + std::to_string(int32_t(d.flag_pattern))));
	}
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		return type == mouse_probe_type::click ? message_result::consumed : message_result::unseen;
	}
	message_result on_lbutton_down(sys::state& state, int32_t x, int32_t y, sys::key_modifiers mods) noexcept override {
		custom_release_click_sound(state);
		custom_release_cycle_pattern(state, 1);
		return message_result::consumed;
	}
};

// "Design flag" and "Search more" need the add-on assets in alice_extras/
template<bool Library>
class custom_release_extras_button : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		disabled = Library ? !nations::custom_flags::library_available(state) : !nations::custom_flags::editor_available(state);
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return disabled ? tooltip_behavior::variable_tooltip : tooltip_behavior::no_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto box = text::open_layout_box(contents, 0);
		text::add_to_layout_box(state, contents, box, text::produce_simple_string(state, "vanilla_flag_missing_extras"), text::text_color::red);
		text::close_layout_box(contents, box);
	}
	void button_action(sys::state& state) noexcept override {
		if(Library)
			open_flag_library(state);
		else
			open_flag_designer(state);
	}
};

class custom_release_copy_flag_button : public button_element_base {
public:
	void button_action(sys::state& state) noexcept override {
		nations::custom::draft.picking_flag = !nations::custom::draft.picking_flag;
		custom_release_refresh(state);
	}
};

class custom_release_copy_status : public color_text_element {
public:
	void on_update(sys::state& state) noexcept override {
		auto const& draft = nations::custom::draft;
		if(draft.picking_flag) {
			color = text::text_color::yellow;
			set_text(state, text::produce_simple_string(state, "vanilla_custom_tap_country"));
		} else if(draft.data.flag.mode == 2) {
			color = text::text_color::white;
			auto const* e = nations::custom_flags::find_library(state, draft.data.flag.library_flag);
			nations::custom_flags::refresh_library_names(state);
			set_text(state, text::produce_simple_string(state, "vanilla_flag_from_library") + ": " + (e ? e->display : std::string("?")));
		} else if(draft.data.flag.mode == 1) {
			set_text(state, std::string{});
		} else if(draft.data.design.flag_copy_of) {
			color = text::text_color::white;
			auto copied = dcon::national_identity_id(dcon::national_identity_id::value_base_t(draft.data.design.flag_copy_of - 1));
			set_text(state, text::produce_simple_string(state, "vanilla_custom_copied") + " "
				+ text::produce_simple_string(state, state.world.national_identity_get_name(copied)));
		} else {
			set_text(state, std::string{});
		}
	}
};

class custom_release_cancel_button : public button_element_base {
public:
	void button_action(sys::state& state) noexcept override {
		game_scene::leave_custom_release(state);
	}
};

class custom_release_create_button : public button_element_base {
	bool showing_save = false;
public:
	void on_update(sys::state& state) noexcept override {
		bool const editing = bool(nations::custom::draft.edit_target);
		if(editing != showing_save) {
			showing_save = editing;
			set_button_text(state, text::produce_simple_string(state, editing ? "vanilla_custom_save" : "vanilla_custom_create"));
		}
		disabled = !custom_release_problem(state).empty();
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return disabled ? tooltip_behavior::variable_tooltip : tooltip_behavior::no_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto box = text::open_layout_box(contents, 0);
		text::add_to_layout_box(state, contents, box, custom_release_problem(state), text::text_color::red);
		text::close_layout_box(contents, box);
	}
	void button_action(sys::state& state) noexcept override {
		if(!custom_release_problem(state).empty())
			return;
		auto const& draft = nations::custom::draft;
		if(draft.edit_target) {
			nations::custom::edit_data edit;
			edit.target = draft.edit_target;
			edit.design = draft.data.design;
			edit.flag = draft.data.flag;
			command::custom_edit(state, state.local_player_nation, edit);
		} else {
			command::custom_release(state, state.local_player_nation, draft.data);
		}
		game_scene::leave_custom_release(state);
	}
};

class custom_release_window : public window_element_base {
public:
	custom_release_name_edit* name_edit = nullptr;

	void on_create(sys::state& state) noexcept override {
		window_element_base::on_create(state);
		// the colour chips (map, flag 1-3) and the palette, under their labels
		auto add = [&](std::unique_ptr<element_base> e, int16_t px, int16_t py, int16_t w, int16_t h) {
			e->base_data.position.x = px;
			e->base_data.position.y = py;
			e->base_data.size.x = w;
			e->base_data.size.y = h;
			add_child_to_front(std::move(e));
		};
		for(uint8_t t = 0; t < 4; ++t) {
			auto chip = std::make_unique<custom_release_target_chip>();
			chip->target = t;
			int16_t const px = t == 0 ? int16_t(45) : int16_t(170 + (t - 1) * 100);
			add(std::move(chip), px, 214, 80, 28);
		}
		for(uint8_t i = 0; i < uint8_t(nations::custom::palette.size()); ++i) {
			auto sw = std::make_unique<custom_release_swatch>();
			sw->index = i;
			add(std::move(sw), int16_t(34 + (i % 8) * 55), int16_t(254 + (i / 8) * 30), 48, 26);
		}
		add(std::make_unique<custom_release_flag_preview>(), 45, 386, 105, 70);
	}

	// a fresh design each time the scene opens (or the satellite's current name when editing one)
	void open(sys::state& state) {
		if(name_edit)
			name_edit->set_text(state, simple_fs::utf8_to_utf16(nations::custom::get_name(nations::custom::draft.data.design)));
		set_visible(state, true);
		impl_on_update(state);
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
			return make_element_by_type<custom_release_title>(state, id);
		} else if(name == "hint") {
			return make_element_by_type<custom_release_hint>(state, id);
		} else if(name == "province_count") {
			return make_element_by_type<custom_release_province_count>(state, id);
		} else if(name == "name_label") {
			return key_text("vanilla_custom_name");
		} else if(name == "name_edit") {
			auto ptr = make_element_by_type<custom_release_name_edit>(state, id);
			name_edit = ptr.get();
			return ptr;
		} else if(name == "map_colour_label") {
			return key_text("vanilla_custom_map_colour");
		} else if(name == "flag_colour_label") {
			return key_text("vanilla_custom_flag_colours");
		} else if(name == "party_label") {
			return key_text("vanilla_custom_party");
		} else if(name == "party_prev") {
			return make_element_by_type<custom_release_party_arrow<false>>(state, id);
		} else if(name == "party_next") {
			return make_element_by_type<custom_release_party_arrow<true>>(state, id);
		} else if(name == "party_name") {
			return make_element_by_type<custom_release_party_name>(state, id);
		} else if(name == "pattern_label") {
			return key_text("vanilla_custom_pattern");
		} else if(name == "pattern_prev") {
			return make_element_by_type<custom_release_pattern_arrow<false>>(state, id);
		} else if(name == "pattern_next") {
			return make_element_by_type<custom_release_pattern_arrow<true>>(state, id);
		} else if(name == "pattern_name") {
			return make_element_by_type<custom_release_pattern_name>(state, id);
		} else if(name == "copy_flag") {
			return make_element_by_type<custom_release_copy_flag_button>(state, id);
		} else if(name == "design_flag") {
			return make_element_by_type<custom_release_extras_button<false>>(state, id);
		} else if(name == "search_flags") {
			return make_element_by_type<custom_release_extras_button<true>>(state, id);
		} else if(name == "copy_status") {
			return make_element_by_type<custom_release_copy_status>(state, id);
		} else if(name == "cancel") {
			return make_element_by_type<custom_release_cancel_button>(state, id);
		} else if(name == "create") {
			return make_element_by_type<custom_release_create_button>(state, id);
		}
		return nullptr;
	}
};

// release nations -> the "Custom releasable" row: opens the scene (time pauses there)
inline void start_custom_release(sys::state& state) {
	if(!state.ui_state.custom_release_root || !state.ui_state.custom_release_window)
		return;
	nations::custom::begin_draft(state);
	if(state.ui_state.flag_designer_window)
		state.ui_state.flag_designer_window->set_visible(state, false);
	if(state.ui_state.flag_library_window)
		state.ui_state.flag_library_window->set_visible(state, false);
	game_scene::switch_scene(state, game_scene::scene_id::in_game_custom_release);
	static_cast<custom_release_window*>(state.ui_state.custom_release_window)->open(state);
}

// release nations -> a satellite made earlier: the same panel, for its name, colour and flag only
inline void start_custom_edit(sys::state& state, dcon::national_identity_id id) {
	if(!state.ui_state.custom_release_root || !state.ui_state.custom_release_window)
		return;
	if(!nations::custom::is_editable_by(state, state.local_player_nation, id))
		return;
	nations::custom::begin_edit_draft(state, id);
	if(state.ui_state.flag_designer_window)
		state.ui_state.flag_designer_window->set_visible(state, false);
	if(state.ui_state.flag_library_window)
		state.ui_state.flag_library_window->set_visible(state, false);
	game_scene::switch_scene(state, game_scene::scene_id::in_game_custom_release);
	static_cast<custom_release_window*>(state.ui_state.custom_release_window)->open(state);
}

} // namespace ui
