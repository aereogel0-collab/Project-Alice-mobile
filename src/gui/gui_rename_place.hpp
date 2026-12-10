#pragma once
// Province window: tap the province's or the state's name to rename it (your own provinces only). The names are only
// shown (nations/place_names.hpp); "Default name" brings the usual one back.

#include "gui_element_types.hpp"
#include "gui_common_elements.hpp"
#include "system_state.hpp"
#include "place_names.hpp"
#include "commands.hpp"
#include "simple_fs.hpp"

namespace ui {

struct rename_place_state {
	dcon::province_id province;
	uint8_t what = 0; // 0 province, 1 state
};
inline rename_place_state rename_place_target;

class rename_place_text : public simple_text_element_base {
public:
	void on_create(sys::state& state) noexcept override {
		simple_text_element_base::on_create(state);
		black_text = false;
	}
};

class rename_place_title : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::produce_simple_string(state, rename_place_target.what == 0 ? "vanilla_rename_province" : "vanilla_rename_state"));
	}
};

class rename_place_hint : public rename_place_text {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::produce_simple_string(state, "vanilla_rename_hint"));
	}
};

class rename_place_edit : public edit_box_element_base {
public:
	std::string current;
	void edit_box_update(sys::state& state, std::u16string_view s) noexcept override {
		current = simple_fs::utf16_to_utf8(s);
	}
};

inline void send_rename(sys::state& state, std::string_view name) {
	nations::place_names::rename_data data;
	data.province = rename_place_target.province;
	data.what = rename_place_target.what;
	auto const n = std::min(name.size(), sizeof(data.name) - 1);
	std::memcpy(data.name, name.data(), n);
	command::rename_place(state, state.local_player_nation, data);
}

class rename_place_window;

class rename_place_save : public button_element_base {
public:
	rename_place_edit* edit = nullptr;
	void button_action(sys::state& state) noexcept override {
		if(edit)
			send_rename(state, edit->current);
		if(parent)
			parent->set_visible(state, false);
	}
};

class rename_place_reset : public button_element_base {
public:
	void button_action(sys::state& state) noexcept override {
		send_rename(state, std::string_view{});
		if(parent)
			parent->set_visible(state, false);
	}
};

class rename_place_cancel : public button_element_base {
public:
	void button_action(sys::state& state) noexcept override {
		if(parent)
			parent->set_visible(state, false);
	}
};

class rename_place_window : public window_element_base {
public:
	rename_place_edit* edit = nullptr;
	rename_place_save* save = nullptr;

	void on_create(sys::state& state) noexcept override {
		window_element_base::on_create(state);
		if(save)
			save->edit = edit;
	}
	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override {
		if(name == "background") {
			auto ptr = make_element_by_type<opaque_element_base>(state, id);
			ptr->base_data.size = base_data.size;
			return ptr;
		} else if(name == "banner") {
			return make_element_by_type<image_element_base>(state, id);
		} else if(name == "title") {
			return make_element_by_type<rename_place_title>(state, id);
		} else if(name == "hint") {
			return make_element_by_type<rename_place_hint>(state, id);
		} else if(name == "name_edit") {
			auto ptr = make_element_by_type<rename_place_edit>(state, id);
			edit = ptr.get();
			return ptr;
		} else if(name == "save") {
			auto ptr = make_element_by_type<rename_place_save>(state, id);
			save = ptr.get();
			return ptr;
		} else if(name == "reset") {
			return make_element_by_type<rename_place_reset>(state, id);
		} else if(name == "cancel") {
			return make_element_by_type<rename_place_cancel>(state, id);
		}
		return nullptr;
	}
	void open(sys::state& state, dcon::province_id p, uint8_t what) {
		rename_place_target.province = p;
		rename_place_target.what = what;
		// starts from the name shown now
		std::string shown = what == 0 ? text::produce_simple_string(state, state.world.province_get_name(p)) : text::get_province_state_name(state, p);
		if(edit) {
			edit->current = shown;
			edit->set_text(state, simple_fs::utf8_to_utf16(shown));
		}
		set_visible(state, true);
		impl_on_update(state);
	}
};

inline void open_rename_place(sys::state& state, dcon::province_id p, uint8_t what) {
	if(!p || state.world.province_get_nation_from_province_ownership(p) != state.local_player_nation)
		return;
	if(!state.ui_state.rename_window) {
		auto key = state.lookup_key("alice_rename_window");
		auto it = state.ui_state.defs_by_name.find(key);
		if(it == state.ui_state.defs_by_name.end())
			return;
		auto window = make_element_by_type<rename_place_window>(state, it->second.definition);
		state.ui_state.rename_window = window.get();
		state.ui_state.root->add_child_to_front(std::move(window));
	}
	state.ui_state.root->move_child_to_front(state.ui_state.rename_window);
	static_cast<rename_place_window*>(state.ui_state.rename_window)->open(state, p, what);
}

// the province window's names: tappable for your own provinces
inline bool province_window_renamable(sys::state& state, dcon::province_id p) {
	return p && state.world.province_get_nation_from_province_ownership(p) == state.local_player_nation;
}

class province_rename_name_text : public generic_name_text<dcon::province_id> {
public:
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		if(!province_window_renamable(state, retrieve<dcon::province_id>(state, parent)))
			return message_result::unseen;
		return (type == mouse_probe_type::click || type == mouse_probe_type::tooltip) ? message_result::consumed : message_result::unseen;
	}
	message_result on_lbutton_down(sys::state& state, int32_t x, int32_t y, sys::key_modifiers mods) noexcept override {
		sound::play_interface_sound(state, sound::get_click_sound(state), state.user_settings.interface_volume * state.user_settings.master_volume);
		open_rename_place(state, retrieve<dcon::province_id>(state, parent), 0);
		return message_result::consumed;
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto box = text::open_layout_box(contents, 0);
		text::add_to_layout_box(state, contents, box, text::produce_simple_string(state, "vanilla_rename_tap_province"));
		text::close_layout_box(contents, box);
	}
};

class province_rename_state_text : public province_state_name_text {
public:
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		if(!province_window_renamable(state, retrieve<dcon::province_id>(state, parent)))
			return message_result::unseen;
		return (type == mouse_probe_type::click || type == mouse_probe_type::tooltip) ? message_result::consumed : message_result::unseen;
	}
	message_result on_lbutton_down(sys::state& state, int32_t x, int32_t y, sys::key_modifiers mods) noexcept override {
		sound::play_interface_sound(state, sound::get_click_sound(state), state.user_settings.interface_volume * state.user_settings.master_volume);
		open_rename_place(state, retrieve<dcon::province_id>(state, parent), 1);
		return message_result::consumed;
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto box = text::open_layout_box(contents, 0);
		text::add_to_layout_box(state, contents, box, text::produce_simple_string(state, "vanilla_rename_tap_state"));
		text::close_layout_box(contents, box);
	}
};

// ---------------------------------------------------------------------------------------------------------------------
// the go-to box's quick jumps: each tap goes to the next one of yours

struct goto_quick_state {
	int32_t army = -1;
	int32_t fleet = -1;
	int32_t battle = -1;
};
inline goto_quick_state goto_quick;

template<typename T>
inline T goto_next(std::vector<T> const& items, int32_t& index) {
	if(items.empty())
		return T{};
	index = (index + 1) % int32_t(items.size());
	return items[size_t(index)];
}

class goto_capital_button : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		disabled = !state.world.nation_get_capital(state.local_player_nation);
	}
	void button_action(sys::state& state) noexcept override {
		if(auto cap = state.world.nation_get_capital(state.local_player_nation); cap)
			state.map_state.center_map_on_province(state, cap);
	}
};

class goto_army_button : public button_element_base {
public:
	std::vector<dcon::army_id> armies(sys::state& state) {
		std::vector<dcon::army_id> result;
		for(auto a : state.world.nation_get_army_control(state.local_player_nation)) {
			auto army = a.get_army();
			if(army.get_location_from_army_location() && !army.get_navy_from_army_transport())
				result.push_back(army.id);
		}
		return result;
	}
	void on_update(sys::state& state) noexcept override {
		disabled = armies(state).empty();
	}
	void button_action(sys::state& state) noexcept override {
		auto a = goto_next(armies(state), goto_quick.army);
		if(!a)
			return;
		state.map_state.center_map_on_province(state, state.world.army_get_location_from_army_location(a));
		state.selected_armies.clear();
		state.selected_navies.clear();
		state.select(a); // ready for orders
	}
};

class goto_fleet_button : public button_element_base {
public:
	std::vector<dcon::navy_id> fleets(sys::state& state) {
		std::vector<dcon::navy_id> result;
		for(auto n : state.world.nation_get_navy_control(state.local_player_nation)) {
			if(n.get_navy().get_location_from_navy_location())
				result.push_back(n.get_navy().id);
		}
		return result;
	}
	void on_update(sys::state& state) noexcept override {
		disabled = fleets(state).empty();
	}
	void button_action(sys::state& state) noexcept override {
		auto n = goto_next(fleets(state), goto_quick.fleet);
		if(!n)
			return;
		state.map_state.center_map_on_province(state, state.world.navy_get_location_from_navy_location(n));
		state.selected_armies.clear();
		state.selected_navies.clear();
		state.select(n);
	}
};

class goto_battle_button : public button_element_base {
public:
	// land and sea battles with one of your armies or fleets in them
	std::vector<dcon::province_id> battles(sys::state& state) {
		std::vector<dcon::province_id> result;
		auto const player = state.local_player_nation;
		for(auto b : state.world.in_land_battle) {
			for(auto p : b.get_army_battle_participation()) {
				if(p.get_army().get_controller_from_army_control() == player) {
					result.push_back(b.get_location_from_land_battle_location().id);
					break;
				}
			}
		}
		for(auto b : state.world.in_naval_battle) {
			for(auto p : b.get_navy_battle_participation()) {
				if(p.get_navy().get_controller_from_navy_control() == player) {
					result.push_back(b.get_location_from_naval_battle_location().id);
					break;
				}
			}
		}
		return result;
	}
	void on_update(sys::state& state) noexcept override {
		disabled = battles(state).empty();
	}
	void button_action(sys::state& state) noexcept override {
		auto p = goto_next(battles(state), goto_quick.battle);
		if(p)
			state.map_state.center_map_on_province(state, p);
	}
};

class goto_quick_window : public window_element_base {
public:
	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override {
		if(name == "goto_capital")
			return make_element_by_type<goto_capital_button>(state, id);
		if(name == "goto_army")
			return make_element_by_type<goto_army_button>(state, id);
		if(name == "goto_fleet")
			return make_element_by_type<goto_fleet_button>(state, id);
		if(name == "goto_battle")
			return make_element_by_type<goto_battle_button>(state, id);
		return nullptr;
	}
};

} // namespace ui
