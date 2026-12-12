#pragma once
// Army templates (military tab -> "Templates", beside "Build new army"): the Build Army window in templates mode.
// Tapping units in its list fills a new template instead of building them; "Save template" keeps it; tapping a saved
// template trains all of its units (soldiers from your provinces connected by land, gathering in the selected
// province of yours, or the capital); holding one opens the editor (name, how many of each unit, delete).
// Templates are the macro builder's (state.ui_state.templates), kept per scenario in the templates folder.

#include "gui_element_types.hpp"
#include "gui_custom_flags.hpp"
#include "simple_fs.hpp"
#include "text.hpp"

namespace ui {

// ---------------------------------------------------------------------------------------------------------------------
// storage

struct army_templates_state {
	bool loaded = false;
	bool editing_draft = false; // the editor shows the new template (not a saved one)
	int32_t first_unit = 0; // editor: first unit row
};
inline army_templates_state army_templates;

inline constexpr int32_t army_templates_unit_rows = 8;

inline void army_templates_load(sys::state& state) {
	if(army_templates.loaded)
		return;
	army_templates.loaded = true;
	if(!state.ui_state.templates.empty())
		return;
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

inline sys::macro_builder_template* army_templates_current(sys::state& state);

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

// "3 Infantry, 1 Artillery"
inline std::string army_templates_units_text(sys::state& state, uint8_t const* amounts) {
	std::string list;
	auto const count = std::min(uint32_t(state.military_definitions.unit_base_definitions.size()), sys::macro_builder_template::max_types);
	for(uint32_t k = 0; k < count; ++k) {
		if(amounts[k] == 0)
			continue;
		if(!list.empty())
			list += ", ";
		list += std::to_string(int32_t(amounts[k])) + " " + text::produce_simple_string(state, state.military_definitions.unit_base_definitions[dcon::unit_type_id{ dcon::unit_type_id::value_base_t(k) }].name);
	}
	return list;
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

// where trained units gather: the selected province if it is yours, else the capital
inline dcon::province_id army_templates_gather_province(sys::state& state) {
	auto const n = state.local_player_nation;
	auto p = state.map_state.selected_province;
	if(p && p.index() < state.province_definitions.first_sea_province.index() && state.world.province_get_nation_from_province_ownership(p) == n)
		return p;
	return state.world.nation_get_capital(n);
}

inline std::string army_templates_report(sys::state& state, int32_t queued, int32_t wanted) {
	text::substitution_map m;
	text::add_to_substitution_map(m, text::variable_type::x, int64_t(queued));
	text::add_to_substitution_map(m, text::variable_type::y, int64_t(wanted));
	if(wanted <= 0)
		return text::produce_simple_string(state, "vanilla_template_nothing_missing");
	if(queued <= 0)
		return text::produce_simple_string(state, "vanilla_template_no_soldiers");
	if(queued < wanted)
		return text::resolve_string_substitution(state, "vanilla_template_some", m);
	return text::resolve_string_substitution(state, "vanilla_template_all", m);
}

// trains every unit of a template; returns what happened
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
	return army_templates_report(state, queued, army_templates_total(t));
}

// ---------------------------------------------------------------------------------------------------------------------
// the template being made: units tapped in the Build Army list while in templates mode

// the new template's name (empty: "Template N" when saved) and units; the editor shows it as the template number
// army_template_draft_index
inline sys::macro_builder_template army_template_draft{};
inline constexpr int32_t army_template_draft_index = -100;
inline constexpr size_t army_template_max_types = sys::macro_builder_template::max_types;
inline std::vector<uint16_t> army_template_draft_order; // in the order they were tapped (tap the row: last one out)
inline std::string army_template_build_status;

inline sys::macro_builder_template* army_templates_current(sys::state& state) {
	if(army_templates.editing_draft)
		return &army_template_draft;
	auto i = state.ui_state.current_template;
	if(i < 0 || i >= int32_t(state.ui_state.templates.size()))
		return nullptr;
	return &state.ui_state.templates[size_t(i)];
}

inline int32_t army_template_draft_total() {
	int32_t total = 0;
	for(auto a : army_template_draft.amounts)
		total += a;
	return total;
}

inline void army_template_draft_clear() {
	std::memset(army_template_draft.amounts, 0, sizeof(army_template_draft.amounts));
	std::memset(army_template_draft.name, 0, sizeof(army_template_draft.name));
	army_template_draft_order.clear();
}

inline void army_template_draft_add(sys::state& state, dcon::unit_type_id utid) {
	if(!utid || utid.index() >= int32_t(army_template_max_types))
		return;
	if(!state.military_definitions.unit_base_definitions[utid].is_land)
		return;
	auto& v = army_template_draft.amounts[size_t(utid.index())];
	if(v < 99) {
		++v;
		army_template_draft_order.push_back(uint16_t(utid.index()));
	}
	army_template_build_status.clear();
}

inline void army_template_draft_remove_last() {
	while(!army_template_draft_order.empty()) {
		auto i = army_template_draft_order.back();
		army_template_draft_order.pop_back();
		if(i < army_template_max_types && army_template_draft.amounts[i] > 0) {
			--army_template_draft.amounts[i];
			return;
		}
	}
	// units added in the editor are not in the tap order: the last kind of unit then
	for(size_t i = army_template_max_types; i-- > 0;) {
		if(army_template_draft.amounts[i] > 0) {
			--army_template_draft.amounts[i];
			return;
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Victoria 2 look: rows are the brown bars of the Build Army list ("build_unit_entry" -> "build_button")

inline dcon::gui_def_id army_templates_top_def(sys::state& state, std::string_view name) {
	auto it = state.ui_state.defs_by_name.find(state.lookup_key(name));
	return it == state.ui_state.defs_by_name.end() ? dcon::gui_def_id{} : it->second.definition;
}
inline dcon::gui_def_id army_templates_child_def(sys::state& state, dcon::gui_def_id window, std::string_view name) {
	if(!window)
		return dcon::gui_def_id{};
	auto const& w = state.ui_defs.gui[window];
	if(w.get_element_type() != element_type::window)
		return dcon::gui_def_id{};
	for(uint32_t i = 0; i < w.data.window.num_children; ++i) {
		dcon::gui_def_id c{ dcon::gui_def_id::value_base_t(w.data.window.first_child.index() + i) };
		if(text::lowercase_str(state.to_string_view(state.ui_defs.gui[c].name)) == name)
			return c;
	}
	return dcon::gui_def_id{};
}
inline dcon::gui_def_id army_templates_row_bar_def(sys::state& state) {
	return army_templates_child_def(state, army_templates_top_def(state, "build_unit_entry"), "build_button");
}

class template_vanilla_row : public tinted_button_element_base {
public:
	template_vanilla_row() {
		color = sys::pack_color(255, 255, 255);
	}
	virtual bool row_active(sys::state& state) {
		return true;
	}
	void on_create(sys::state& state) noexcept override {
		tinted_button_element_base::on_create(state);
		set_button_text(state, "");
	}
	void on_reset_text(sys::state& state) noexcept override {
		set_button_text(state, "");
	}
	void render(sys::state& state, int32_t x, int32_t y) noexcept override {
		if(row_active(state))
			tinted_button_element_base::render(state, x, y);
	}
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		if(!row_active(state))
			return message_result::unseen;
		return tinted_button_element_base::test_mouse(state, x, y, type);
	}
};

template<typename T>
inline std::unique_ptr<T> army_templates_make_bar(sys::state& state, dcon::gui_def_id bar_def, int16_t x, int16_t y, int16_t w, int16_t h) {
	std::unique_ptr<T> ptr = bar_def ? make_element_by_type<T>(state, bar_def) : std::make_unique<T>();
	ptr->base_data.position = xy_pair{ x, y };
	ptr->base_data.size = xy_pair{ w, h };
	return ptr;
}

inline void army_templates_refresh(sys::state& state);

// ---------------------------------------------------------------------------------------------------------------------
// editor (hold a template): its name, how many of each unit, delete

class army_template_unit_bg : public template_vanilla_row {
public:
	int32_t slot = 0;
	bool row_active(sys::state& state) override {
		auto types = army_templates_unit_types(state);
		return army_templates.first_unit + slot < int32_t(types.size()) && army_templates_current(state);
	}
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		return message_result::unseen; // only a background: the arrows on it take the taps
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
		if(!army_templates.editing_draft)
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
		if(!army_templates.editing_draft)
			army_templates_save(state);
		if(state.ui_state.build_unit_window && state.ui_state.build_unit_window->is_visible())
			state.ui_state.build_unit_window->impl_on_update(state);
	}
	void show_name(sys::state& state) {
		auto* t = army_templates_current(state);
		set_text(state, t ? simple_fs::utf8_to_utf16(std::string(t->name, strnlen(t->name, sizeof(t->name)))) : std::u16string{});
	}
};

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
		set_text(state, text::produce_simple_string(state, army_templates.editing_draft ? "vanilla_template_new_title_edit" : "vanilla_template_edit_title"));
	}
};

class army_templates_page_text : public custom_flags_text {
public:
	void on_update(sys::state& state) noexcept override {
		int32_t total = int32_t(army_templates_unit_types(state).size());
		if(total <= army_templates_unit_rows) {
			set_text(state, "");
			return;
		}
		set_text(state, std::to_string(army_templates.first_unit / army_templates_unit_rows + 1) + " / " + std::to_string((total + army_templates_unit_rows - 1) / army_templates_unit_rows));
	}
};

class army_templates_page_button : public button_element_base {
public:
	int32_t direction = 1;
	void on_update(sys::state& state) noexcept override {
		int32_t total = int32_t(army_templates_unit_types(state).size());
		set_visible(state, total > army_templates_unit_rows);
		disabled = direction < 0 ? army_templates.first_unit <= 0 : army_templates.first_unit + army_templates_unit_rows >= total;
	}
	void button_action(sys::state& state) noexcept override {
		int32_t total = int32_t(army_templates_unit_types(state).size());
		auto& first = army_templates.first_unit;
		first = std::clamp(first + direction * army_templates_unit_rows, 0, std::max(0, total - 1));
		first -= first % army_templates_unit_rows;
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
		if(army_templates.editing_draft) { // the new template: emptied
			army_template_draft_clear();
		} else {
			if(i < 0 || i >= int32_t(state.ui_state.templates.size()))
				return;
			state.ui_state.templates.erase(state.ui_state.templates.begin() + i);
			army_templates_save(state);
		}
		state.ui_state.current_template = -1;
		if(parent)
			parent->set_visible(state, false);
		army_templates_refresh(state);
	}
};

class army_templates_close_button : public button_element_base {
public:
	void button_action(sys::state& state) noexcept override {
		if(parent)
			parent->set_visible(state, false);
		army_templates_refresh(state);
	}
};

class army_template_edit_window : public window_element_base {
public:
	dcon::gui_def_id row_text_def{};
	dcon::gui_def_id minus_def{};
	dcon::gui_def_id plus_def{};
	army_template_name_edit* name_edit = nullptr;

	void on_create(sys::state& state) noexcept override {
		window_element_base::on_create(state);
		auto const bar_def = army_templates_row_bar_def(state);
		for(int32_t i = 0; i < army_templates_unit_rows; ++i) {
			int16_t const y = int16_t(136 + i * 32);
			auto bg = army_templates_make_bar<army_template_unit_bg>(state, bar_def, 30, y, 420, 28);
			bg->slot = i;
			add_child_to_front(std::move(bg));
			if(row_text_def) {
				auto name = make_element_by_type<army_template_unit_name>(state, row_text_def);
				name->slot = i;
				name->base_data.position = xy_pair{ 40, int16_t(y + 4) };
				name->base_data.size = xy_pair{ 300, 20 };
				add_child_to_front(std::move(name));
				auto count = make_element_by_type<army_template_unit_count>(state, row_text_def);
				count->slot = i;
				count->base_data.position = xy_pair{ 384, int16_t(y + 4) };
				count->base_data.size = xy_pair{ 32, 20 };
				add_child_to_front(std::move(count));
			}
			if(minus_def) {
				auto b = make_element_by_type<army_template_unit_change>(state, minus_def);
				b->slot = i;
				b->delta = -1;
				b->base_data.position = xy_pair{ 356, int16_t(y + 4) };
				add_child_to_front(std::move(b));
			}
			if(plus_def) {
				auto b = make_element_by_type<army_template_unit_change>(state, plus_def);
				b->slot = i;
				b->delta = 1;
				b->base_data.position = xy_pair{ 420, int16_t(y + 4) };
				add_child_to_front(std::move(b));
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
			return make_element_by_type<army_templates_title>(state, id);
		} else if(name == "name_label") {
			auto t = make_element_by_type<army_templates_key_text>(state, id);
			t->key = "vanilla_template_name";
			return t;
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
		} else if(name == "unit_prev" || name == "unit_next") {
			auto ptr = make_element_by_type<army_templates_page_button>(state, id);
			ptr->direction = name == "unit_prev" ? -1 : 1;
			return ptr;
		} else if(name == "unit_page") {
			return make_element_by_type<army_templates_page_text>(state, id);
		} else if(name == "delete_template") {
			return make_element_by_type<army_templates_delete_button>(state, id);
		} else if(name == "close") {
			return make_element_by_type<army_templates_close_button>(state, id);
		}
		return nullptr;
	}
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		return message_result::consumed; // taps on empty parts stay in the window
	}
	void show_current_name(sys::state& state) {
		if(name_edit)
			name_edit->show_name(state);
	}
};

inline void army_templates_refresh(sys::state& state) {
	if(state.ui_state.army_templates_window && state.ui_state.army_templates_window->is_visible())
		state.ui_state.army_templates_window->impl_on_update(state);
	if(state.ui_state.build_unit_window && state.ui_state.build_unit_window->is_visible())
		state.ui_state.build_unit_window->impl_on_update(state);
}

inline void open_army_template_editor(sys::state& state, int32_t index) {
	army_templates_load(state);
	if(index != army_template_draft_index && (index < 0 || index >= int32_t(state.ui_state.templates.size())))
		return;
	army_templates.editing_draft = index == army_template_draft_index;
	state.ui_state.current_template = army_templates.editing_draft ? -1 : index;
	army_templates.first_unit = 0;
	if(!state.ui_state.army_templates_window) {
		auto def = army_templates_top_def(state, "alice_army_template_edit_window");
		if(!def)
			return;
		auto window = make_element_by_type<army_template_edit_window>(state, def);
		state.ui_state.army_templates_window = window.get();
		state.ui_state.root->add_child_to_front(std::move(window));
	}
	auto* editor = static_cast<army_template_edit_window*>(state.ui_state.army_templates_window);
	editor->show_current_name(state);
	editor->set_visible(state, true);
	state.ui_state.root->move_child_to_front(editor);
	editor->impl_on_update(state);
	if(editor->name_edit) // ready to type the name
		state.ui_state.set_focus_target(state, editor->name_edit);
}

// ---------------------------------------------------------------------------------------------------------------------
// Build Army window, templates mode: the "Units Being Built" column (its own header bar and list background).
// First row (gold, while you are making one): the new template. Then the saved templates. One line at the bottom.

class template_build_panel;

class template_build_row : public template_vanilla_row {
public:
	int32_t slot = 0;
	template_build_panel* panel = nullptr;
	custom_flags_text* line1 = nullptr;
	custom_flags_text* line2 = nullptr;
	// -2: nothing, -1: the new template, else a saved template's index
	int32_t what(sys::state& state) const;
	bool row_active(sys::state& state) override {
		return what(state) != -2;
	}
	void on_update(sys::state& state) noexcept override {
		auto w = what(state);
		color = w == -1 ? sys::pack_color(255, 214, 120) : sys::pack_color(255, 255, 255);
		std::string a;
		std::string b;
		if(w == -1) {
			text::substitution_map m;
			text::add_to_substitution_map(m, text::variable_type::x, int64_t(army_template_draft_total()));
			a = text::resolve_string_substitution(state, "vanilla_template_new_row", m);
			if(army_template_draft.name[0])
				a = std::string(army_template_draft.name, strnlen(army_template_draft.name, sizeof(army_template_draft.name))) + "  (" + std::to_string(army_template_draft_total()) + ")";
			b = army_templates_units_text(state, army_template_draft.amounts);
		} else if(w >= 0) {
			auto const& t = state.ui_state.templates[size_t(w)];
			a = army_templates_name(t);
			b = army_templates_units_text(state, t.amounts);
			if(b.empty())
				b = text::produce_simple_string(state, "vanilla_template_empty");
		}
		if(line1)
			line1->set_text(state, a);
		if(line2)
			line2->set_text(state, b);
	}
	void button_action(sys::state& state) noexcept override;
	void button_right_action(sys::state& state) noexcept override;
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return what(state) != -2 ? tooltip_behavior::variable_tooltip : tooltip_behavior::no_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		text::add_line(state, contents, what(state) == -1 ? "vanilla_template_draft_tip" : "vanilla_template_row_tip");
	}
};

class template_build_header : public custom_flags_text {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::produce_simple_string(state, "vanilla_template_list") + "   " + std::to_string(state.ui_state.templates.size()));
	}
};

class template_build_footer : public simple_text_element_base { // dark text on the light list background
public:
	void on_update(sys::state& state) noexcept override {
		if(!army_template_build_status.empty()) {
			set_text(state, army_template_build_status);
		} else if(state.ui_state.templates.empty() && army_template_draft_total() == 0) {
			set_text(state, text::produce_simple_string(state, "vanilla_template_start_hint"));
		} else if(auto p = army_templates_gather_province(state); p) {
			text::substitution_map m;
			text::add_to_substitution_map(m, text::variable_type::x, p);
			set_text(state, text::resolve_string_substitution(state, "vanilla_template_gather_short", m));
		} else {
			set_text(state, "");
		}
	}
};

class template_build_page_button : public button_element_base {
public:
	template_build_panel* panel = nullptr;
	int32_t direction = 1;
	void on_update(sys::state& state) noexcept override;
	void button_action(sys::state& state) noexcept override;
};

class template_build_panel : public window_element_base {
public:
	dcon::gui_def_id header_def{};
	dcon::gui_def_id row_def{};
	dcon::gui_def_id dark_def{};
	dcon::gui_def_id prev_def{};
	dcon::gui_def_id next_def{};
	int32_t page = 0;
	int32_t rows = 1;
	int16_t header_height = 28;

	int32_t per_page() const {
		return std::max(1, rows - (army_template_draft_total() > 0 ? 1 : 0));
	}
	int32_t pages(sys::state& state) const {
		auto n = int32_t(state.ui_state.templates.size());
		return std::max(1, (n + per_page() - 1) / per_page());
	}
	int32_t what(sys::state& state, int32_t slot) const {
		bool const draft = army_template_draft_total() > 0;
		if(draft && slot == 0)
			return -1;
		auto i = std::min(page, pages(state) - 1) * per_page() + slot - (draft ? 1 : 0);
		return (i >= 0 && i < int32_t(state.ui_state.templates.size())) ? i : -2;
	}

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
		auto const bar_def = army_templates_row_bar_def(state);
		int16_t bar_h = bar_def ? state.ui_defs.gui[bar_def].size.y : int16_t(36);
		bar_h = int16_t(std::clamp(int32_t(bar_h), 34, 44));

		if(header_def) { // on the window's header bar
			auto ht = make_element_by_type<template_build_header>(state, header_def);
			ht->base_data.position = xy_pair{ 12, int16_t(std::max(0, (header_height - 24) / 2)) };
			ht->base_data.size = xy_pair{ int16_t(w - 24), 24 };
			add_child_to_front(std::move(ht));
		}
		int16_t const footer = 34;
		int16_t const top = int16_t(header_height + 8);
		rows = std::max(1, (h - top - footer) / (bar_h + 3));
		for(int32_t i = 0; i < rows; ++i) {
			int16_t const ry = int16_t(top + i * (bar_h + 3));
			auto row = army_templates_make_bar<template_build_row>(state, bar_def, 6, ry, int16_t(w - 12), bar_h);
			row->slot = i;
			row->panel = this;
			auto* r = row.get();
			add_child_to_front(std::move(row));
			if(row_def) {
				int16_t const half = int16_t(bar_h / 2);
				auto a = custom_flags_make_text(state, row_def, 16, int16_t(ry + std::max(0, half - 18)), int16_t(w - 32), 18);
				r->line1 = a.get();
				add_child_to_front(std::move(a));
				auto b = custom_flags_make_text(state, row_def, 16, int16_t(ry + half), int16_t(w - 32), 18);
				r->line2 = b.get();
				add_child_to_front(std::move(b));
			}
		}
		int16_t const fy = int16_t(h - footer + 6);
		if(prev_def) {
			auto b = make_element_by_type<template_build_page_button>(state, prev_def);
			b->panel = this;
			b->direction = -1;
			b->base_data.position = xy_pair{ 8, fy };
			add_child_to_front(std::move(b));
		}
		if(next_def) {
			auto b = make_element_by_type<template_build_page_button>(state, next_def);
			b->panel = this;
			b->direction = 1;
			b->base_data.position = xy_pair{ int16_t(w - 30), fy };
			add_child_to_front(std::move(b));
		}
		if(dark_def) {
			auto f = make_element_by_type<template_build_footer>(state, dark_def);
			f->base_data.position = xy_pair{ 32, fy };
			f->base_data.size = xy_pair{ int16_t(w - 64), 20 };
			add_child_to_front(std::move(f));
		}
	}
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		return message_result::unseen;
	}
};

inline int32_t template_build_row::what(sys::state& state) const {
	return panel ? panel->what(state, slot) : -2;
}
inline void template_build_row::button_action(sys::state& state) noexcept {
	auto w = what(state);
	if(w == -1) { // the new template: the last unit out
		army_template_draft_remove_last();
		army_template_build_status.clear();
	} else if(w >= 0) {
		army_template_build_status = army_templates_train(state, w);
	}
	if(panel)
		panel->impl_on_update(state);
}
inline void template_build_row::button_right_action(sys::state& state) noexcept {
	auto w = what(state);
	if(w == -1) { // the new template: its name and units (Delete there empties it)
		open_army_template_editor(state, army_template_draft_index);
	} else if(w >= 0) {
		open_army_template_editor(state, w);
	}
}

inline void template_build_page_button::on_update(sys::state& state) noexcept {
	if(!panel)
		return;
	auto const n = panel->pages(state);
	set_visible(state, n > 1);
	auto const p = std::min(panel->page, n - 1);
	disabled = direction < 0 ? p <= 0 : p >= n - 1;
}
inline void template_build_page_button::button_action(sys::state& state) noexcept {
	if(!panel)
		return;
	panel->page = std::clamp(std::min(panel->page, panel->pages(state) - 1) + direction, 0, panel->pages(state) - 1);
	panel->impl_on_update(state);
}

// beside Close: keeps the new template
class template_build_save_button : public button_element_base {
public:
	void on_reset_text(sys::state& state) noexcept override {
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
		auto name = army_template_draft.name[0] ? std::string(army_template_draft.name, strnlen(army_template_draft.name, sizeof(army_template_draft.name)))
			: text::produce_simple_string(state, "vanilla_template_default_name") + " " + std::to_string(state.ui_state.templates.size() + 1);
		std::memcpy(t.name, name.data(), std::min(name.size(), sizeof(t.name) - 1));
		std::memcpy(t.amounts, army_template_draft.amounts, sizeof(t.amounts));
		state.ui_state.templates.push_back(t);
		army_templates_save(state);
		army_template_draft_clear();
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
