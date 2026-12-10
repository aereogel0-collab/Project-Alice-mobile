#include "gui_politics_subwindows.hpp"
#include "dcon_generated_ids.hpp"
#include "gui_common_elements.hpp"
#include "gui_element_types.hpp"
#include "nations.hpp"
#include "system_state.hpp"
#include "text.hpp"
#include "gui_templates.hpp"
#include "gui_listbox_templates.hpp"
#include "gui_custom_release.hpp"

namespace ui {

class release_play_as_button : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		const dcon::national_identity_id niid = retrieve<dcon::national_identity_id>(state, parent);
		disabled = !command::can_release_and_play_as(state, state.local_player_nation, niid, state.local_player_id);
	}

	void button_action(sys::state& state) noexcept override {
		const dcon::national_identity_id niid = retrieve<dcon::national_identity_id>(state, parent);
		command::release_and_play_as(state, state.local_player_nation, niid);
		parent->set_visible(state, false);
	}
};

class release_agree_button : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		const dcon::national_identity_id niid = retrieve<dcon::national_identity_id>(state, parent);
		disabled = !command::can_make_vassal(state, state.local_player_nation, niid);
	}

	void button_action(sys::state& state) noexcept override {
		const dcon::national_identity_id niid = retrieve<dcon::national_identity_id>(state, parent);
		command::make_vassal(state, state.local_player_nation, niid);
		parent->set_visible(state, false); // Close parent window automatically
	}
};

class politics_release_nation_window_title : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::produce_simple_string(state, "politics_release_vassal"));
	}
};

class release_nation_description_text : public generic_multiline_text<dcon::national_identity_id> {
public:
	void on_create(sys::state& state) noexcept override {
		generic_multiline_text<dcon::national_identity_id>::on_create(state);
		black_text = false;
	}
	void populate_layout(sys::state& state, text::endless_layout& contents, dcon::national_identity_id id) noexcept override {
		int64_t province_count = 0;
		std::string provinces = "";
		state.world.national_identity_for_each_core(id, [&](dcon::core_id core) {
			auto province = state.world.core_get_province(core);
			if(state.world.province_get_nation_from_province_ownership(province) == state.local_player_nation && province_count++ < 5) {
				if(!provinces.empty()) {
					provinces += ", ";
				}
				provinces += text::produce_simple_string(state, state.world.province_get_name(province));
			}
		});
		auto box = text::open_layout_box(contents);
		text::substitution_map sub;
		text::add_to_substitution_map(sub, text::variable_type::tag, id);
		text::add_to_substitution_map(sub, text::variable_type::num, province_count);
		text::add_to_substitution_map(sub, text::variable_type::provinces, std::string_view(provinces));
		text::localised_format_box(state, contents, box, std::string_view("politics_release_vassal_desc"), sub);
		if(province_count > 5) {
			text::add_to_layout_box(state, contents, box, std::string(" and others."), text::text_color::black);
		} else {
			text::add_to_layout_box(state, contents, box, std::string("."), text::text_color::black);
		}
		text::close_layout_box(contents, box);
	}
};

class release_nation_button : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		const dcon::national_identity_id niid = retrieve<dcon::national_identity_id>(state, parent);
		disabled = !nations::can_release_as_vassal(state, state.local_player_nation, niid);
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		if(state.world.nation_get_is_at_war(state.local_player_nation)) {
			auto box = text::open_layout_box(contents, 0);
			text::add_to_layout_box(state, contents, box, std::string_view{ "You cannot release nations while at war." }, text::text_color::red);
			text::close_layout_box(contents, box);
		}
	}
	void button_action(sys::state& state) noexcept override {
		const dcon::national_identity_id niid = retrieve<dcon::national_identity_id>(state, parent);
		send(state, parent, release_emplace_wrapper{ state.world.national_identity_get_nation_from_identity_holder(niid) });
	}
};

class national_identity_vassal_type_text : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto content = retrieve<dcon::nation_id>(state, parent);
		if(state.world.nation_get_is_substate(content))
			set_text(state, text::produce_simple_string(state, "substate"));
		else
			set_text(state, text::produce_simple_string(state, "satellite"));
	}
};

// The last row of the list (an empty identity) is "Custom releasable": a satellite made from provinces the player
// taps on the map, with a name, colour, party and flag of their choice (gui_custom_release.hpp).
inline bool is_custom_release_row(sys::state& state, element_base* parent) {
	return !retrieve<dcon::national_identity_id>(state, parent);
}
// rows above it: the player's own custom satellites, which can be renamed, recoloured and given another flag
inline bool is_custom_edit_row(sys::state& state, element_base* parent) {
	auto id = retrieve<dcon::national_identity_id>(state, parent);
	return id && nations::custom::is_custom(state, id);
}

class release_option_name : public generic_name_text<dcon::national_identity_id> {
public:
	void on_update(sys::state& state) noexcept override {
		if(is_custom_release_row(state, parent))
			set_text(state, text::produce_simple_string(state, "vanilla_custom_title"));
		else
			generic_name_text<dcon::national_identity_id>::on_update(state);
	}
};

// the custom row shows a plain white flag with the pattern outline of a tricolour
class release_option_flag : public flag_button {
	GLuint custom_texture = 0;
public:
	~release_option_flag() {
		if(custom_texture)
			glDeleteTextures(1, &custom_texture);
	}
	void on_update(sys::state& state) noexcept override {
		if(is_custom_release_row(state, parent)) {
			if(!custom_texture) {
				sys::custom_nation_design d;
				d.flag_colors[0] = nations::custom::rgb(225, 225, 225);
				d.flag_colors[1] = nations::custom::rgb(245, 245, 245);
				d.flag_colors[2] = nations::custom::rgb(225, 225, 225);
				auto pixels = nations::custom::paint_flag(d);
				custom_texture = ogl::make_gl_texture(pixels.data(), uint32_t(nations::custom::flag_width), uint32_t(nations::custom::flag_height), 4);
				if(custom_texture)
					ogl::set_gltex_parameters(custom_texture, GL_TEXTURE_2D, GL_LINEAR_MIPMAP_NEAREST, GL_CLAMP_TO_EDGE);
			}
			flag_texture_handle = custom_texture;
		} else {
			flag_button::on_update(state);
		}
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return is_custom_release_row(state, parent) ? tooltip_behavior::no_tooltip : flag_button::has_tooltip(state);
	}
	void button_action(sys::state& state) noexcept override {
		if(!is_custom_release_row(state, parent))
			flag_button::button_action(state);
	}
};

class release_option_type : public national_identity_vassal_type_text {
public:
	void on_update(sys::state& state) noexcept override {
		if(is_custom_release_row(state, parent))
			set_text(state, text::produce_simple_string(state, "satellite"));
		else
			national_identity_vassal_type_text::on_update(state);
	}
};

class release_option_description : public release_nation_description_text {
public:
	void populate_layout(sys::state& state, text::endless_layout& contents, dcon::national_identity_id id) noexcept override {
		if(!id || nations::custom::is_custom(state, id)) {
			auto box = text::open_layout_box(contents);
			text::add_to_layout_box(state, contents, box, text::produce_simple_string(state, id ? "vanilla_custom_edit_desc" : "vanilla_custom_row_desc"));
			text::close_layout_box(contents, box);
		} else {
			release_nation_description_text::populate_layout(state, contents, id);
		}
	}
};

class release_option_button : public release_nation_button {
	bool showing_edit = false;
public:
	void on_update(sys::state& state) noexcept override {
		// the same row element shows other entries as the list scrolls: "Edit" only on satellite rows
		bool const edit_row = is_custom_edit_row(state, parent);
		if(edit_row != showing_edit) {
			showing_edit = edit_row;
			if(edit_row)
				set_button_text(state, text::produce_simple_string(state, "vanilla_custom_edit"));
			else
				set_button_text(state, base_data.data.button.txt ? text::produce_simple_string(state, base_data.data.button.txt) : std::string{});
		}
		if(edit_row) {
			disabled = false;
		} else if(is_custom_release_row(state, parent)) {
			disabled = state.world.nation_get_is_at_war(state.local_player_nation) || !nations::custom::free_identity(state)
				|| state.world.nation_get_owned_province_count(state.local_player_nation) < 2;
		} else {
			release_nation_button::on_update(state);
		}
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		if(is_custom_edit_row(state, parent)) {
			auto box = text::open_layout_box(contents, 0);
			text::add_to_layout_box(state, contents, box, text::produce_simple_string(state, "vanilla_custom_edit_desc"));
			text::close_layout_box(contents, box);
		} else if(is_custom_release_row(state, parent)) {
			auto box = text::open_layout_box(contents, 0);
			if(state.world.nation_get_is_at_war(state.local_player_nation))
				text::add_to_layout_box(state, contents, box, text::produce_simple_string(state, "vanilla_custom_err_war"), text::text_color::red);
			else if(!nations::custom::free_identity(state))
				text::add_to_layout_box(state, contents, box, text::produce_simple_string(state, "vanilla_custom_err_slots"), text::text_color::red);
			else if(state.world.nation_get_owned_province_count(state.local_player_nation) < 2)
				text::add_to_layout_box(state, contents, box, text::produce_simple_string(state, "vanilla_custom_err_provinces"), text::text_color::red);
			else
				text::add_to_layout_box(state, contents, box, text::produce_simple_string(state, "vanilla_custom_hint"));
			text::close_layout_box(contents, box);
		} else {
			release_nation_button::update_tooltip(state, x, y, contents);
		}
	}
	void button_action(sys::state& state) noexcept override {
		if(is_custom_edit_row(state, parent))
			start_custom_edit(state, retrieve<dcon::national_identity_id>(state, parent));
		else if(is_custom_release_row(state, parent))
			start_custom_release(state);
		else
			release_nation_button::button_action(state);
	}
};

class release_nation_option : public listbox_row_element_base<dcon::national_identity_id> {
public:
	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override {
		if(name == "name") {
			return make_element_by_type<release_option_name>(state, id);
		} else if(name == "country_flag") {
			return make_element_by_type<release_option_flag>(state, id);
		} else if(name == "type") {
			return make_element_by_type<release_option_type>(state, id);
		} else if(name == "desc") {
			return make_element_by_type<release_option_description>(state, id);
		} else if(name == "country_release_vassal") {
			auto ptr = make_element_by_type<release_option_button>(state, id);
			return ptr;
		} else {
			return nullptr;
		}
	}
};

class release_nation_listbox : public listbox_element_base<release_nation_option, dcon::national_identity_id> {
protected:
	std::string_view get_row_element_name() override {
		return "vassal_nation";
	}

public:
	void on_update(sys::state& state) noexcept override {
		row_contents.clear();
		// like vanilla: list every releasable nation even while at war (the release button is greyed out then)
		auto n = state.local_player_nation;
		state.world.for_each_national_identity([&](dcon::national_identity_id ident) {
			auto holder = state.world.national_identity_get_nation_from_identity_holder(ident);
			if(state.world.national_identity_get_is_not_releasable(ident) || state.world.nation_get_owned_province_count(holder) != 0)
				return;
			bool owns_a_core = false;
			bool not_on_capital = true;
			state.world.national_identity_for_each_core(ident, [&](dcon::core_id core) {
				auto province = state.world.core_get_province(core);
				owns_a_core |= state.world.province_get_nation_from_province_ownership(province) == n;
				not_on_capital &= state.world.nation_get_capital(n) != province;
			});
			if(owns_a_core && not_on_capital)
				row_contents.push_back(ident);
		});
		std::sort(row_contents.begin(), row_contents.end(), [&](dcon::national_identity_id a, dcon::national_identity_id b) {
			auto av = text::produce_simple_string(state, state.world.national_identity_get_name(a));
			auto bv = text::produce_simple_string(state, state.world.national_identity_get_name(b));
			if(av != bv)
				return av > bv;
			else
				return a.index() < b.index();
		});
		// the player's own custom satellites (to edit), then "Custom releasable", always last
		for(auto id : state.world.in_national_identity) {
			if(nations::custom::is_editable_by(state, state.local_player_nation, id.id))
				row_contents.push_back(id.id);
		}
		row_contents.push_back(dcon::national_identity_id{});
		update(state);
	}
};

void release_nation_window::on_create(sys::state& state) noexcept {
	window_element_base::on_create(state);
	set_visible(state, false);
}
std::unique_ptr<element_base> release_nation_window::make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept {
	if(name == "nations") {
		return make_element_by_type<release_nation_listbox>(state, id);
	} else {
		return nullptr;
	}
}

// NOTE FOR OTHERS - THIS CODE IS NOT INTERCHANGEABLE WITH ITS SIMIARLY NAMED VERSION ABOVE DO NOT REMOVE THIS
class release_nation_window_description_text : public generic_multiline_text<dcon::national_identity_id> {
protected:
	void populate_layout(sys::state& state, text::endless_layout& contents, dcon::national_identity_id id) noexcept override {
		int64_t province_count = 0;
		std::string provinces = "";
		state.world.national_identity_for_each_core(id, [&](dcon::core_id core) {
			auto province = state.world.core_get_province(core);
			if(state.world.province_get_nation_from_province_ownership(province) == state.local_player_nation && province_count++ < 5) {
				if(!provinces.empty()) {
					provinces += ", ";
				}
				provinces += text::produce_simple_string(state, state.world.province_get_name(province));
			}
		});
		auto box = text::open_layout_box(contents);
		text::substitution_map sub;
		text::add_to_substitution_map(sub, text::variable_type::tag, id);
		text::add_to_substitution_map(sub, text::variable_type::num, province_count);
		text::add_to_substitution_map(sub, text::variable_type::provinces, std::string_view(provinces));
		text::localised_format_box(state, contents, box, std::string_view("politics_release_vassal_desc"), sub);
		if(province_count > 5) {
			text::add_to_layout_box(state, contents, box, std::string(" and others."));
		} else {
			text::add_to_layout_box(state, contents, box, std::string("."));
		}
		text::close_layout_box(contents, box);
		for(auto& txt : contents.base_layout.contents) {
			if(txt.color == text::text_color::black)
				txt.color = text::text_color::white;
		}
	}

public:
	void on_create(sys::state& state) noexcept override {
		generic_multiline_text<dcon::national_identity_id>::on_create(state);
		black_text = false; // Nudge force to white text
	}
};

class politics_release_nation_window : public window_element_base {
public:
	void on_create(sys::state& state) noexcept override {
		window_element_base::on_create(state);
		set_visible(state, false);
		base_data.position.x = base_data.position.y = 0;
	}

	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override {
		if(name == "background") {
			auto ptr = make_element_by_type<draggable_target>(state, id);
			ptr->base_data.size = base_data.size; // Nudge
			return ptr;
		} else if(name == "default_popup_banner")
			return make_element_by_type<image_element_base>(state, id); // Not used in Vic2?
		else if(name == "title")
			return make_element_by_type<politics_release_nation_window_title>(state, id);
		else if(name == "description")
			return make_element_by_type<release_nation_window_description_text>(state, id);
		else if(name == "agreebutton")
			return make_element_by_type<release_agree_button>(state, id);
		else if(name == "declinebutton")
			return make_element_by_type<generic_close_button>(state, id);
		else if(name == "playasbutton")
			return make_element_by_type<release_play_as_button>(state, id);
		else
			return nullptr;
	}

	message_result get(sys::state& state, Cyto::Any& payload) noexcept override {
		if(payload.holds_type<dcon::national_identity_id>()) {
			Cyto::Any n_payload = release_query_wrapper{};
			parent->impl_get(state, n_payload);
			auto content = state.world.nation_get_identity_from_identity_holder(any_cast<dcon::nation_id>(n_payload));
			payload.emplace<dcon::national_identity_id>(content);
			return message_result::consumed;
		} else if(payload.holds_type<dcon::nation_id>()) {
			Cyto::Any n_payload = release_query_wrapper{};
			parent->impl_get(state, n_payload);
			auto content = any_cast<release_query_wrapper>(n_payload).content;
			payload.emplace<dcon::nation_id>(content);
			return message_result::consumed;
		}
		return message_result::unseen;
	}
};

std::unique_ptr<element_base> make_release_nation_window(sys::state& state, std::string_view name) {
	return make_element_by_type<politics_release_nation_window>(state, name);
}

} // namespace ui
