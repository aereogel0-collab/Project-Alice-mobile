#pragma once
// Army templates (military tab -> "Templates"): a template is how many of each land unit an army should have.
// "Train army" queues all of its units (they gather in the selected province of yours, or the capital);
// "Fill selected army" queues only what the selected army is missing, and the new units join it.
// Templates are the macro builder's (state.ui_state.templates), kept per scenario in the templates folder.

#include "gui_element_types.hpp"
#include "gui_custom_flags.hpp"
#include "simple_fs.hpp"
#include "text.hpp"

namespace ui {

struct army_templates_state {
	bool loaded = false;
	int32_t first_template = 0;
	int32_t first_unit = 0;
	std::string status;
};
inline army_templates_state army_templates;

inline constexpr int32_t army_templates_list_rows = 9;
inline constexpr int32_t army_templates_unit_rows = 8;

inline void army_templates_load(sys::state& state) {
	if(army_templates.loaded)
		return;
	army_templates.loaded = true;
	if(!state.ui_state.templates.empty())
		return; // already read by the macro builder
	auto sdir = simple_fs::get_or_create_templates_directory();
	if(auto f = simple_fs::open_file(sdir, state.loaded_scenario_file); f) {
		auto contents = simple_fs::view_contents(*f);
		if(contents.file_size % sizeof(sys::macro_builder_template) != 0)
			return; // written with another layout: ignore it
		uint32_t num = std::min(uint32_t(contents.file_size / sizeof(sys::macro_builder_template)), uint32_t(1024));
		state.ui_state.templates.resize(num);
		std::memcpy(state.ui_state.templates.data(), contents.data, num * sizeof(sys::macro_builder_template));
		for(auto& t : state.ui_state.templates)
			t.name[sizeof(t.name) - 1] = 0;
	}
	if(state.ui_state.current_template >= int32_t(state.ui_state.templates.size()))
		state.ui_state.current_template = -1;
}

inline void army_templates_save(sys::state& state) {
	auto sdir = simple_fs::get_or_create_templates_directory();
	simple_fs::write_file(sdir, state.loaded_scenario_file, reinterpret_cast<char const*>(state.ui_state.templates.data()),
		uint32_t(state.ui_state.templates.size() * sizeof(sys::macro_builder_template)));
}

inline sys::macro_builder_template* army_templates_current(sys::state& state) {
	auto i = state.ui_state.current_template;
	if(i < 0 || i >= int32_t(state.ui_state.templates.size()))
		return nullptr;
	return &state.ui_state.templates[size_t(i)];
}

inline int32_t army_templates_total(sys::macro_builder_template const& t) {
	int32_t total = 0;
	for(auto a : t.amounts)
		total += a;
	return total;
}

inline std::string army_templates_name(sys::macro_builder_template const& t) {
	auto n = std::string(t.name, strnlen(t.name, sizeof(t.name)));
	return n.empty() ? std::string("-") : n;
}

// land units the player can build now (as the macro builder: from type 2 on)
inline std::vector<dcon::unit_type_id> army_templates_unit_types(sys::state& state) {
	std::vector<dcon::unit_type_id> result;
	auto const n = state.local_player_nation;
	auto const count = std::min(uint32_t(state.military_definitions.unit_base_definitions.size()), sys::macro_builder_template::max_types);
	for(uint32_t i = 2; i < count; ++i) {
		dcon::unit_type_id id{ dcon::unit_type_id::value_base_t(i) };
		auto const& def = state.military_definitions.unit_base_definitions[id];
		if(def.is_land && (def.active || state.world.nation_get_active_unit(n, id)))
			result.push_back(id);
	}
	return result;
}

// where "Train army" gathers the new units: the selected province if it is yours, else the capital
inline dcon::province_id army_templates_gather_province(sys::state& state) {
	auto const n = state.local_player_nation;
	auto p = state.map_state.selected_province;
	if(p && p.index() < state.province_definitions.first_sea_province.index() && state.world.province_get_nation_from_province_ownership(p) == n)
		return p;
	return state.world.nation_get_capital(n);
}

inline dcon::army_id army_templates_selected_army(sys::state& state) {
	if(state.selected_armies.size() != 1)
		return dcon::army_id{};
	auto a = state.selected_armies[0];
	if(!a || state.world.army_get_controller_from_army_control(a) != state.local_player_nation)
		return dcon::army_id{};
	if(!state.world.army_get_location_from_army_location(a) || state.world.army_get_navy_from_army_transport(a))
		return dcon::army_id{};
	return a;
}

inline void army_templates_report(sys::state& state, int32_t queued, int32_t wanted) {
	text::substitution_map m;
	text::add_to_substitution_map(m, text::variable_type::x, int64_t(queued));
	text::add_to_substitution_map(m, text::variable_type::y, int64_t(wanted));
	if(wanted <= 0)
		army_templates.status = text::produce_simple_string(state, "vanilla_template_nothing_missing");
	else if(queued <= 0)
		army_templates.status = text::produce_simple_string(state, "vanilla_template_no_soldiers");
	else if(queued < wanted)
		army_templates.status = text::resolve_string_substitution(state, "vanilla_template_some", m);
	else
		army_templates.status = text::resolve_string_substitution(state, "vanilla_template_all", m);
}

inline void army_templates_refresh(sys::state& state);

// ---------------------------------------------------------------------------------------------------------------------
// left: the templates

class army_template_row : public element_base {
public:
	int32_t slot = 0;
	custom_flags_text* label = nullptr;
	int32_t index(sys::state& state) const {
		auto i = army_templates.first_template + slot;
		return i < int32_t(state.ui_state.templates.size()) ? i : -1;
	}
	void on_update(sys::state& state) noexcept override {
		auto i = index(state);
		if(label) {
			if(i < 0) {
				label->set_text(state, "");
			} else {
				auto const& t = state.ui_state.templates[size_t(i)];
				label->set_text(state, army_templates_name(t) + " (" + std::to_string(army_templates_total(t)) + ")");
			}
		}
	}
	void render(sys::state& state, int32_t x, int32_t y) noexcept override {
		auto i = index(state);
		if(i < 0)
			return;
		bool const selected = i == state.ui_state.current_template;
		custom_release_fill(state, float(x), float(y), float(base_data.size.x), float(base_data.size.y), selected ? 0x2A4A6Au : 0x30302Cu);
		custom_release_frame(state, float(x), float(y), float(base_data.size.x), float(base_data.size.y), 1.0f,
			selected ? 0.95f : 0.45f, selected ? 0.82f : 0.42f, selected ? 0.35f : 0.36f);
	}
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		if(index(state) < 0)
			return message_result::unseen;
		return type == mouse_probe_type::click ? message_result::consumed : message_result::unseen;
	}
	message_result on_lbutton_down(sys::state& state, int32_t x, int32_t y, sys::key_modifiers mods) noexcept override {
		auto i = index(state);
		if(i < 0)
			return message_result::unseen;
		custom_release_click_sound(state);
		state.ui_state.current_template = i;
		army_templates.status.clear();
		army_templates_refresh(state);
		return message_result::consumed;
	}
};

// ---------------------------------------------------------------------------------------------------------------------
// right: how many of each unit

class army_template_unit_bg : public element_base {
public:
	int32_t slot = 0;
	void render(sys::state& state, int32_t x, int32_t y) noexcept override {
		auto types = army_templates_unit_types(state);
		if(army_templates.first_unit + slot >= int32_t(types.size()) || !army_templates_current(state))
			return;
		custom_release_fill(state, float(x), float(y), float(base_data.size.x), float(base_data.size.y), (slot % 2) ? 0x2C2C28u : 0x34342Fu);
	}
};

class army_template_unit_name : public custom_flags_text {
public:
	int32_t slot = 0;
	void on_update(sys::state& state) noexcept override {
		auto types = army_templates_unit_types(state);
		auto i = army_templates.first_unit + slot;
		if(i >= int32_t(types.size()) || !army_templates_current(state)) {
			set_text(state, "");
			return;
		}
		set_text(state, text::produce_simple_string(state, state.military_definitions.unit_base_definitions[types[size_t(i)]].name));
	}
};

class army_template_unit_count : public custom_flags_text {
public:
	int32_t slot = 0;
	void on_update(sys::state& state) noexcept override {
		auto types = army_templates_unit_types(state);
		auto i = army_templates.first_unit + slot;
		auto* t = army_templates_current(state);
		if(i >= int32_t(types.size()) || !t) {
			set_text(state, "");
			return;
		}
		set_text(state, std::to_string(int32_t(t->amounts[types[size_t(i)].index()])));
	}
};

class army_template_unit_change : public button_element_base {
public:
	int32_t slot = 0;
	int32_t delta = 1;
	dcon::unit_type_id type(sys::state& state) const {
		auto types = army_templates_unit_types(state);
		auto i = army_templates.first_unit + slot;
		return i < int32_t(types.size()) ? types[size_t(i)] : dcon::unit_type_id{};
	}
	void on_update(sys::state& state) noexcept override {
		auto* t = army_templates_current(state);
		auto id = type(state);
		set_visible(state, t != nullptr && bool(id));
		if(t && id) {
			auto v = int32_t(t->amounts[id.index()]);
			disabled = delta < 0 ? v <= 0 : v >= 99;
		}
	}
	void button_action(sys::state& state) noexcept override {
		auto* t = army_templates_current(state);
		auto id = type(state);
		if(!t || !id)
			return;
		auto& v = t->amounts[id.index()];
		v = uint8_t(std::clamp(int32_t(v) + delta, 0, 99));
		army_templates.status.clear();
		army_templates_save(state);
		army_templates_refresh(state);
	}
};

class army_template_name_edit : public edit_box_element_base {
public:
	void edit_box_update(sys::state& state, std::u16string_view s) noexcept override {
		auto* t = army_templates_current(state);
		if(!t)
			return;
		auto utf8 = simple_fs::utf16_to_utf8(s);
		// cut at a whole character that fits (23 bytes + the ending zero)
		size_t n = std::min(utf8.size(), sizeof(t->name) - 1);
		while(n > 0 && n < utf8.size() && (uint8_t(utf8[n]) & 0xC0) == 0x80)
			--n;
		std::memset(t->name, 0, sizeof(t->name));
		std::memcpy(t->name, utf8.data(), n);
		army_templates_save(state);
		if(state.ui_state.army_templates_window) // the rows show the new name (the box keeps its own text)
			state.ui_state.army_templates_window->impl_on_update(state);
	}
	void on_update(sys::state& state) noexcept override {
		auto* t = army_templates_current(state);
		set_visible(state, t != nullptr);
	}
	void show_name(sys::state& state) {
		auto* t = army_templates_current(state);
		set_text(state, t ? simple_fs::utf8_to_utf16(std::string(t->name, strnlen(t->name, sizeof(t->name)))) : std::u16string{});
	}
};

// ---------------------------------------------------------------------------------------------------------------------
// texts and buttons of the window

class army_templates_key_text : public custom_flags_text {
public:
	std::string_view key;
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::produce_simple_string(state, key));
	}
};

class army_templates_title : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::produce_simple_string(state, "vanilla_template_title"));
	}
};

class army_templates_page_text : public custom_flags_text {
public:
	bool units = false;
	void on_update(sys::state& state) noexcept override {
		int32_t total = units ? int32_t(army_templates_unit_types(state).size()) : int32_t(state.ui_state.templates.size());
		int32_t rows = units ? army_templates_unit_rows : army_templates_list_rows;
		int32_t first = units ? army_templates.first_unit : army_templates.first_template;
		if(units && !army_templates_current(state)) {
			set_text(state, "");
			return;
		}
		if(total <= rows) {
			set_text(state, "");
			return;
		}
		set_text(state, std::to_string(first / rows + 1) + " / " + std::to_string((total + rows - 1) / rows));
	}
};

class army_templates_page_button : public button_element_base {
public:
	bool units = false;
	int32_t direction = 1;
	void on_update(sys::state& state) noexcept override {
		int32_t total = units ? int32_t(army_templates_unit_types(state).size()) : int32_t(state.ui_state.templates.size());
		int32_t rows = units ? army_templates_unit_rows : army_templates_list_rows;
		int32_t first = units ? army_templates.first_unit : army_templates.first_template;
		set_visible(state, total > rows && (!units || army_templates_current(state)));
		disabled = direction < 0 ? first <= 0 : first + rows >= total;
	}
	void button_action(sys::state& state) noexcept override {
		int32_t total = units ? int32_t(army_templates_unit_types(state).size()) : int32_t(state.ui_state.templates.size());
		int32_t rows = units ? army_templates_unit_rows : army_templates_list_rows;
		int32_t& first = units ? army_templates.first_unit : army_templates.first_template;
		first = std::clamp(first + direction * rows, 0, std::max(0, total - 1));
		first -= first % rows;
		army_templates_refresh(state);
	}
};

class army_templates_location_text : public custom_flags_text {
public:
	void on_update(sys::state& state) noexcept override {
		auto p = army_templates_gather_province(state);
		if(!p) {
			set_text(state, "");
			return;
		}
		text::substitution_map m;
		text::add_to_substitution_map(m, text::variable_type::x, p);
		set_text(state, text::resolve_string_substitution(state, "vanilla_template_gather", m));
	}
};

class army_templates_status_text : public custom_flags_text {
public:
	void on_update(sys::state& state) noexcept override {
		if(!army_templates.status.empty()) {
			set_text(state, army_templates.status);
		} else if(!army_templates_current(state)) {
			set_text(state, text::produce_simple_string(state, state.ui_state.templates.empty() ? "vanilla_template_none_yet" : "vanilla_template_pick"));
		} else {
			set_text(state, "");
		}
	}
};

class army_templates_new_button : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		disabled = state.ui_state.templates.size() >= 1024;
	}
	void button_action(sys::state& state) noexcept override {
		sys::macro_builder_template t{};
		std::memset(&t, 0, sizeof(t));
		t.source = state.local_player_nation;
		auto name = text::produce_simple_string(state, "vanilla_template_default_name") + " " + std::to_string(state.ui_state.templates.size() + 1);
		std::memcpy(t.name, name.data(), std::min(name.size(), sizeof(t.name) - 1));
		state.ui_state.templates.push_back(t);
		state.ui_state.current_template = int32_t(state.ui_state.templates.size()) - 1;
		army_templates.first_template = state.ui_state.current_template - state.ui_state.current_template % army_templates_list_rows;
		army_templates.first_unit = 0;
		army_templates.status.clear();
		army_templates_save(state);
		army_templates_refresh(state);
	}
};

class army_templates_delete_button : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		disabled = army_templates_current(state) == nullptr;
	}
	void button_action(sys::state& state) noexcept override {
		auto i = state.ui_state.current_template;
		if(i < 0 || i >= int32_t(state.ui_state.templates.size()))
			return;
		state.ui_state.templates.erase(state.ui_state.templates.begin() + i);
		state.ui_state.current_template = -1;
		army_templates.first_template = std::min(army_templates.first_template, std::max(0, int32_t(state.ui_state.templates.size()) - 1));
		army_templates.first_template -= army_templates.first_template % army_templates_list_rows;
		army_templates.status.clear();
		army_templates_save(state);
		army_templates_refresh(state);
	}
};

class army_templates_train_button : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto* t = army_templates_current(state);
		disabled = !t || army_templates_total(*t) == 0 || !army_templates_gather_province(state);
	}
	void button_action(sys::state& state) noexcept override {
		auto* t = army_templates_current(state);
		auto target = army_templates_gather_province(state);
		if(!t || !target)
			return;
		std::vector<dcon::province_id> provinces;
		state.fill_vector_of_connected_provinces(target, true, provinces);
		std::array<uint8_t, sys::macro_builder_template::max_types> current{};
		current.fill(0);
		int32_t queued = provinces.empty() ? 0 : state.build_up_to_template_land(*t, target, provinces, current);
		army_templates_report(state, queued, army_templates_total(*t));
		army_templates_refresh(state);
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		text::add_line(state, contents, "vanilla_template_train_tip");
	}
};

class army_templates_fill_button : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto* t = army_templates_current(state);
		disabled = !t || army_templates_total(*t) == 0 || !army_templates_selected_army(state);
	}
	void button_action(sys::state& state) noexcept override {
		auto* t = army_templates_current(state);
		auto a = army_templates_selected_army(state);
		if(!t || !a)
			return;
		auto location = state.world.army_get_location_from_army_location(a);
		std::array<uint8_t, sys::macro_builder_template::max_types> current{};
		current.fill(0);
		for(auto reg : state.world.army_get_army_membership(a)) {
			auto i = reg.get_regiment().get_type().index();
			if(i >= 0 && i < int32_t(current.size()) && current[size_t(i)] < 255)
				current[size_t(i)] += 1;
		}
		int32_t missing = 0;
		for(size_t i = 0; i < current.size(); ++i)
			missing += std::max(0, int32_t(t->amounts[i]) - int32_t(current[i]));
		std::vector<dcon::province_id> provinces;
		state.fill_vector_of_connected_provinces(location, true, provinces);
		int32_t queued = (provinces.empty() || missing == 0) ? 0 : state.build_up_to_template_land(*t, location, provinces, current);
		army_templates_report(state, queued, missing);
		army_templates_refresh(state);
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		text::add_line(state, contents, army_templates_selected_army(state) ? "vanilla_template_fill_tip" : "vanilla_template_fill_select");
	}
};

class army_templates_close_button : public button_element_base {
public:
	void button_action(sys::state& state) noexcept override {
		if(parent)
			parent->set_visible(state, false);
	}
};

// ---------------------------------------------------------------------------------------------------------------------

class army_templates_window : public window_element_base {
public:
	dcon::gui_def_id row_text_def{};
	dcon::gui_def_id minus_def{};
	dcon::gui_def_id plus_def{};
	army_template_name_edit* name_edit = nullptr;

	void on_create(sys::state& state) noexcept override {
		window_element_base::on_create(state);
		// template rows (left) and unit rows (right), built from the window's own text and arrow definitions
		for(int32_t i = 0; i < army_templates_list_rows; ++i) {
			auto row = std::make_unique<army_template_row>();
			row->slot = i;
			row->base_data.position = xy_pair{ 30, int16_t(146 + i * 30) };
			row->base_data.size = xy_pair{ 200, 28 };
			auto* r = row.get();
			add_child_to_front(std::move(row));
			if(row_text_def) {
				auto t = custom_flags_make_text(state, row_text_def, 38, int16_t(150 + i * 30), 186, 20);
				r->label = t.get();
				add_child_to_front(std::move(t));
			}
		}
		for(int32_t i = 0; i < army_templates_unit_rows; ++i) {
			int16_t const y = int16_t(186 + i * 30);
			auto bg = std::make_unique<army_template_unit_bg>();
			bg->slot = i;
			bg->base_data.position = xy_pair{ 260, y };
			bg->base_data.size = xy_pair{ 350, 28 };
			add_child_to_front(std::move(bg));
			if(row_text_def) {
				auto name = make_element_by_type<army_template_unit_name>(state, row_text_def);
				name->slot = i;
				name->base_data.position = xy_pair{ 268, int16_t(y + 4) };
				name->base_data.size = xy_pair{ 220, 20 };
				add_child_to_front(std::move(name));
				auto count = make_element_by_type<army_template_unit_count>(state, row_text_def);
				count->slot = i;
				count->base_data.position = xy_pair{ 526, int16_t(y + 4) };
				count->base_data.size = xy_pair{ 40, 20 };
				add_child_to_front(std::move(count));
			}
			if(minus_def) {
				auto b = make_element_by_type<army_template_unit_change>(state, minus_def);
				b->slot = i;
				b->delta = -1;
				b->base_data.position = xy_pair{ 500, int16_t(y + 4) };
				add_child_to_front(std::move(b));
			}
			if(plus_def) {
				auto b = make_element_by_type<army_template_unit_change>(state, plus_def);
				b->slot = i;
				b->delta = 1;
				b->base_data.position = xy_pair{ 568, int16_t(y + 4) };
				add_child_to_front(std::move(b));
			}
		}
	}

	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override {
		auto key_text = [&](std::string_view key) {
			auto t = make_element_by_type<army_templates_key_text>(state, id);
			t->key = key;
			return t;
		};
		if(name == "background") {
			auto ptr = make_element_by_type<opaque_element_base>(state, id);
			ptr->base_data.size = base_data.size;
			return ptr;
		} else if(name == "banner") {
			return make_element_by_type<image_element_base>(state, id);
		} else if(name == "title") {
			return make_element_by_type<army_templates_title>(state, id);
		} else if(name == "hint") {
			return key_text("vanilla_template_hint");
		} else if(name == "list_label") {
			return key_text("vanilla_template_list");
		} else if(name == "units_label") {
			return key_text("vanilla_template_units");
		} else if(name == "name_label") {
			return key_text("vanilla_template_name");
		} else if(name == "row_text") {
			row_text_def = id;
			return make_element_by_type<invisible_element>(state, id);
		} else if(name == "minus") {
			minus_def = id;
			return make_element_by_type<invisible_element>(state, id);
		} else if(name == "plus") {
			plus_def = id;
			return make_element_by_type<invisible_element>(state, id);
		} else if(name == "name_edit") {
			auto ptr = make_element_by_type<army_template_name_edit>(state, id);
			name_edit = ptr.get();
			return ptr;
		} else if(name == "list_prev" || name == "list_next" || name == "unit_prev" || name == "unit_next") {
			auto ptr = make_element_by_type<army_templates_page_button>(state, id);
			ptr->units = name.substr(0, 4) == "unit";
			ptr->direction = name.substr(name.size() - 4) == "prev" ? -1 : 1;
			return ptr;
		} else if(name == "list_page" || name == "unit_page") {
			auto ptr = make_element_by_type<army_templates_page_text>(state, id);
			ptr->units = name == "unit_page";
			return ptr;
		} else if(name == "location") {
			return make_element_by_type<army_templates_location_text>(state, id);
		} else if(name == "status") {
			return make_element_by_type<army_templates_status_text>(state, id);
		} else if(name == "new_template") {
			return make_element_by_type<army_templates_new_button>(state, id);
		} else if(name == "delete_template") {
			return make_element_by_type<army_templates_delete_button>(state, id);
		} else if(name == "fill_army") {
			return make_element_by_type<army_templates_fill_button>(state, id);
		} else if(name == "train_army") {
			return make_element_by_type<army_templates_train_button>(state, id);
		} else if(name == "close") {
			return make_element_by_type<army_templates_close_button>(state, id);
		}
		return nullptr;
	}
	// taps on empty parts of the window stay in it
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		return message_result::consumed;
	}
	void show_current_name(sys::state& state) {
		if(name_edit)
			name_edit->show_name(state);
	}
};

inline void army_templates_refresh(sys::state& state) {
	if(state.ui_state.army_templates_window) {
		static_cast<army_templates_window*>(state.ui_state.army_templates_window)->show_current_name(state);
		state.ui_state.army_templates_window->impl_on_update(state);
	}
	if(state.ui_state.build_unit_window && state.ui_state.build_unit_window->is_visible())
		state.ui_state.build_unit_window->impl_on_update(state);
}

inline void open_army_templates(sys::state& state) {
	army_templates_load(state);
	if(!state.ui_state.army_templates_window) {
		auto it = state.ui_state.defs_by_name.find(state.lookup_key("alice_army_templates_window"));
		if(it == state.ui_state.defs_by_name.end())
			return;
		auto window = make_element_by_type<army_templates_window>(state, it->second.definition);
		state.ui_state.army_templates_window = window.get();
		state.ui_state.root->add_child_to_front(std::move(window));
	}
	army_templates.status.clear();
	state.ui_state.army_templates_window->set_visible(state, true);
	state.ui_state.root->move_child_to_front(state.ui_state.army_templates_window);
	army_templates_refresh(state);
}

inline void army_templates_new(sys::state& state) {
	army_templates_load(state);
	if(state.ui_state.templates.size() >= 1024)
		return;
	sys::macro_builder_template t{};
	std::memset(&t, 0, sizeof(t));
	t.source = state.local_player_nation;
	auto name = text::produce_simple_string(state, "vanilla_template_default_name") + " " + std::to_string(state.ui_state.templates.size() + 1);
	std::memcpy(t.name, name.data(), std::min(name.size(), sizeof(t.name) - 1));
	state.ui_state.templates.push_back(t);
	state.ui_state.current_template = int32_t(state.ui_state.templates.size()) - 1;
	army_templates.first_template = state.ui_state.current_template - state.ui_state.current_template % army_templates_list_rows;
	army_templates.first_unit = 0;
	army_templates_save(state);
}

inline void open_army_template_editor(sys::state& state, int32_t index) {
	army_templates_load(state);
	if(index >= 0 && index < int32_t(state.ui_state.templates.size())) {
		state.ui_state.current_template = index;
		army_templates.first_template = index - index % army_templates_list_rows;
		army_templates.first_unit = 0;
	}
	open_army_templates(state);
}

// trains every unit of a template: soldiers from your provinces connected by land, gathering in the selected
// province of yours (or the capital); returns the message to show
inline std::string army_templates_train(sys::state& state, int32_t index) {
	if(index < 0 || index >= int32_t(state.ui_state.templates.size()))
		return std::string{};
	auto& t = state.ui_state.templates[size_t(index)];
	auto target = army_templates_gather_province(state);
	if(!target)
		return std::string{};
	std::vector<dcon::province_id> provinces;
	state.fill_vector_of_connected_provinces(target, true, provinces);
	std::array<uint8_t, sys::macro_builder_template::max_types> current{};
	current.fill(0);
	int32_t queued = provinces.empty() ? 0 : state.build_up_to_template_land(t, target, provinces, current);
	army_templates_report(state, queued, army_templates_total(t));
	auto result = army_templates.status;
	army_templates.status.clear();
	return result;
}

// ---------------------------------------------------------------------------------------------------------------------
// Build Army window, templates mode: the "Units Being Built" column shows the templates; tap one to train it

class template_build_row : public element_base {
public:
	int32_t slot = 0;
	int32_t* first = nullptr;
	std::string* status = nullptr;
	custom_flags_text* name = nullptr;
	custom_flags_text* units = nullptr;
	int32_t index(sys::state& state) const {
		auto i = (first ? *first : 0) + slot;
		return i < int32_t(state.ui_state.templates.size()) ? i : -1;
	}
	void on_update(sys::state& state) noexcept override {
		auto i = index(state);
		if(i < 0) {
			if(name)
				name->set_text(state, "");
			if(units)
				units->set_text(state, "");
			return;
		}
		auto const& t = state.ui_state.templates[size_t(i)];
		if(name)
			name->set_text(state, army_templates_name(t));
		if(units) {
			std::string list;
			auto const count = std::min(uint32_t(state.military_definitions.unit_base_definitions.size()), sys::macro_builder_template::max_types);
			for(uint32_t k = 0; k < count; ++k) {
				if(t.amounts[k] == 0)
					continue;
				if(!list.empty())
					list += ", ";
				list += std::to_string(int32_t(t.amounts[k])) + " " + text::produce_simple_string(state, state.military_definitions.unit_base_definitions[dcon::unit_type_id{ dcon::unit_type_id::value_base_t(k) }].name);
			}
			units->set_text(state, list.empty() ? text::produce_simple_string(state, "vanilla_template_empty") : list);
		}
	}
	void render(sys::state& state, int32_t x, int32_t y) noexcept override {
		if(index(state) < 0)
			return;
		custom_release_fill(state, float(x), float(y), float(base_data.size.x), float(base_data.size.y), 0x3C3222u);
		custom_release_frame(state, float(x), float(y), float(base_data.size.x), float(base_data.size.y), 1.0f, 0.62f, 0.52f, 0.30f);
	}
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		if(index(state) < 0)
			return message_result::unseen;
		return (type == mouse_probe_type::click || type == mouse_probe_type::tooltip) ? message_result::consumed : message_result::unseen;
	}
	message_result on_lbutton_down(sys::state& state, int32_t x, int32_t y, sys::key_modifiers mods) noexcept override {
		auto i = index(state);
		if(i < 0)
			return message_result::unseen;
		custom_release_click_sound(state);
		auto msg = army_templates_train(state, i);
		if(status)
			*status = msg;
		if(parent)
			parent->impl_on_update(state);
		return message_result::consumed;
	}
	message_result on_rbutton_down(sys::state& state, int32_t x, int32_t y, sys::key_modifiers mods) noexcept override {
		auto i = index(state);
		if(i < 0)
			return message_result::unseen;
		custom_release_click_sound(state);
		open_army_template_editor(state, i);
		return message_result::consumed;
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return index(state) >= 0 ? tooltip_behavior::variable_tooltip : tooltip_behavior::no_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		text::add_line(state, contents, "vanilla_template_row_tip");
	}
};

// the template being made: units tapped in the Build Army list while in templates mode
inline std::array<uint8_t, sys::macro_builder_template::max_types> army_template_draft{};
inline std::string army_template_build_status;

inline int32_t army_template_draft_total() {
	int32_t total = 0;
	for(auto a : army_template_draft)
		total += a;
	return total;
}

inline void army_template_draft_add(sys::state& state, dcon::unit_type_id utid) {
	if(!utid || utid.index() >= int32_t(army_template_draft.size()))
		return;
	if(!state.military_definitions.unit_base_definitions[utid].is_land)
		return;
	auto& v = army_template_draft[size_t(utid.index())];
	if(v < 99)
		++v;
	army_template_build_status.clear();
}

// the draft's unit types, in order, with their counts
inline std::vector<std::pair<dcon::unit_type_id, int32_t>> army_template_draft_lines() {
	std::vector<std::pair<dcon::unit_type_id, int32_t>> result;
	for(size_t i = 0; i < army_template_draft.size(); ++i) {
		if(army_template_draft[i] > 0)
			result.emplace_back(dcon::unit_type_id{ dcon::unit_type_id::value_base_t(i) }, int32_t(army_template_draft[i]));
	}
	return result;
}

class template_build_header : public custom_flags_text {
public:
	bool saved_list = false; // false: "New template", true: "Templates  N"
	void on_update(sys::state& state) noexcept override {
		if(saved_list)
			set_text(state, text::produce_simple_string(state, "vanilla_template_list") + "   " + std::to_string(state.ui_state.templates.size()));
		else
			set_text(state, text::produce_simple_string(state, "vanilla_template_new_title") + "   " + std::to_string(army_template_draft_total()));
	}
};

// one line of the draft ("3 Infantry"): tap to take one away
class template_draft_line : public element_base {
public:
	int32_t slot = 0;
	int32_t slots = 1;
	custom_flags_text* label = nullptr;
	void on_update(sys::state& state) noexcept override {
		auto lines = army_template_draft_lines();
		if(!label)
			return;
		if(slot >= int32_t(lines.size())) {
			label->set_text(state, "");
			return;
		}
		if(slot == slots - 1 && int32_t(lines.size()) > slots) { // last line: the rest
			int32_t more = 0;
			for(size_t i = size_t(slot); i < lines.size(); ++i)
				more += lines[i].second;
			text::substitution_map m;
			text::add_to_substitution_map(m, text::variable_type::x, int64_t(more));
			label->set_text(state, text::resolve_string_substitution(state, "vanilla_template_more_units", m));
			return;
		}
		auto const& l = lines[size_t(slot)];
		label->set_text(state, std::to_string(l.second) + " " + text::produce_simple_string(state, state.military_definitions.unit_base_definitions[l.first].name));
	}
	bool active() const {
		return slot < int32_t(army_template_draft_lines().size());
	}
	void render(sys::state& state, int32_t x, int32_t y) noexcept override {
		if(!active())
			return;
		custom_release_fill(state, float(x), float(y), float(base_data.size.x), float(base_data.size.y), 0x3C3222u);
		custom_release_frame(state, float(x), float(y), float(base_data.size.x), float(base_data.size.y), 1.0f, 0.62f, 0.52f, 0.30f);
	}
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		if(!active())
			return message_result::unseen;
		return (type == mouse_probe_type::click || type == mouse_probe_type::tooltip) ? message_result::consumed : message_result::unseen;
	}
	message_result on_lbutton_down(sys::state& state, int32_t x, int32_t y, sys::key_modifiers mods) noexcept override {
		auto lines = army_template_draft_lines();
		if(slot >= int32_t(lines.size()))
			return message_result::unseen;
		custom_release_click_sound(state);
		auto& v = army_template_draft[size_t(lines[size_t(slot)].first.index())];
		if(v > 0)
			--v;
		army_template_build_status.clear();
		if(parent)
			parent->impl_on_update(state);
		return message_result::consumed;
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return active() ? tooltip_behavior::variable_tooltip : tooltip_behavior::no_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		text::add_line(state, contents, "vanilla_template_draft_tip");
	}
};

// the X on the "New template" bar: empties the draft
class template_draft_clear_button : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		disabled = army_template_draft_total() == 0;
	}
	void button_action(sys::state& state) noexcept override {
		army_template_draft.fill(0);
		army_template_build_status.clear();
		if(parent)
			parent->impl_on_update(state);
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		text::add_line(state, contents, "vanilla_template_clear_tip");
	}
};

class template_build_footer : public simple_text_element_base { // dark text on the light list background
public:
	int32_t line = 0; // 0: where units gather, 1: last result or hint; 2: the empty-draft hint
	void on_update(sys::state& state) noexcept override {
		if(line == 2) {
			set_text(state, army_template_draft_total() == 0 ? text::produce_simple_string(state, "vanilla_template_draft_hint") : std::string{});
			return;
		}
		if(line == 0) {
			auto p = army_templates_gather_province(state);
			if(!p) {
				set_text(state, "");
				return;
			}
			text::substitution_map m;
			text::add_to_substitution_map(m, text::variable_type::x, p);
			set_text(state, text::resolve_string_substitution(state, "vanilla_template_gather_short", m));
		} else if(!army_template_build_status.empty()) {
			set_text(state, army_template_build_status);
		} else {
			set_text(state, text::produce_simple_string(state, state.ui_state.templates.empty() ? "vanilla_template_none_yet_build" : "vanilla_template_tap_hint"));
		}
	}
};

class template_build_page_button : public button_element_base {
public:
	int32_t* first = nullptr;
	int32_t rows = 1;
	int32_t direction = 1;
	void on_update(sys::state& state) noexcept override {
		auto total = int32_t(state.ui_state.templates.size());
		set_visible(state, total > rows);
		disabled = direction < 0 ? (*first <= 0) : (*first + rows >= total);
	}
	void button_action(sys::state& state) noexcept override {
		auto total = int32_t(state.ui_state.templates.size());
		*first = std::clamp(*first + direction * rows, 0, std::max(0, total - 1));
		*first -= *first % rows;
		if(parent)
			parent->impl_on_update(state);
	}
};

// Build Army window, templates mode: covers the "Units Being Built" column. Top: the new template (the units tapped
// on the left); below: the saved templates (tap one to train it, hold to edit it); bottom: where units gather.
class template_build_panel : public window_element_base {
public:
	dcon::gui_def_id header_def{};
	dcon::gui_def_id row_def{};
	dcon::gui_def_id dark_def{};
	dcon::gui_def_id prev_def{};
	dcon::gui_def_id next_def{};
	dcon::gui_def_id clear_def{}; // the window's own "cancel all" X
	int32_t first = 0;
	int32_t rows = 1;
	int16_t header_height = 28;
	int16_t list_header_y = 0;
	static constexpr int32_t draft_lines = 4;

	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override {
		if(name == "header")
			header_def = id;
		else if(name == "row_text")
			row_def = id;
		else if(name == "dark_text")
			dark_def = id;
		else if(name == "prev")
			prev_def = id;
		else if(name == "next")
			next_def = id;
		return make_element_by_type<invisible_element>(state, id);
	}
	// called once its place and size are known
	void build(sys::state& state) {
		int16_t const w = base_data.size.x;
		int16_t const h = base_data.size.y;
		// "New template" bar and its lines
		if(header_def) {
			auto ht = make_element_by_type<template_build_header>(state, header_def);
			ht->saved_list = false;
			ht->base_data.position = xy_pair{ 12, int16_t((header_height - 24) / 2) };
			ht->base_data.size = xy_pair{ int16_t(w - 60), 24 };
			add_child_to_front(std::move(ht));
		}
		if(clear_def) {
			auto x = make_element_by_type<template_draft_clear_button>(state, clear_def);
			x->base_data.position = xy_pair{ int16_t(w - x->base_data.size.x - 6), int16_t(std::max(0, (header_height - x->base_data.size.y) / 2)) };
			add_child_to_front(std::move(x));
		}
		int16_t const line_h = 24;
		int16_t y = int16_t(header_height + 4);
		if(dark_def) {
			auto hint = make_element_by_type<template_build_footer>(state, dark_def);
			hint->line = 2;
			hint->base_data.position = xy_pair{ 8, int16_t(y + 30) };
			hint->base_data.size = xy_pair{ int16_t(w - 16), 20 };
			add_child_to_front(std::move(hint));
		}
		for(int32_t i = 0; i < draft_lines; ++i) {
			auto line = std::make_unique<template_draft_line>();
			line->slot = i;
			line->slots = draft_lines;
			line->base_data.position = xy_pair{ 6, y };
			line->base_data.size = xy_pair{ int16_t(w - 12), line_h };
			auto* l = line.get();
			add_child_to_front(std::move(line));
			if(row_def) {
				auto t = custom_flags_make_text(state, row_def, 14, int16_t(y + 2), int16_t(w - 28), 20);
				l->label = t.get();
				add_child_to_front(std::move(t));
			}
			y = int16_t(y + line_h + 2);
		}
		// "Templates" bar and the saved templates
		list_header_y = int16_t(y + 4);
		if(header_def) {
			auto ht = make_element_by_type<template_build_header>(state, header_def);
			ht->saved_list = true;
			ht->base_data.position = xy_pair{ 12, int16_t(list_header_y + (header_height - 24) / 2) };
			ht->base_data.size = xy_pair{ int16_t(w - 24), 24 };
			add_child_to_front(std::move(ht));
		}
		int16_t const footer = 76;
		int16_t const row_h = 46;
		int16_t const top = int16_t(list_header_y + header_height + 6);
		rows = std::max(1, (h - top - footer) / (row_h + 4));
		for(int32_t i = 0; i < rows; ++i) {
			int16_t const ry = int16_t(top + i * (row_h + 4));
			auto row = std::make_unique<template_build_row>();
			row->slot = i;
			row->first = &first;
			row->status = &army_template_build_status;
			row->base_data.position = xy_pair{ 6, ry };
			row->base_data.size = xy_pair{ int16_t(w - 12), row_h };
			auto* r = row.get();
			add_child_to_front(std::move(row));
			if(row_def) {
				auto n = custom_flags_make_text(state, row_def, 14, int16_t(ry + 3), int16_t(w - 28), 20);
				r->name = n.get();
				add_child_to_front(std::move(n));
				auto u = custom_flags_make_text(state, row_def, 14, int16_t(ry + 23), int16_t(w - 28), 20);
				r->units = u.get();
				add_child_to_front(std::move(u));
			}
		}
		int16_t const fy = int16_t(h - footer);
		if(prev_def) {
			auto b = make_element_by_type<template_build_page_button>(state, prev_def);
			b->first = &first;
			b->rows = rows;
			b->direction = -1;
			b->base_data.position = xy_pair{ 10, fy };
			add_child_to_front(std::move(b));
		}
		if(next_def) {
			auto b = make_element_by_type<template_build_page_button>(state, next_def);
			b->first = &first;
			b->rows = rows;
			b->direction = 1;
			b->base_data.position = xy_pair{ int16_t(w - 34), fy };
			add_child_to_front(std::move(b));
		}
		if(dark_def) {
			for(int32_t line = 0; line < 2; ++line) {
				auto f = make_element_by_type<template_build_footer>(state, dark_def);
				f->line = line;
				f->base_data.position = xy_pair{ 8, int16_t(fy + 24 + line * 24) };
				f->base_data.size = xy_pair{ int16_t(w - 16), 20 };
				add_child_to_front(std::move(f));
			}
		}
	}
	void render(sys::state& state, int32_t x, int32_t y) noexcept override {
		// list background and header bars, close to the Build Army window's own colours
		custom_release_fill(state, float(x), float(y), float(base_data.size.x), float(base_data.size.y), 0xD8D3CAu);
		custom_release_fill(state, float(x), float(y), float(base_data.size.x), float(header_height), 0x4E1C2Cu);
		custom_release_fill(state, float(x), float(y + list_header_y), float(base_data.size.x), float(header_height), 0x4E1C2Cu);
		custom_release_frame(state, float(x), float(y), float(base_data.size.x), float(base_data.size.y), 1.0f, 0.55f, 0.47f, 0.32f);
		window_element_base::render(state, x, y);
	}
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		return message_result::consumed; // covers the queue below it
	}
};

// Build Army window, templates mode: "Save template" beside Close keeps the units tapped so far as a new template
class template_build_save_button : public button_element_base {
public:
	void on_reset_text(sys::state& state) noexcept override {
		button_element_base::on_reset_text(state);
		set_button_text(state, text::produce_simple_string(state, "vanilla_template_save"));
	}
	void on_update(sys::state& state) noexcept override {
		disabled = army_template_draft_total() == 0 || state.ui_state.templates.size() >= 1024;
	}
	void button_action(sys::state& state) noexcept override {
		if(army_template_draft_total() == 0)
			return;
		army_templates_load(state);
		sys::macro_builder_template t{};
		std::memset(&t, 0, sizeof(t));
		t.source = state.local_player_nation;
		auto name = text::produce_simple_string(state, "vanilla_template_default_name") + " " + std::to_string(state.ui_state.templates.size() + 1);
		std::memcpy(t.name, name.data(), std::min(name.size(), sizeof(t.name) - 1));
		for(size_t i = 0; i < army_template_draft.size() && i < sys::macro_builder_template::max_types; ++i)
			t.amounts[i] = army_template_draft[i];
		state.ui_state.templates.push_back(t);
		army_templates_save(state);
		army_template_draft.fill(0);
		text::substitution_map m;
		text::add_to_substitution_map(m, text::variable_type::x, std::string_view{ name });
		army_template_build_status = text::resolve_string_substitution(state, "vanilla_template_saved", m);
		army_templates_refresh(state);
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		text::add_line(state, contents, "vanilla_template_save_tip");
	}
};

} // namespace ui
