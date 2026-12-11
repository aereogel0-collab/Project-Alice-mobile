#pragma once

#include "color.hpp"
#include "commands.hpp"
#include "culture.hpp"
#include "dcon_generated.hpp"
#include "gui_common_elements.hpp"
#include "gui_element_types.hpp"
#include "nations.hpp"
#include "system_state.hpp"
#include "text.hpp"
#include "national_budget.hpp"
#include "economy_government.hpp"
#include "economy_stats.hpp"

namespace dcon {
class pop_satisfaction_wrapper_id {
public:
	using value_base_t = uint8_t;
	value_base_t value = 0;
	pop_satisfaction_wrapper_id() { }
	pop_satisfaction_wrapper_id(uint8_t v) : value(v) { }
	value_base_t index() {
		return value;
	}
};
class pop_satisfaction_wrapper_fat {
	inline static dcon::text_key names[5] = {};

public:
	uint8_t value = 0;
	void set_name(dcon::text_key text) noexcept {
		names[value] = text;
	}
	dcon::text_key get_name() noexcept {
		switch(value) {
		case 0: // No needs fulfilled
		case 1: // Some life needs
		case 2: // All life needs, some everyday
		case 3: // All everyday, some luxury
		case 4: // All luxury
			return names[value];
		default:
			return dcon::text_key{ 0 };
		}
	}
};
inline pop_satisfaction_wrapper_fat fatten(data_container const& c, pop_satisfaction_wrapper_id id) noexcept {
	return pop_satisfaction_wrapper_fat{id.value};
}
} // namespace dcon
namespace ogl {
template<>
inline uint32_t get_ui_color(sys::state& state, dcon::pop_satisfaction_wrapper_id id) {
	switch(id.value) {
	case 0: // red
		return sys::pack_color(1.0f, 0.1f, 0.1f);
	case 1: // yellow
		return sys::pack_color(1.0f, 1.0f, 0.1f);
	case 2: // green
		return sys::pack_color(0.1f, 1.0f, 0.1f);
	case 3: // blue
		return sys::pack_color(0.1f, 0.1f, 1.0f);
	case 4: // light blue
		return sys::pack_color(0.1f, 1.0f, 1.0f);
	}
	return 0;
}
} // namespace ogl

namespace ui {

namespace vbudget {
inline economy::national_budget::budget_spending_details details(sys::state& state) {
	// many labels read this every update: recompute only when the day or a budget setting changes
	static sys::date cached_date{};
	static dcon::nation_id cached_nation{};
	static std::array<int8_t, 16> cached_settings{};
	static economy::national_budget::budget_spending_details cached{};
	static bool valid = false;
	auto n = state.local_player_nation;
	std::array<int8_t, 16> settings{
		state.world.nation_get_education_spending(n), state.world.nation_get_military_spending(n),
		state.world.nation_get_administrative_spending(n), state.world.nation_get_social_spending(n),
		state.world.nation_get_land_spending(n), state.world.nation_get_naval_spending(n),
		state.world.nation_get_construction_spending(n), state.world.nation_get_stockpile_spending(n),
		state.world.nation_get_poor_tax(n), state.world.nation_get_middle_tax(n), state.world.nation_get_rich_tax(n),
		state.world.nation_get_tariffs_import(n), state.world.nation_get_tariffs_export(n),
		state.world.nation_get_domestic_investment_spending(n), state.world.nation_get_overseas_spending(n),
		state.world.nation_get_subsidies_spending(n) };
	if(!valid || cached_date != state.current_date || cached_nation != n || cached_settings != settings) {
		cached = economy::national_budget::estimate_budget_detailed(state, n, economy::estimate_next_budget(state, n));
		cached_date = state.current_date;
		cached_nation = n;
		cached_settings = settings;
		valid = true;
	}
	return cached;
}
} // namespace vbudget


class nation_gold_income_text : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::format_money(economy::estimate_gold_income(state, state.local_player_nation)));
	}
};

class nation_loan_spending_text : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::format_money(economy::interest_payment(state, state.local_player_nation)));
	}
};

class nation_diplomatic_balance_text : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::format_money(economy::estimate_diplomatic_balance(state, state.local_player_nation)));
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto n = retrieve<dcon::nation_id>(state, parent);

		float w_subsidies_amount =
			economy::estimate_war_subsidies_income(state, n) - economy::estimate_war_subsidies_spending(state, n);
		float reparations_amount = economy::estimate_reparations_income(state, n) - economy::estimate_reparations_spending(state, n);

		if(w_subsidies_amount > 0.0f) {
			text::substitution_map m;
			text::add_to_substitution_map(m, text::variable_type::val, text::fp_one_place{ w_subsidies_amount });
			auto box = text::open_layout_box(contents, 0);
			text::localised_format_box(state, contents, box, "warsubsidies_income", m);
			text::close_layout_box(contents, box);
		} else if(w_subsidies_amount < 0.0f) {
			text::substitution_map m;
			text::add_to_substitution_map(m, text::variable_type::val, text::fp_one_place{ w_subsidies_amount });
			auto box = text::open_layout_box(contents, 0);
			text::localised_format_box(state, contents, box, "warsubsidies_expense", m);
			text::close_layout_box(contents, box);
		}

		if(reparations_amount > 0.0f) {
			text::substitution_map m;
			text::add_to_substitution_map(m, text::variable_type::val, text::fp_one_place{ w_subsidies_amount });
			auto box = text::open_layout_box(contents, 0);
			text::localised_format_box(state, contents, box, "warindemnities_income", m);
			text::close_layout_box(contents, box);
		} else if(reparations_amount < 0.0f) {
			text::substitution_map m;
			text::add_to_substitution_map(m, text::variable_type::val, text::fp_one_place{ w_subsidies_amount });
			auto box = text::open_layout_box(contents, 0);
			text::localised_format_box(state, contents, box, "warindemnities_expense", m);
			text::close_layout_box(contents, box);
		}
	}
};

class nation_subsidy_spending_text : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::format_money(vbudget::details(state).subsidy.actual_spending));
	}
};

class nation_administrative_efficiency_text : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::format_percentage(state.world.nation_get_administrative_efficiency(state.local_player_nation)));
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto n = state.local_player_nation;

		{
			text::substitution_map m;
			text::add_to_substitution_map(m, text::variable_type::val,
					text::fp_percentage{ 1.0f + state.world.nation_get_modifier_values(n, sys::national_mod_offsets::administrative_efficiency_modifier) });
			auto box = text::open_layout_box(contents, 0);
			text::localised_format_box(state, contents, box, "admin_explain_1", m);
			text::close_layout_box(contents, box);
		}
		active_modifiers_description(state, contents, n, 15, sys::national_mod_offsets::administrative_efficiency_modifier,
				false);
		{
			auto non_colonial = state.world.nation_get_non_colonial_population(n);
			auto total = non_colonial > 0.0f ? state.world.nation_get_non_colonial_bureaucrats(n) / non_colonial : 0.0f;

			text::substitution_map m;
			text::add_to_substitution_map(m, text::variable_type::val, text::fp_percentage{ total });
			auto box = text::open_layout_box(contents, 0);
			text::localised_format_box(state, contents, box, "admin_explain_2", m);
			text::close_layout_box(contents, box);
		}
		{
			float issue_sum = 0.0f;
			for(auto i : state.culture_definitions.social_issues) {
				issue_sum = issue_sum + state.world.issue_option_get_administrative_multiplier(state.world.nation_get_issues(n, i));
			}
			auto from_issues = issue_sum * state.defines.bureaucracy_percentage_increment;

			text::substitution_map m;
			text::add_to_substitution_map(m, text::variable_type::val, text::fp_percentage{ (from_issues + state.defines.max_bureaucracy_percentage) });
			text::add_to_substitution_map(m, text::variable_type::x, text::fp_percentage{ state.defines.max_bureaucracy_percentage });
			text::add_to_substitution_map(m, text::variable_type::y, text::fp_percentage{ from_issues });
			auto box = text::open_layout_box(contents, 0);
			text::localised_format_box(state, contents, box, "admin_explain_3", m);
			text::close_layout_box(contents, box);
		}
	}
};

template<culture::pop_strata Strata>
class satisfaction_graph : public line_graph {
public:
	satisfaction_graph() : line_graph(32) { }

	void on_create(sys::state& state) noexcept override {
		base_data.position.x -= 25;
		base_data.size.x *= 2;
		base_data.size.y *= 2;

		is_coloured = true;
	}

	void on_update(sys::state& state) noexcept override {
		if(parent == nullptr)
			return;

		float min = 0.f;

		float max = 0.f;
		for(auto prov : state.world.nation_get_province_ownership(state.local_player_nation)) {

			for(auto pop_loc : prov.get_province().get_pop_location()) {
				auto pop_id = pop_loc.get_pop();
				auto pop_strata = state.world.pop_type_get_strata(state.world.pop_get_poptype(pop_id));
				auto pop_size = pop_strata == uint8_t(Strata) ? state.world.pop_get_size(pop_id) : 0.f;

				max += pop_size;
			}
		}

		std::vector<float> datapoints(count);

		float integral = 0.f;
		float total_area = 0.f;

		for(uint32_t i = 0; i < count; ++i) {
			float cutoff = (float)i / count + 0.01f;
			float value = 0.f;

			for(auto prov : state.world.nation_get_province_ownership(state.local_player_nation)) {

				for(auto pop_loc : prov.get_province().get_pop_location()) {
					auto pop_id = pop_loc.get_pop();
					auto pop_strata = state.world.pop_type_get_strata(state.world.pop_get_poptype(pop_id));
					auto pop_size = pop_strata == uint8_t(Strata) ? state.world.pop_get_size(pop_id) : 0.f;

					float total =
						pop_demographics::get_luxury_needs(state, pop_id)
						+ pop_demographics::get_everyday_needs(state, pop_id)
						+ pop_demographics::get_life_needs(state, pop_id);

					if(total / 3.f >= cutoff)
						value += pop_size;

					integral += total / 3.f * pop_size;
					total_area += pop_size;
				}
			}

			datapoints[i] = value;
		}

		float area_ratio = integral / (total_area + 0.0001f);
		if(state.user_settings.color_blind_mode == sys::color_blind_mode::achroma) {
			r = 0.f;
			g = 0.f;
			b = 0.f;
		} else {
			r = 1.f - area_ratio * 0.5f;
			g = std::sqrt(area_ratio);
			b = std::sqrt(area_ratio) * 0.8f;
		}
		set_data_points(state, datapoints, min, max);
	}
};

template<culture::pop_strata Strata>
class pop_satisfaction_piechart : public piechart<dcon::pop_satisfaction_wrapper_id> {
protected:
	void on_update(sys::state& state) noexcept override {
		distribution.clear();

		if(parent == nullptr)
			return;

		auto total = 0.f;
		std::array<float, 5> sat_pool = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
		for(auto prov : state.world.nation_get_province_ownership(state.local_player_nation)) {

			for(auto pop_loc : prov.get_province().get_pop_location()) {
				auto pop_id = pop_loc.get_pop();
				auto pop_strata = state.world.pop_type_get_strata(state.world.pop_get_poptype(pop_id));
				auto pop_size = pop_strata == uint8_t(Strata) ? state.world.pop_get_size(pop_id) : 0.f;
					// All luxury needs
					// OR All everyday needs
					// OR All life needs
					// OR Some life needs
					// OR No needs fulfilled...
				sat_pool[(pop_demographics::get_luxury_needs(state, pop_id) > 0.95f)             ? 4
								 : (pop_demographics::get_everyday_needs(state, pop_id) > 0.95f) ? 3
								 : (pop_demographics::get_life_needs(state, pop_id) > 0.95f)     ? 2
								 : (pop_demographics::get_life_needs(state, pop_id) > 0.01f)     ? 1
								 : 0] += pop_size;
			}
		}

		for(uint8_t i = 0; i < 5; i++)
			distribution.emplace_back(dcon::pop_satisfaction_wrapper_id(i), sat_pool[i]);

		update_chart(state);
	}

public:
	void on_create(sys::state& state) noexcept override {
		// Fill-in static information...
		static bool has_run = false;
		if(!has_run) {
			dcon::fatten(state.world, dcon::pop_satisfaction_wrapper_id{0})
					.set_name(text::find_or_add_key(state, "BUDGET_STRATA_NO_NEED", false));
			dcon::fatten(state.world, dcon::pop_satisfaction_wrapper_id{1})
					.set_name(text::find_or_add_key(state, "BUDGET_STRATA_NEED", false));
			dcon::fatten(state.world, dcon::pop_satisfaction_wrapper_id{2})
					.set_name(text::find_or_add_key(state, "BUDGET_STRATA_NEED", false));
			dcon::fatten(state.world, dcon::pop_satisfaction_wrapper_id{3})
					.set_name(text::find_or_add_key(state, "BUDGET_STRATA_NEED", false));
			dcon::fatten(state.world, dcon::pop_satisfaction_wrapper_id{4})
					.set_name(text::find_or_add_key(state, "BUDGET_STRATA_NEED", false));
			has_run = true;
		}
		piechart::on_create(state);
	}

	void populate_tooltip(sys::state& state, dcon::pop_satisfaction_wrapper_id psw, float percentage,
			text::columnar_layout& contents) noexcept override {
		static const std::string needs_types[5] = {"no_need", "some_life_needs", "life_needs", "everyday_needs", "luxury_needs"};
		auto fat_psw = dcon::fatten(state.world, psw);
		auto box = text::open_layout_box(contents, 0);
		auto sub = text::substitution_map{};
		auto needs_type = text::produce_simple_string(state, needs_types[psw.value]);
		text::add_to_substitution_map(sub, text::variable_type::val, text::fp_one_place{percentage * 100.f});
		text::add_to_substitution_map(sub, text::variable_type::type, std::string_view(needs_type));
		text::add_to_layout_box(state, contents, box, fat_psw.get_name(), sub);
		text::close_layout_box(contents, box);
	}
};

enum class budget_slider_target : uint8_t {
	poor_tax,
	middle_tax,
	rich_tax,
	army_stock,
	navy_stock,
	construction_stock,
	education,
	admin,
	social,
	military,
	tariffs,
	domestic_investment,
	raw,
	//
	overseas,
	stockpile_filling,
	diplomatic_interest,
	interest,
	subsidies,
	gold_income,
	tariffs_export,
	//
	target_count
};

enum class slider_scaling : uint8_t {
	linear,
	quadratic
};

enum class slider_update_type : uint8_t {
	autoscalerupdate, manual
};

struct budget_slider_signal {
	budget_slider_target target = budget_slider_target::poor_tax;
	float amount = 0.f;
};

template<budget_slider_target SliderTarget, slider_scaling SliderDisplayScaling, slider_update_type SliderUpdateType>
class budget_slider : public scrollbar {
public:

	void on_create(sys::state& state) noexcept final {
		if(base_data.get_element_type() == element_type::scrollbar) {
			auto step = base_data.data.scrollbar.get_step_size();
			settings.scaling_factor = 1;
			switch(step) {
			case step_size::twenty_five:
				break;
			case step_size::two:
				break;
			case step_size::one:
				break;
			case step_size::one_tenth:
				settings.scaling_factor = 10;
				break;
			case step_size::one_hundredth:
				settings.scaling_factor = 100;
				break;
			case step_size::one_thousandth:
				settings.scaling_factor = 1000;
				break;
			}
			settings.lower_value = 0;
			settings.upper_value = base_data.data.scrollbar.max_value * settings.scaling_factor;
			settings.lower_limit = 0;
			settings.upper_limit = settings.upper_value;

			settings.vertical = !base_data.data.scrollbar.is_horizontal();
			stored_value = settings.lower_value;

			auto first_child = base_data.data.scrollbar.first_child;
			auto num_children = base_data.data.scrollbar.num_children;

			if(num_children >= 6) {
				auto child_tag = dcon::gui_def_id(dcon::gui_def_id::value_base_t(5 + first_child.index()));
				auto ch_res = make_element_by_type<image_element_base>(state, child_tag);
				right_limit = ch_res.get();
				right_limit->set_visible(state, false);
				add_child_to_back(std::move(ch_res));
			}
			if(num_children >= 5) {
				auto child_tag = dcon::gui_def_id(dcon::gui_def_id::value_base_t(4 + first_child.index()));
				auto ch_res = make_element_by_type<image_element_base>(state, child_tag);
				left_limit = ch_res.get();
				left_limit->set_visible(state, false);
				add_child_to_back(std::move(ch_res));
			}

			if(num_children >= 4) {
				{
					auto child_tag = dcon::gui_def_id(dcon::gui_def_id::value_base_t(2 + first_child.index()));
					auto ch_res = make_element_by_type<scrollbar_slider>(state, child_tag);
					slider = ch_res.get();
					add_child_to_back(std::move(ch_res));
				}
				{
					auto child_tag = dcon::gui_def_id(dcon::gui_def_id::value_base_t(0 + first_child.index()));
					auto ch_res = make_element_by_type<scrollbar_left>(state, child_tag);
					left = ch_res.get();
					add_child_to_back(std::move(ch_res));

					settings.buttons_size = settings.vertical ? left->base_data.size.y : left->base_data.size.x;
					if(step_size::twenty_five == step)
						left->step_size = 25;
					else if(step_size::two == step)
						left->step_size = 2;
					else
						left->step_size = 1;
				}
				{
					auto child_tag = dcon::gui_def_id(dcon::gui_def_id::value_base_t(1 + first_child.index()));
					auto ch_res = make_element_by_type<scrollbar_right>(state, child_tag);
					//ui::element_base* test = ch_res.get();
					right = ch_res.get();
					add_child_to_back(std::move(ch_res));

					if(step_size::twenty_five == step)
						right->step_size = 25;
					else if(step_size::two == step)
						right->step_size = 2;
					else
						right->step_size = 1;
				}
				{
					auto child_tag = dcon::gui_def_id(dcon::gui_def_id::value_base_t(3 + first_child.index()));
					auto ch_res = make_element_by_type<scrollbar_track>(state, child_tag);
					track = ch_res.get();
					add_child_to_back(std::move(ch_res));

					settings.track_size = settings.vertical ? track->base_data.size.y : track->base_data.size.x;
				}
				left->base_data.position.x = 0;
				left->base_data.position.y = 0;
				if(settings.vertical) {
					track->base_data.position.y = int16_t(settings.buttons_size);
					slider->base_data.position.y = int16_t(settings.buttons_size);
					right->base_data.position.y = int16_t(settings.track_size + settings.buttons_size);
					// track->base_data.position.x = 0;
					slider->base_data.position.x = 0;
					right->base_data.position.x = 0;
				} else {
					track->base_data.position.x = int16_t(settings.buttons_size);
					slider->base_data.position.x = int16_t(settings.buttons_size);
					right->base_data.position.x = int16_t(settings.track_size + settings.buttons_size);
					// track->base_data.position.y = 0;
					slider->base_data.position.y = 0;
					right->base_data.position.y = 0;
				}
			}
		}
	}
	void on_value_change(sys::state& state, int32_t v) noexcept final {
		if(parent) {
			float amount = float(v) / 100.0f;

			if constexpr(SliderUpdateType == slider_update_type::manual) {
				send(state, parent, budget_slider_signal{ SliderTarget, 1.f });
			} else {
				switch(SliderDisplayScaling) {
				case ui::slider_scaling::linear:
					break;
				case ui::slider_scaling::quadratic:
					amount = amount * amount;
					break;
				default:
					break;
				}
				send(state, parent, budget_slider_signal{ SliderTarget, amount });
			}
		}
		if(state.ui_state.drag_target != slider)
			commit_changes(state);
	}

	void on_update(sys::state& state) noexcept final {
		switch(SliderTarget) {
		case budget_slider_target::poor_tax: {
			auto min_tax =
					int32_t(100.0f * state.world.nation_get_modifier_values(state.local_player_nation, sys::national_mod_offsets::min_tax));
			auto max_tax =
					int32_t(100.0f * state.world.nation_get_modifier_values(state.local_player_nation, sys::national_mod_offsets::max_tax));
			if(max_tax <= 0)
				max_tax = 100;
			max_tax = std::max(min_tax, max_tax);

			mutable_scrollbar_settings new_settings;
			new_settings.lower_value = 0;
			new_settings.upper_value = 100;
			new_settings.using_limits = true;
			new_settings.lower_limit = std::clamp(min_tax, 0, 100);
			new_settings.upper_limit = std::clamp(max_tax, 0, 100);
			change_settings(state, new_settings);
		} break;
		case budget_slider_target::middle_tax: {
			auto min_tax =
					int32_t(100.0f * state.world.nation_get_modifier_values(state.local_player_nation, sys::national_mod_offsets::min_tax));
			auto max_tax =
					int32_t(100.0f * state.world.nation_get_modifier_values(state.local_player_nation, sys::national_mod_offsets::max_tax));
			if(max_tax <= 0)
				max_tax = 100;
			max_tax = std::max(min_tax, max_tax);

			mutable_scrollbar_settings new_settings;
			new_settings.lower_value = 0;
			new_settings.upper_value = 100;
			new_settings.using_limits = true;
			new_settings.lower_limit = std::clamp(min_tax, 0, 100);
			new_settings.upper_limit = std::clamp(max_tax, 0, 100);
			change_settings(state, new_settings);
		} break;
		case budget_slider_target::rich_tax: {
			auto min_tax =
					int32_t(100.0f * state.world.nation_get_modifier_values(state.local_player_nation, sys::national_mod_offsets::min_tax));
			auto max_tax =
					int32_t(100.0f * state.world.nation_get_modifier_values(state.local_player_nation, sys::national_mod_offsets::max_tax));
			if(max_tax <= 0)
				max_tax = 100;
			max_tax = std::max(min_tax, max_tax);

			mutable_scrollbar_settings new_settings;
			new_settings.lower_value = 0;
			new_settings.upper_value = 100;
			new_settings.using_limits = true;
			new_settings.lower_limit = std::clamp(min_tax, 0, 100);
			new_settings.upper_limit = std::clamp(max_tax, 0, 100);
			change_settings(state, new_settings);
		} break;
		case budget_slider_target::social: {
			auto min_spend = int32_t(100.0f * state.world.nation_get_modifier_values(state.local_player_nation,
																						sys::national_mod_offsets::min_social_spending));
			auto max_spend = int32_t(100.0f * state.world.nation_get_modifier_values(state.local_player_nation,
																						sys::national_mod_offsets::max_social_spending));
			if(max_spend <= 0)
				max_spend = 100;
			max_spend = std::max(min_spend, max_spend);

			mutable_scrollbar_settings new_settings;
			new_settings.lower_value = 0;
			new_settings.upper_value = 100;
			new_settings.using_limits = true;
			new_settings.lower_limit = std::clamp(min_spend, 0, 100);
			new_settings.upper_limit = std::clamp(max_spend, 0, 100);
			change_settings(state, new_settings);
		} break;
		case budget_slider_target::military: {
			auto min_spend = int32_t(100.0f * state.world.nation_get_modifier_values(state.local_player_nation,
																						sys::national_mod_offsets::min_military_spending));
			auto max_spend = int32_t(100.0f * state.world.nation_get_modifier_values(state.local_player_nation,
																						sys::national_mod_offsets::max_military_spending));
			if(max_spend <= 0)
				max_spend = 100;
			max_spend = std::max(min_spend, max_spend);

			mutable_scrollbar_settings new_settings;
			new_settings.lower_value = 0;
			new_settings.upper_value = 100;
			new_settings.using_limits = true;
			new_settings.lower_limit = std::clamp(min_spend, 0, 100);
			new_settings.upper_limit = std::clamp(max_spend, 0, 100);
			change_settings(state, new_settings);
		} break;
		case budget_slider_target::tariffs: {
			auto min_tariff = int32_t(
					100.0f * state.world.nation_get_modifier_values(state.local_player_nation, sys::national_mod_offsets::min_tariff));
			auto max_tariff = int32_t(
					100.0f * state.world.nation_get_modifier_values(state.local_player_nation, sys::national_mod_offsets::max_tariff));
			max_tariff = std::max(min_tariff, max_tariff);

			// vanilla: the import tariff slider runs from -100% (import subsidies) to +100%, 0 in the middle
			mutable_scrollbar_settings new_settings;
			new_settings.lower_value = -100;
			new_settings.upper_value = 100;
			new_settings.using_limits = true;
			new_settings.lower_limit = std::clamp(min_tariff, -100, 100);
			new_settings.upper_limit = std::clamp(max_tariff, -100, 100);
			change_settings(state, new_settings);
		} break;
		case budget_slider_target::tariffs_export: {
			auto min_tariff = int32_t(
					100.0f * state.world.nation_get_modifier_values(state.local_player_nation, sys::national_mod_offsets::min_tariff));
			auto max_tariff = int32_t(
					100.0f * state.world.nation_get_modifier_values(state.local_player_nation, sys::national_mod_offsets::max_tariff));
			max_tariff = std::max(min_tariff, max_tariff);
			mutable_scrollbar_settings new_settings;
			new_settings.lower_value = 0;
			new_settings.upper_value = 100;
			new_settings.using_limits = true;
			new_settings.lower_limit = std::clamp(min_tariff, 0, 100);
			new_settings.upper_limit = std::clamp(max_tariff, 0, 100);
			change_settings(state, new_settings);
		} break;
		case budget_slider_target::domestic_investment:
		{
			auto min_domestic_investment = int32_t(
				100.0f * state.world.nation_get_modifier_values(state.local_player_nation, sys::national_mod_offsets::min_domestic_investment));
			auto max_domestic_investment = int32_t(
				100.0f * state.world.nation_get_modifier_values(state.local_player_nation, sys::national_mod_offsets::max_domestic_investment));
			if(max_domestic_investment <= 0)
				max_domestic_investment = 100;
			max_domestic_investment = std::max(min_domestic_investment, max_domestic_investment);

			mutable_scrollbar_settings new_settings;
			new_settings.lower_value = 0;
			new_settings.upper_value = 100;
			new_settings.using_limits = true;
			new_settings.lower_limit = std::clamp(min_domestic_investment, 0, 100);
			new_settings.upper_limit = std::clamp(max_domestic_investment, 0, 100);
			change_settings(state, new_settings);
		} break;
		default:
			break;
		}

		int32_t v = 0;
		if(state.ui_state.drag_target == slider) {
			v = int32_t(scaled_value());
		} else {
			v = get_true_value(state);
			update_raw_value(state, v);
		}

		if(parent) {
			if constexpr(SliderUpdateType == slider_update_type::manual) {
				Cyto::Any payload = budget_slider_signal{ SliderTarget, 1.f };
				parent->impl_set(state, payload);
			} else {
				float amount = float(v) / 100.f;
				switch(SliderDisplayScaling) {
				case ui::slider_scaling::linear:
					break;
				case ui::slider_scaling::quadratic:
					amount = amount * amount;
					break;
				default:
					break;
				}
				Cyto::Any payload = budget_slider_signal{ SliderTarget, amount };
				parent->impl_set(state, payload);
			}
		}
	}

	virtual int32_t get_true_value(sys::state& state) noexcept {
		return 0;
	}

	// a longer slider (the vanilla 220 px track, stretched), as on page 2 of the budget
	void set_total_width(sys::state& state, int16_t total) noexcept {
		if(!track || !right || total <= 2 * settings.buttons_size + 20)
			return;
		auto const track_w = int16_t(total - 2 * settings.buttons_size);
		track->base_data.size.x = track_w;
		settings.track_size = track_w;
		right->base_data.position.x = int16_t(track_w + settings.buttons_size);
		base_data.size.x = total;
		update_raw_value(state, raw_value());
	}

	void on_drag_finish(sys::state& state) noexcept override {
		commit_changes(state);
	}

private:
	void commit_changes(sys::state& state) noexcept {
		auto budget_settings = command::make_empty_budget_settings();
		update_budget_settings(budget_settings);
		command::change_budget_settings(state, state.local_player_nation, budget_settings);
	}

	void update_budget_settings(command::budget_settings_data& budget_settings) noexcept {
		auto new_val = int8_t(scaled_value());
		switch(SliderTarget) {
		case budget_slider_target::poor_tax:
			budget_settings.poor_tax = new_val;
			break;
		case budget_slider_target::middle_tax:
			budget_settings.middle_tax = new_val;
			break;
		case budget_slider_target::rich_tax:
			budget_settings.rich_tax = new_val;
			break;
		case budget_slider_target::army_stock:
			budget_settings.land_spending = new_val;
			break;
		case budget_slider_target::navy_stock:
			budget_settings.naval_spending = new_val;
			break;
		case budget_slider_target::construction_stock:
			budget_settings.construction_spending = new_val;
			break;
		case budget_slider_target::education:
			budget_settings.education_spending = new_val;
			break;
		case budget_slider_target::admin:
			budget_settings.administrative_spending = new_val;
			break;
		case budget_slider_target::social:
			budget_settings.social_spending = new_val;
			break;
		case budget_slider_target::military:
			budget_settings.military_spending = new_val;
			break;
		case budget_slider_target::tariffs:
			budget_settings.tariffs_import = new_val;
			break;
		case budget_slider_target::domestic_investment:
			budget_settings.domestic_investment = new_val;
			break;
		case budget_slider_target::overseas:
			budget_settings.overseas = new_val;
			break;
		case budget_slider_target::tariffs_export:
			budget_settings.tariffs_export = new_val;
			break;
		case budget_slider_target::subsidies:
			budget_settings.subsidies = new_val;
			break;
		case budget_slider_target::stockpile_filling:
			budget_settings.stockpile_spending = new_val;
			break;
		default:
			break;
		}
	}
};

class budget_poor_tax_slider : public budget_slider<budget_slider_target::poor_tax, slider_scaling::linear, slider_update_type::autoscalerupdate> {
	int32_t get_true_value(sys::state& state) noexcept override {
		return int32_t(state.world.nation_get_poor_tax(state.local_player_nation));
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto n = retrieve<dcon::nation_id>(state, parent);
		auto box = text::open_layout_box(contents, 0);
		text::localised_single_sub_box(state, contents, box, "alice_budget_setting_percent", text::variable_type::perc, text::int_percentage{ state.world.nation_get_poor_tax(n) });
		text::close_layout_box(contents, box);

		active_modifiers_description(state, contents, n, 0, sys::national_mod_offsets::tax_efficiency, true);
		active_modifiers_description(state, contents, n, 0, sys::national_mod_offsets::min_tax, true);
		active_modifiers_description(state, contents, n, 0, sys::national_mod_offsets::max_tax, true);
	}
};

class budget_middle_tax_slider : public budget_slider<budget_slider_target::middle_tax, slider_scaling::linear, slider_update_type::autoscalerupdate> {
	int32_t get_true_value(sys::state& state) noexcept override {
		return int32_t(state.world.nation_get_middle_tax(state.local_player_nation));
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto n = retrieve<dcon::nation_id>(state, parent);
		auto box = text::open_layout_box(contents, 0);
		text::localised_single_sub_box(state, contents, box, "alice_budget_setting_percent", text::variable_type::perc, text::int_percentage{ state.world.nation_get_middle_tax(n) });
		text::close_layout_box(contents, box);

		active_modifiers_description(state, contents, n, 0, sys::national_mod_offsets::tax_efficiency, true);
		active_modifiers_description(state, contents, n, 0, sys::national_mod_offsets::min_tax, true);
		active_modifiers_description(state, contents, n, 0, sys::national_mod_offsets::max_tax, true);
	}
};

class budget_rich_tax_slider : public budget_slider<budget_slider_target::rich_tax, slider_scaling::linear, slider_update_type::autoscalerupdate> {
	int32_t get_true_value(sys::state& state) noexcept override {
		return int32_t(state.world.nation_get_rich_tax(state.local_player_nation));
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto n = retrieve<dcon::nation_id>(state, parent);
		auto box = text::open_layout_box(contents, 0);
		text::localised_single_sub_box(state, contents, box, "alice_budget_setting_percent", text::variable_type::perc, text::int_percentage{ state.world.nation_get_rich_tax(n) });
		text::close_layout_box(contents, box);

		active_modifiers_description(state, contents, n, 0, sys::national_mod_offsets::tax_efficiency, true);
		active_modifiers_description(state, contents, n, 0, sys::national_mod_offsets::min_tax, true);
		active_modifiers_description(state, contents, n, 0, sys::national_mod_offsets::max_tax, true);
	}
};

class budget_army_stockpile_slider : public budget_slider<budget_slider_target::army_stock, slider_scaling::linear, slider_update_type::autoscalerupdate> {
	int32_t get_true_value(sys::state& state) noexcept override {
		return int32_t(state.world.nation_get_land_spending(state.local_player_nation));
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto n = retrieve<dcon::nation_id>(state, parent);
		auto box = text::open_layout_box(contents, 0);
		text::localised_single_sub_box(state, contents, box, "alice_budget_setting_percent", text::variable_type::perc, text::int_percentage{ state.world.nation_get_land_spending(n) });
		text::close_layout_box(contents, box);
	}
};

class budget_navy_stockpile_slider : public budget_slider<budget_slider_target::navy_stock, slider_scaling::linear, slider_update_type::autoscalerupdate> {
	int32_t get_true_value(sys::state& state) noexcept override {
		return int32_t(state.world.nation_get_naval_spending(state.local_player_nation));
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto n = retrieve<dcon::nation_id>(state, parent);
		auto box = text::open_layout_box(contents, 0);
		text::localised_single_sub_box(state, contents, box, "alice_budget_setting_percent", text::variable_type::perc, text::int_percentage{ state.world.nation_get_naval_spending(n) });
		text::close_layout_box(contents, box);
	}
};

class budget_construction_stockpile_slider : public budget_slider<budget_slider_target::construction_stock, slider_scaling::linear, slider_update_type::manual> {
	int32_t get_true_value(sys::state& state) noexcept override {
		return int32_t(state.world.nation_get_construction_spending(state.local_player_nation));
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto n = retrieve<dcon::nation_id>(state, parent);
		auto box = text::open_layout_box(contents, 0);
		text::localised_single_sub_box(state, contents, box, "alice_budget_setting_percent", text::variable_type::perc, text::int_percentage{ state.world.nation_get_construction_spending(n) });
		text::close_layout_box(contents, box);
	}
};

class budget_education_slider : public budget_slider<budget_slider_target::education, slider_scaling::quadratic, slider_update_type::autoscalerupdate> {
	int32_t get_true_value(sys::state& state) noexcept override {
		return int32_t(state.world.nation_get_education_spending(state.local_player_nation));
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto n = retrieve<dcon::nation_id>(state, parent);
		auto box = text::open_layout_box(contents, 0);
		text::localised_single_sub_box(state, contents, box, "alice_budget_setting_percent", text::variable_type::perc, text::int_percentage{ state.world.nation_get_education_spending(n) });
		text::close_layout_box(contents, box);
	}
};

class budget_administration_slider : public budget_slider<budget_slider_target::admin, slider_scaling::quadratic, slider_update_type::autoscalerupdate> {
	int32_t get_true_value(sys::state& state) noexcept override {
		return int32_t(state.world.nation_get_administrative_spending(state.local_player_nation));
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto n = retrieve<dcon::nation_id>(state, parent);
		auto box = text::open_layout_box(contents, 0);
		text::localised_single_sub_box(state, contents, box, "alice_budget_setting_percent", text::variable_type::perc, text::int_percentage{ state.world.nation_get_administrative_spending(n) });
		text::close_layout_box(contents, box);
	}
};

class budget_social_spending_slider : public budget_slider<budget_slider_target::social, slider_scaling::linear, slider_update_type::autoscalerupdate> {
	int32_t get_true_value(sys::state& state) noexcept override {
		return int32_t(state.world.nation_get_social_spending(state.local_player_nation));
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto n = retrieve<dcon::nation_id>(state, parent);
		auto box = text::open_layout_box(contents, 0);
		text::localised_single_sub_box(state, contents, box, "alice_budget_setting_percent", text::variable_type::perc, text::int_percentage{ state.world.nation_get_social_spending(n) });
		text::close_layout_box(contents, box);
		active_modifiers_description(state, contents, n, 0, sys::national_mod_offsets::min_social_spending, true);
		active_modifiers_description(state, contents, n, 0, sys::national_mod_offsets::max_social_spending, true);
	}
};

class budget_military_spending_slider : public budget_slider<budget_slider_target::military, slider_scaling::quadratic, slider_update_type::autoscalerupdate> {
	int32_t get_true_value(sys::state& state) noexcept override {
		return int32_t(state.world.nation_get_military_spending(state.local_player_nation));
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto n = retrieve<dcon::nation_id>(state, parent);
		auto box = text::open_layout_box(contents, 0);
		text::localised_single_sub_box(state, contents, box, "alice_budget_setting_percent", text::variable_type::perc, text::int_percentage{ state.world.nation_get_military_spending(n) });
		text::close_layout_box(contents, box);
		active_modifiers_description(state, contents, n, 0, sys::national_mod_offsets::min_military_spending, true);
		active_modifiers_description(state, contents, n, 0, sys::national_mod_offsets::max_military_spending, true);
	}
};

class budget_tariff_slider : public budget_slider<budget_slider_target::tariffs, slider_scaling::linear, slider_update_type::autoscalerupdate> {
	int32_t get_true_value(sys::state& state) noexcept override {
		return int32_t(state.world.nation_get_tariffs_import(state.local_player_nation));
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto n = retrieve<dcon::nation_id>(state, parent);
		auto box = text::open_layout_box(contents, 0);
		text::localised_single_sub_box(state, contents, box, "alice_budget_setting_percent", text::variable_type::perc, text::int_percentage{ state.world.nation_get_tariffs_import(n) });
		text::close_layout_box(contents, box);
		active_modifiers_description(state, contents, n, 0, sys::national_mod_offsets::tariff_efficiency_modifier, true);
		active_modifiers_description(state, contents, n, 0, sys::national_mod_offsets::min_tariff, true);
		active_modifiers_description(state, contents, n, 0, sys::national_mod_offsets::max_tariff, true);
	}
};
namespace vbudget {
inline float tax(sys::state& state, culture::pop_strata s) {
	auto info = economy::explain_tax_income(state, state.local_player_nation);
	return s == culture::pop_strata::poor ? info.poor : (s == culture::pop_strata::middle ? info.mid : info.rich);
}
inline float payout(sys::state& state, culture::income_type t) {
	auto d = details(state);
	switch(t) {
	case culture::income_type::education: return d.education_wages.actual_spending;
	case culture::income_type::administration: return d.administration_wages.actual_spending;
	case culture::income_type::military: return d.military_wages.actual_spending;
	default: return 0.f;
	}
}
inline float tariffs(sys::state& state) {
	return economy::estimate_tariff_import_income(state, state.local_player_nation) + economy::estimate_tariff_export_income(state, state.local_player_nation);
}
} // namespace vbudget

class budget_scaled_monetary_value_text : public color_text_element {
private:
	std::array<float, size_t(budget_slider_target::target_count)> values;
	std::array<float, size_t(budget_slider_target::target_count)> multipliers;

public:
	bool expense = false;

	virtual void put_values(sys::state& state, std::array<float, size_t(budget_slider_target::target_count)>& vals) noexcept { }

	void on_create(sys::state& state) noexcept override {
		color_text_element::on_create(state);
		color = text::text_color::black;
		for(uint8_t i = 0; i < uint8_t(budget_slider_target::target_count); ++i) {
			values[i] = 0.f;
			multipliers[i] = 1.f;
		}
	}

	void apply_multipliers(sys::state& state) noexcept {
		auto total = 0.f;
		for(uint8_t i = 0; i < uint8_t(budget_slider_target::target_count); ++i)
			total += values[i] * multipliers[i];

		if(expense)
			total = -total;

		if(total < 0.0f) {
			color = text::text_color::dark_red;
			set_text(state, text::format_money(total)); //automatically adds a - when negative
		} else if(total > 0.0f) {
			color = text::text_color::dark_green;
			set_text(state, text::format_money(total));
		} else {
			color = text::text_color::black;
			set_text(state, text::format_money(total));
		}
	}

	void on_update(sys::state& state) noexcept override {
		put_values(state, values);
		apply_multipliers(state);
	}

	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto n = retrieve<dcon::nation_id>(state, parent);
		auto box = text::open_layout_box(contents, 0);

		float total = 0.f;
		float total_exp = 0.f;
		float total_inc = 0.f;
		for(uint8_t i = 0; i < uint8_t(budget_slider_target::target_count); ++i) {
			float v = values[i] * multipliers[i];
			if(expense)
				v = -v;
			if(v < 0.f)
				total_exp += v;
			else
				total_inc += v;
			total += v;
		}
		if(total_inc != 0.f) {
			text::localised_single_sub_box(state, contents, box, "alice_budget_scaled_inc", text::variable_type::value, text::fp_currency{ total_inc });
			text::add_line_break_to_layout_box(state, contents, box);
			for(uint8_t i = 0; i < uint8_t(budget_slider_target::target_count); ++i) {
				float v = values[i] * multipliers[i];
				if(expense)
					v = -v;
				if(v > 0.f) {
					switch(budget_slider_target(i)) {
					case budget_slider_target::poor_tax:
						text::localised_single_sub_box(state, contents, box, "alice_budget_scaled_1", text::variable_type::value, text::fp_currency{ v });
						break;
					case budget_slider_target::middle_tax:
						text::localised_single_sub_box(state, contents, box, "alice_budget_scaled_2", text::variable_type::value, text::fp_currency{ v });
						break;
					case budget_slider_target::rich_tax:
						text::localised_single_sub_box(state, contents, box, "alice_budget_scaled_3", text::variable_type::value, text::fp_currency{ v });
						break;
					case budget_slider_target::tariffs:
						text::localised_single_sub_box(state, contents, box, "alice_budget_scaled_4", text::variable_type::value, text::fp_currency{ v });
						break;
					case budget_slider_target::gold_income:
						text::localised_single_sub_box(state, contents, box, "alice_budget_scaled_17", text::variable_type::value, text::fp_currency{ v });
						break;
					case budget_slider_target::diplomatic_interest:
						text::localised_single_sub_box(state, contents, box, "alice_budget_scaled_16", text::variable_type::value, text::fp_currency{ v });
						break;
					default:
						break;
					}
					text::add_line_break_to_layout_box(state, contents, box);
				}
			}
		}
		if(total_exp != 0.f) {
			text::localised_single_sub_box(state, contents, box, "alice_budget_scaled_exp", text::variable_type::value, text::fp_currency{ total_exp });
			text::add_line_break_to_layout_box(state, contents, box);
			for(uint8_t i = 0; i < uint8_t(budget_slider_target::target_count); ++i) {
				float v = values[i] * multipliers[i];
				if(expense)
					v = -v;
				if(v < 0.f) {
					switch(budget_slider_target(i)) {
					case budget_slider_target::army_stock:
						text::localised_single_sub_box(state, contents, box, "alice_budget_scaled_5", text::variable_type::value, text::fp_currency{ v });
						break;
					case budget_slider_target::navy_stock:
						text::localised_single_sub_box(state, contents, box, "alice_budget_scaled_6", text::variable_type::value, text::fp_currency{ v });
						break;
					case budget_slider_target::construction_stock:
						text::localised_single_sub_box(state, contents, box, "alice_budget_scaled_7", text::variable_type::value, text::fp_currency{ v });
						break;
					case budget_slider_target::education:
						text::localised_single_sub_box(state, contents, box, "alice_budget_scaled_8", text::variable_type::value, text::fp_currency{ v });
						break;
					case budget_slider_target::admin:
						text::localised_single_sub_box(state, contents, box, "alice_budget_scaled_9", text::variable_type::value, text::fp_currency{ v });
						break;
					case budget_slider_target::social:
						text::localised_single_sub_box(state, contents, box, "alice_budget_scaled_10", text::variable_type::value, text::fp_currency{ v });
						break;
					case budget_slider_target::military:
						text::localised_single_sub_box(state, contents, box, "alice_budget_scaled_11", text::variable_type::value, text::fp_currency{ v });
						break;
					case budget_slider_target::domestic_investment:
						text::localised_single_sub_box(state, contents, box, "alice_budget_scaled_12", text::variable_type::value, text::fp_currency{ v });
						break;
					case budget_slider_target::overseas:
						text::localised_single_sub_box(state, contents, box, "alice_budget_scaled_13", text::variable_type::value, text::fp_currency{ v });
						break;
					case budget_slider_target::stockpile_filling:
						text::localised_single_sub_box(state, contents, box, "alice_budget_scaled_14", text::variable_type::value, text::fp_currency{ v });
						break;
					case budget_slider_target::subsidies:
						text::localised_single_sub_box(state, contents, box, "alice_budget_scaled_15", text::variable_type::value, text::fp_currency{ v });
						break;
					default:
						break;
					}
					text::add_line_break_to_layout_box(state, contents, box);
				}
			}
		}
		if(total != 0.f) {
			text::localised_single_sub_box(state, contents, box, "alice_budget_scaled_net", text::variable_type::value, text::fp_currency{ total });
			text::add_line_break_to_layout_box(state, contents, box);
		}
		text::close_layout_box(contents, box);
	}

	message_result set(sys::state& state, Cyto::Any& payload) noexcept override {
		if(payload.holds_type<budget_slider_signal>()) {
			auto sig = any_cast<budget_slider_signal>(payload);
			// Alice's budget is priority-based: numbers refresh from the engine after the change applies
			return message_result::consumed;
		}
		return message_result::unseen;
	}
};

class budget_actual_stockpile_spending_text : public budget_scaled_monetary_value_text {
public:
	void put_values(sys::state& state, std::array<float, size_t(budget_slider_target::target_count)>& vals) noexcept override {
		vals[uint8_t(budget_slider_target::stockpile_filling)] =
			vbudget::details(state).stockpile.actual_spending;
	}
};

class budget_estimated_stockpile_spending_text : public budget_scaled_monetary_value_text {
public:
	void put_values(sys::state& state, std::array<float, size_t(budget_slider_target::target_count)>& vals) noexcept override {
		vals[uint8_t(budget_slider_target::construction_stock)] =
				vbudget::details(state).construction_supplies.actual_spending;
		vals[uint8_t(budget_slider_target::army_stock)] = vbudget::details(state).military_supplies_land.actual_spending;
		vals[uint8_t(budget_slider_target::navy_stock)] = vbudget::details(state).military_supplies_navy.actual_spending;
	}
};

class budget_military_spending_text : public budget_scaled_monetary_value_text {
public:
	void put_values(sys::state& state, std::array<float, size_t(budget_slider_target::target_count)>& vals) noexcept override {
		vals[uint8_t(budget_slider_target::army_stock)] = vbudget::details(state).military_supplies_land.actual_spending;
		vals[uint8_t(budget_slider_target::navy_stock)] = vbudget::details(state).military_supplies_navy.actual_spending;
	}
};

class budget_overseas_spending_text : public budget_scaled_monetary_value_text {
public:
	void put_values(sys::state& state, std::array<float, size_t(budget_slider_target::target_count)>& vals) noexcept override {
		vals[uint8_t(budget_slider_target::overseas)] =
			vbudget::details(state).overseas_penalty.actual_spending;
	}
};

class budget_tariff_income_text : public budget_scaled_monetary_value_text {
public:
	void put_values(sys::state& state, std::array<float, size_t(budget_slider_target::target_count)>& vals) noexcept override {
		vals[uint8_t(budget_slider_target::tariffs)] = vbudget::tariffs(state);
	}
};

template<culture::pop_strata Strata, budget_slider_target BudgetTarget>
class budget_stratified_tax_income_text : public budget_scaled_monetary_value_text {
	void put_values(sys::state& state, std::array<float, size_t(budget_slider_target::target_count)>& vals) noexcept override {
		vals[uint8_t(BudgetTarget)] = vbudget::tax(state, Strata);
	}
};

template<culture::income_type IncomeType, budget_slider_target BudgetTarget>
class budget_expenditure_text : public budget_scaled_monetary_value_text {
public:
	void put_values(sys::state& state, std::array<float, size_t(budget_slider_target::target_count)>& vals) noexcept override {
		vals[uint8_t(BudgetTarget)] = vbudget::payout(state, IncomeType);
	}
};

class budget_social_spending_text : public budget_scaled_monetary_value_text {
public:
	void put_values(sys::state& state, std::array<float, size_t(budget_slider_target::target_count)>& vals) noexcept override {
		vals[uint8_t(budget_slider_target::social)] = vbudget::details(state).social.actual_spending;
	}
};

class budget_income_projection_text : public budget_scaled_monetary_value_text {
public:
	void put_values(sys::state& state, std::array<float, size_t(budget_slider_target::target_count)>& vals) noexcept override {
		vals[uint8_t(budget_slider_target::poor_tax)] =
				vbudget::tax(state, culture::pop_strata::poor);
		vals[uint8_t(budget_slider_target::middle_tax)] =
				vbudget::tax(state, culture::pop_strata::middle);
		vals[uint8_t(budget_slider_target::rich_tax)] =
				vbudget::tax(state, culture::pop_strata::rich);
		vals[uint8_t(budget_slider_target::gold_income)] = economy::estimate_gold_income(state, state.local_player_nation);
	}
};

class budget_expenditure_projection_text : public budget_scaled_monetary_value_text {
public:
	void put_values(sys::state& state, std::array<float, size_t(budget_slider_target::target_count)>& vals) noexcept override {
		vals[uint8_t(budget_slider_target::construction_stock)] =
				vbudget::details(state).construction_supplies.actual_spending;
		vals[uint8_t(budget_slider_target::army_stock)] = vbudget::details(state).military_supplies_land.actual_spending;
		vals[uint8_t(budget_slider_target::navy_stock)] = vbudget::details(state).military_supplies_navy.actual_spending;
		vals[uint8_t(budget_slider_target::social)] = vbudget::details(state).social.actual_spending;
		vals[uint8_t(budget_slider_target::education)] =
				vbudget::payout(state, culture::income_type::education);
		vals[uint8_t(budget_slider_target::admin)] =
				vbudget::payout(state, culture::income_type::administration);
		vals[uint8_t(budget_slider_target::military)] =
				vbudget::payout(state, culture::income_type::military);
		vals[uint8_t(budget_slider_target::domestic_investment)] = vbudget::details(state).domestic_investments.actual_spending;
		vals[uint8_t(budget_slider_target::subsidies)] = vbudget::details(state).subsidy.actual_spending;
		vals[uint8_t(budget_slider_target::overseas)] = vbudget::details(state).overseas_penalty.actual_spending;
		vals[uint8_t(budget_slider_target::stockpile_filling)] = vbudget::details(state).stockpile.actual_spending;
		vals[uint8_t(budget_slider_target::interest)] = economy::interest_payment(state, state.local_player_nation);
	}
};

class budget_balance_projection_text : public budget_scaled_monetary_value_text {
public:
	void put_values(sys::state& state, std::array<float, size_t(budget_slider_target::target_count)>& vals) noexcept override {
		// income
		vals[uint8_t(budget_slider_target::poor_tax)] =
				vbudget::tax(state, culture::pop_strata::poor);
		vals[uint8_t(budget_slider_target::middle_tax)] =
				vbudget::tax(state, culture::pop_strata::middle);
		vals[uint8_t(budget_slider_target::rich_tax)] =
				vbudget::tax(state, culture::pop_strata::rich);
		vals[uint8_t(budget_slider_target::gold_income)] = economy::estimate_gold_income(state, state.local_player_nation);

		// spend
		vals[uint8_t(budget_slider_target::construction_stock)] =
				-vbudget::details(state).construction_supplies.actual_spending;
		vals[uint8_t(budget_slider_target::army_stock)] = -vbudget::details(state).military_supplies_land.actual_spending;
		vals[uint8_t(budget_slider_target::navy_stock)] = -vbudget::details(state).military_supplies_navy.actual_spending;
		vals[uint8_t(budget_slider_target::social)] = -vbudget::details(state).social.actual_spending;
		vals[uint8_t(budget_slider_target::education)] = -vbudget::payout(state, culture::income_type::education);
		vals[uint8_t(budget_slider_target::admin)] = -vbudget::payout(state, culture::income_type::administration);
		vals[uint8_t(budget_slider_target::military)] = -vbudget::payout(state, culture::income_type::military);
		vals[uint8_t(budget_slider_target::subsidies)] = -vbudget::details(state).subsidy.actual_spending;
		vals[uint8_t(budget_slider_target::overseas)] = -vbudget::details(state).overseas_penalty.actual_spending;
		vals[uint8_t(budget_slider_target::stockpile_filling)] = -vbudget::details(state).stockpile.actual_spending;
		vals[uint8_t(budget_slider_target::domestic_investment)] = -vbudget::details(state).domestic_investments.actual_spending;
		// balance
		vals[uint8_t(budget_slider_target::diplomatic_interest)] = economy::estimate_diplomatic_balance(state, state.local_player_nation);
		vals[uint8_t(budget_slider_target::interest)] = -economy::interest_payment(state, state.local_player_nation);
		vals[uint8_t(budget_slider_target::tariffs)] = vbudget::tariffs(state);
	}
};

// vanilla loans: how much the dialog's slider (0-100%) can move at most
template<bool Take>
inline float loan_dialog_limit(sys::state& state) {
	auto const n = state.local_player_nation;
	if constexpr(Take) {
		if(!economy::can_take_loans(state, n))
			return 0.0f;
		return std::max(0.0f, economy::max_loan(state, n) - state.world.nation_get_local_loan(n));
	} else {
		return std::max(0.0f, std::min(state.world.nation_get_local_loan(n), state.world.nation_get_treasury(n)));
	}
}

class budget_take_loan_button : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		disabled = !(loan_dialog_limit<true>(state) > 0.0f);
	}
	void button_action(sys::state& state) noexcept override {
		if(parent) {
			Cyto::Any payload = element_selection_wrapper<bool>{bool{true}};
			parent->impl_get(state, payload);
		}
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto box = text::open_layout_box(contents, 0);
		text::add_to_layout_box(state, contents, box, text::produce_simple_string(state, "vanilla_loan_can_borrow"));
		text::add_space_to_layout_box(state, contents, box);
		text::add_to_layout_box(state, contents, box, text::format_money(loan_dialog_limit<true>(state)));
		text::close_layout_box(contents, box);
	}
};

// NOTE for simplicity sake we use a payload with bool{true} for taking loan window and a payload with bool{false} for repaying
// loan window

class budget_repay_loan_button : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		disabled = !(loan_dialog_limit<false>(state) > 0.0f);
	}
	void button_action(sys::state& state) noexcept override {
		if(parent) {
			Cyto::Any payload = element_selection_wrapper<bool>{bool{false}};
			parent->impl_get(state, payload);
		}
	}
};

template<bool Take>
class loan_window_base;

// the loan dialog's slider: 0-100% of what can be borrowed (or repaid) right now
template<bool Take>
class loan_money_slider : public scrollbar {
public:
	void on_value_change(sys::state& state, int32_t v) noexcept override {
		if(parent)
			parent->impl_on_update(state);
	}
};

template<bool Take>
class loan_window_base : public window_element_base {
public:
	scrollbar* slider = nullptr;

	float chosen_amount(sys::state& state) noexcept {
		if(!slider)
			return 0.0f;
		return loan_dialog_limit<Take>(state) * float(std::clamp(slider->raw_value(), 0, 100)) / 100.0f;
	}
	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override;
};

template<bool Take>
class loan_money_text : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto w = static_cast<loan_window_base<Take>*>(parent);
		set_text(state, text::format_money(w ? w->chosen_amount(state) : 0.0f));
	}
};

template<bool Take>
class loan_ok_button : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto w = static_cast<loan_window_base<Take>*>(parent);
		disabled = !(w && w->chosen_amount(state) > 0.0f);
	}
	void button_action(sys::state& state) noexcept override {
		auto w = static_cast<loan_window_base<Take>*>(parent);
		if(!w)
			return;
		auto const amount = w->chosen_amount(state);
		if(amount > 0.0f) {
			if constexpr(Take)
				command::take_loan(state, state.local_player_nation, amount);
			else
				command::repay_loan(state, state.local_player_nation, amount);
		}
		w->set_visible(state, false);
	}
};

template<bool Take>
std::unique_ptr<element_base> loan_window_base<Take>::make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept {
	if(name == "bg") {
		return make_element_by_type<opaque_element_base>(state, id);
	} else if(name == "take_loan_label" || name == "repay_loan_label") {
		return make_element_by_type<simple_text_element_base>(state, id);
	} else if(name == "ok") {
		return make_element_by_type<loan_ok_button<Take>>(state, id);
	} else if(name == "cancel") {
		return make_element_by_type<generic_close_button>(state, id);
	} else if(name == "money_value") {
		return make_element_by_type<loan_money_text<Take>>(state, id);
	} else if(name == "money_slider") {
		auto ptr = make_element_by_type<loan_money_slider<Take>>(state, id);
		slider = ptr.get();
		return ptr;
	} else {
		return nullptr;
	}
}

class budget_take_loan_window : public loan_window_base<true> { };
class budget_repay_loan_window : public loan_window_base<false> { };

class tax_list_pop_type_icon : public opaque_element_base {
public:
	dcon::pop_type_id type{};

	void set_type(sys::state& state, dcon::pop_type_id t) {
		type = t;
		frame = int32_t(state.world.pop_type_get_sprite(t) - 1);
	}

	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}

	void on_update(sys::state& state) noexcept override {
		auto total_pop = state.world.nation_get_demographics(state.local_player_nation, demographics::to_key(state, type));
		disabled = total_pop < 1.0f;
	}

	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto total = 0.f;
		std::array<float, 5> sat_pool = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
		for(auto prov : state.world.nation_get_province_ownership(state.local_player_nation)) {
			for(auto pop_loc : prov.get_province().get_pop_location()) {
				auto pop_id = pop_loc.get_pop();
				if(pop_id.get_poptype() == type) {
					auto pop_size = state.world.pop_get_size(pop_id);
					sat_pool[(pop_demographics::get_luxury_needs(state, pop_id) > 0.95f)             ? 4
									 : (pop_demographics::get_everyday_needs(state, pop_id) > 0.95f) ? 3
									 : (pop_demographics::get_life_needs(state, pop_id) > 0.95f)     ? 2
									 : (pop_demographics::get_life_needs(state, pop_id) > 0.01f)     ? 1
									 : 0] += pop_size;
					total += pop_size;
				}
			}
		}


			if(total > 0.0f) {
				auto type_strata = state.world.pop_type_get_strata(type);
				float total_pop = 0.0f;
				if(culture::pop_strata(type_strata) == culture::pop_strata::poor) {
					total_pop = state.world.nation_get_demographics(state.local_player_nation, demographics::poor_total);
				} else if(culture::pop_strata(type_strata) == culture::pop_strata::middle) {
					total_pop = state.world.nation_get_demographics(state.local_player_nation, demographics::middle_total);
				} else {
					total_pop = state.world.nation_get_demographics(state.local_player_nation, demographics::rich_total);
				}

				{
					auto box = text::open_layout_box(contents, 0);
					text::add_to_layout_box(state, contents, box, state.world.pop_type_get_name(type));
					text::close_layout_box(contents, box);
				}
				{
					auto box = text::open_layout_box(contents, 0);
					text::localised_single_sub_box(state, contents, box, std::string_view("percent_of_pop_strata"), text::variable_type::val, text::fp_percentage{total / total_pop});
					text::add_to_layout_box(state, contents, box, std::string("("));
					text::add_to_layout_box(state, contents, box, text::prettify(int64_t(total_pop)));
					text::add_to_layout_box(state, contents, box, std::string(")"));
					text::close_layout_box(contents, box);
					//percent_of_pop_strata
				}
				text::add_line_break_to_layout(state, contents);
				static const std::string needs_types[5] = {"no_need", "some_life_needs", "life_needs", "everyday_needs", "luxury_needs"};
				{
					auto box = text::open_layout_box(contents);
					auto sub = text::substitution_map{};
					auto needs_type = text::produce_simple_string(state, "no_need");
					text::add_to_substitution_map(sub, text::variable_type::val, text::fp_one_place{sat_pool[0] * 100.0f / total});
					text::add_to_substitution_map(sub, text::variable_type::type, std::string_view(needs_type));
					text::localised_format_box(state, contents, box, "budget_strata_no_need", sub);
					text::close_layout_box(contents, box);
				}
				{
					auto box = text::open_layout_box(contents);
					auto sub = text::substitution_map{};
					auto needs_type = text::produce_simple_string(state, "some_life_needs");
					text::add_to_substitution_map(sub, text::variable_type::val, text::fp_one_place{sat_pool[1] * 100.0f / total});
					text::add_to_substitution_map(sub, text::variable_type::type, std::string_view(needs_type));
					text::localised_format_box(state, contents, box, "budget_strata_need", sub);
					text::close_layout_box(contents, box);
				}
				{
					auto box = text::open_layout_box(contents);
					auto sub = text::substitution_map{};
					auto needs_type = text::produce_simple_string(state, "life_needs");
					text::add_to_substitution_map(sub, text::variable_type::val, text::fp_one_place{sat_pool[2] * 100.0f / total});
					text::add_to_substitution_map(sub, text::variable_type::type, std::string_view(needs_type));
					text::localised_format_box(state, contents, box, "budget_strata_need", sub);
					text::close_layout_box(contents, box);
				}
				{
					auto box = text::open_layout_box(contents);
					auto sub = text::substitution_map{};
					auto needs_type = text::produce_simple_string(state, "everyday_needs");
					text::add_to_substitution_map(sub, text::variable_type::val, text::fp_one_place{sat_pool[3] * 100.0f / total});
					text::add_to_substitution_map(sub, text::variable_type::type, std::string_view(needs_type));
					text::localised_format_box(state, contents, box, "budget_strata_need", sub);
					text::close_layout_box(contents, box);
				}
				{
					auto box = text::open_layout_box(contents);
					auto sub = text::substitution_map{};
					auto needs_type = text::produce_simple_string(state, "luxury_needs");
					text::add_to_substitution_map(sub, text::variable_type::val, text::fp_one_place{sat_pool[4] * 100.0f / total});
					text::add_to_substitution_map(sub, text::variable_type::type, std::string_view(needs_type));
					text::localised_format_box(state, contents, box, "budget_strata_need", sub);
					text::close_layout_box(contents, box);
				}
			} else {
				{
					auto box = text::open_layout_box(contents, 0);
					text::add_to_layout_box(state, contents, box, state.world.pop_type_get_name(type));
					text::close_layout_box(contents, box);
				}
				text::add_line_break_to_layout(state, contents);
				{
					auto box = text::open_layout_box(contents, 0);
					text::localised_format_box(state, contents, box, std::string_view("no_pops_of_type"));
					text::close_layout_box(contents, box);
				}
			}

	}
};

class budget_pop_list_item : public window_element_base {
private:
	tax_list_pop_type_icon* pop_type_icon = nullptr;

public:
	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override {
		if(name == "pop") {
			auto ptr = make_element_by_type<tax_list_pop_type_icon>(state, id);
			pop_type_icon = ptr.get();
			return ptr;
		} else {
			return nullptr;
		}
	}

	message_result get(sys::state& state, Cyto::Any& payload) noexcept override {
		if(payload.holds_type<wrapped_listbox_row_content<dcon::pop_type_id>>()) {
			auto pop_type_id = any_cast<wrapped_listbox_row_content<dcon::pop_type_id>>(payload).content;
			pop_type_icon->set_type(state, pop_type_id);
			return message_result::consumed;
		}
		return message_result::unseen;
	}
};

template<culture::pop_strata Strata>
class budget_pop_tax_list : public overlapping_listbox_element_base<budget_pop_list_item, dcon::pop_type_id> {
protected:
	std::string_view get_row_element_name() override {
		return "pop_listitem";
	}

public:
	void on_create(sys::state& state) noexcept override {
		overlapping_listbox_element_base<budget_pop_list_item, dcon::pop_type_id>::on_create(state);
		state.world.for_each_pop_type([&](dcon::pop_type_id pt) {
			if(state.world.pop_type_get_strata(pt) == uint8_t(Strata)) {
				row_contents.push_back(pt);
			}
		});
		update(state);
	}
};

template<culture::income_type Income>
class budget_pop_income_list : public overlapping_listbox_element_base<budget_pop_list_item, dcon::pop_type_id> {
protected:
	std::string_view get_row_element_name() override {
		return "pop_listitem";
	}

public:
	void on_create(sys::state& state) noexcept override {
		overlapping_listbox_element_base<budget_pop_list_item, dcon::pop_type_id>::on_create(state);
		state.world.for_each_pop_type([&](dcon::pop_type_id pt) {
			if(state.world.pop_type_get_life_needs_income_type(pt) == uint8_t(Income) ||
					state.world.pop_type_get_everyday_needs_income_type(pt) == uint8_t(Income) ||
					state.world.pop_type_get_luxury_needs_income_type(pt) == uint8_t(Income)) {
				row_contents.push_back(pt);
			}
		});
		update(state);
	}
};

template<culture::income_type Income>
class budget_small_pop_income_list : public budget_pop_income_list<Income> {
protected:
	std::string_view get_row_element_name() override {
		return "pop_listitem_small";
	}
};

class budget_tariff_percentage_text : public simple_text_element_base {
public:
	message_result set(sys::state& state, Cyto::Any& payload) noexcept override {
		if(payload.holds_type<budget_slider_signal>()) {
			auto sig = any_cast<budget_slider_signal>(payload);
			if(sig.target == budget_slider_target::tariffs) {
				set_text(state, text::format_percentage(sig.amount));
			}
			return message_result::consumed;
		}
		return message_result::unseen;
	}

	void on_update(sys::state& state) noexcept override {
		auto nation_id = retrieve<dcon::nation_id>(state, parent);
		set_text(state, text::format_percentage(float(state.world.nation_get_tariffs_import(nation_id)) / 100.0f));
	}
};

class debt_piechart : public piechart<dcon::nation_id> {
public:
	void on_update(sys::state& state) noexcept override;
};

struct debt_item_data {
	dcon::nation_id n;
	float amount;

	bool operator==(debt_item_data o) const noexcept {
		return n == o.n && amount == o.amount;
	}
	bool operator!=(debt_item_data o) const noexcept {
		return !(*this == o);
	}
};

class debtor_name : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		debt_item_data dat = retrieve< debt_item_data>(state, parent);
		set_text(state, text::produce_simple_string(state, text::get_name(state, dat.n)));
	}
};

class debtor_amount : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		debt_item_data dat = retrieve< debt_item_data>(state, parent);
		set_text(state, text::format_money(dat.amount));
	}
};


class debt_item : public listbox_row_element_base<debt_item_data> {
public:
	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override {
		if(name == "who") {
			return make_element_by_type<debtor_name>(state, id);
		} else if(name == "debt") {
			return make_element_by_type<debtor_amount>(state, id);
		} else {
			return nullptr;
		}
	}
};

// which tab of the vanilla debt panel is open: loans taken, or loans given
inline bool debt_tab_given = false;

class debt_listbox : public listbox_element_base<debt_item, debt_item_data> {
protected:
	std::string_view get_row_element_name() override {
		return "debt_listitem";
	}

public:
	void on_update(sys::state& state) noexcept override {
		row_contents.clear();
		auto const me = state.local_player_nation;

		if(!debt_tab_given) {
			// who we owe: foreign banks, then our own national bank for the rest
			for(auto rel : state.world.nation_get_unilateral_relationship_as_source(me)) {
				auto amount = rel.get_owns_debt_of();
				if(amount > 0.0f && rel.get_target() != me)
					row_contents.push_back(debt_item_data{ rel.get_target().id, amount });
			}
			auto own = economy::loan_owed_to(state, me, me);
			if(own > 0.0f)
				row_contents.push_back(debt_item_data{ me, own });
		} else {
			// who owes us: loans our national bank gave to other countries
			for(auto rel : state.world.nation_get_unilateral_relationship_as_target(me)) {
				auto amount = rel.get_owns_debt_of();
				if(amount > 0.0f && rel.get_source() != me)
					row_contents.push_back(debt_item_data{ rel.get_source().id, amount });
			}
		}
		std::sort(row_contents.begin(), row_contents.end(), [](debt_item_data const& a, debt_item_data const& b) {
			if(a.amount != b.amount)
				return a.amount > b.amount;
			return a.n.index() < b.n.index();
		});

		update(state);
	}
};

// who holds our debt (or, on the given tab, who owes us), as vanilla's debt chart
inline void debt_piechart::on_update(sys::state& state) noexcept {
	distribution.clear();
	auto const me = state.local_player_nation;
	if(!debt_tab_given) {
		for(auto rel : state.world.nation_get_unilateral_relationship_as_source(me)) {
			auto amount = rel.get_owns_debt_of();
			if(amount > 0.0f && rel.get_target() != me)
				distribution.emplace_back(rel.get_target().id, amount);
		}
		auto own = economy::loan_owed_to(state, me, me);
		if(own > 0.0f)
			distribution.emplace_back(me, own);
	} else {
		for(auto rel : state.world.nation_get_unilateral_relationship_as_target(me)) {
			auto amount = rel.get_owns_debt_of();
			if(amount > 0.0f && rel.get_source() != me)
				distribution.emplace_back(rel.get_source().id, amount);
		}
	}
	update_chart(state);
}

template<bool Given>
class debt_tab_button : public checkbox_button {
public:
	bool is_active(sys::state& state) noexcept override {
		return debt_tab_given == Given;
	}
	void button_action(sys::state& state) noexcept override {
		debt_tab_given = Given;
		if(parent)
			parent->impl_on_update(state);
	}
};

class enable_debt_toggle : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		frame = state.world.nation_get_is_debt_spending(state.local_player_nation) ? 1 : 0;
		disabled = false;

		auto last_br = state.world.nation_get_bankrupt_until(state.local_player_nation);
		if(last_br && state.current_date < last_br)
			disabled = true;
		if(economy::max_loan(state, state.local_player_nation) <= 0.0f)
			disabled = true;
	}
	void button_action(sys::state& state) noexcept override {
		command::enable_debt(state, state.local_player_nation, !state.world.nation_get_is_debt_spending(state.local_player_nation));
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}

	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto last_br = state.world.nation_get_bankrupt_until(state.local_player_nation);
		if(last_br && state.current_date < last_br) {
			text::add_line(state, contents, "alice_currently_bankrupt", text::variable_type::x, last_br);
		} else if(economy::max_loan(state, state.local_player_nation) <= 0.0f) {
			text::add_line(state, contents, "alice_no_loans_possible");
		} else {
			text::add_line(state, contents, "alice_debt_spending");
			text::add_line_break_to_layout(state, contents);
			text::add_line(state, contents, "alice_loan_size", text::variable_type::x, text::fp_currency{ economy::max_loan(state, state.local_player_nation) });
		}
	}
};

class domestic_investment_slider : public budget_slider<budget_slider_target::domestic_investment, slider_scaling::quadratic, slider_update_type::autoscalerupdate> {
	int32_t get_true_value(sys::state& state) noexcept override {
		return int32_t(state.world.nation_get_domestic_investment_spending(state.local_player_nation));
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto n = retrieve<dcon::nation_id>(state, parent);
		auto box = text::open_layout_box(contents, 0);
		text::localised_single_sub_box(state, contents, box, "alice_budget_setting_percent", text::variable_type::perc, text::int_percentage{ state.world.nation_get_domestic_investment_spending(n) });
		text::add_line_break_to_layout_box(state, contents, box);
		text::close_layout_box(contents, box);

		text::add_line(
			state,
			contents,
			"alice_domestic_investment_pops",
			text::variable_type::x,
			text::pretty_integer{
				int32_t(
					state.world.nation_get_demographics(n,
						demographics::to_key(state, state.culture_definitions.capitalists)
					) + state.world.nation_get_demographics(n,
						demographics::to_key(state, state.culture_definitions.aristocrat)
					)
				)
			});

	}
};
class domestic_investment_estimated_text : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::format_money(vbudget::details(state).domestic_investments.actual_spending));
	}
};

// overseas_maintenance


class overseas_maintenance_slider : public budget_slider<budget_slider_target::overseas, slider_scaling::linear, slider_update_type::autoscalerupdate> {
	int32_t get_true_value(sys::state& state) noexcept override {
		return int32_t(state.world.nation_get_overseas_spending(state.local_player_nation));
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto n = retrieve<dcon::nation_id>(state, parent);
		auto box = text::open_layout_box(contents, 0);
		text::close_layout_box(contents, box);
	}
};
class overseas_maintenance_estimated_text : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::format_money(vbudget::details(state).overseas_penalty.actual_spending));
	}
};

// settings Alice's budget had that the vanilla layout has no slider for
template<budget_slider_target Target>
class budget_extra_slider : public budget_slider<Target, slider_scaling::linear, slider_update_type::autoscalerupdate> {
	int32_t get_true_value(sys::state& state) noexcept override {
		auto n = state.local_player_nation;
		if constexpr(Target == budget_slider_target::tariffs_export)
			return int32_t(state.world.nation_get_tariffs_export(n));
		else if constexpr(Target == budget_slider_target::subsidies)
			return int32_t(state.world.nation_get_subsidies_spending(n));
		else
			return int32_t(state.world.nation_get_stockpile_spending(n));
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto box = text::open_layout_box(contents, 0);
		text::localised_single_sub_box(state, contents, box, "alice_budget_setting_percent", text::variable_type::perc, text::int_percentage{ get_true_value(state) });
		text::close_layout_box(contents, box);
	}
};
template<budget_slider_target Target>
class budget_extra_value_text : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		if constexpr(Target == budget_slider_target::tariffs_export)
			set_text(state, text::format_money(economy::estimate_tariff_export_income(state, state.local_player_nation)));
		else if constexpr(Target == budget_slider_target::subsidies)
			set_text(state, text::format_money(vbudget::details(state).subsidy.actual_spending));
		else
			set_text(state, text::format_money(vbudget::details(state).stockpile.actual_spending));
	}
};

class nation_budget_funds_text : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::format_money(state.world.nation_get_treasury(state.local_player_nation)));
	}
};
class nation_budget_bank_text : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::format_money(state.world.nation_get_national_bank(state.local_player_nation)));
	}
};
class nation_budget_debt_text : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::format_money(state.world.nation_get_local_loan(state.local_player_nation)));
	}
};
class nation_budget_interest_text : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		set_text(state, text::format_money(economy::interest_payment(state, state.local_player_nation)));
	}
};

struct budget_page_toggle {
	bool page2 = false;
};
class budget_page_button : public button_element_base {
public:
	bool to_page2 = true;
	std::string_view label_key; // its own label: the vanilla button it copies would bring back "Take loan"
	void set_label(sys::state& state, std::string_view key) {
		label_key = key;
		set_button_text(state, text::produce_simple_string(state, key));
	}
	void on_reset_text(sys::state& state) noexcept override {
		button_element_base::on_reset_text(state);
		if(!label_key.empty())
			set_button_text(state, text::produce_simple_string(state, label_key));
	}
	void button_action(sys::state& state) noexcept override {
		Cyto::Any payload = budget_page_toggle{ to_page2 };
		if(parent)
			parent->impl_get(state, payload);
	}
};
// "Balance budget": taxes and spending set the way the AI would for this country (tariffs stay)
class budget_balance_button : public button_element_base {
public:
	void on_reset_text(sys::state& state) noexcept override {
		button_element_base::on_reset_text(state);
		set_button_text(state, text::produce_simple_string(state, "vanilla_budget_balance"));
	}
	void on_update(sys::state& state) noexcept override {
		disabled = !command::can_balance_budget(state, state.local_player_nation);
	}
	void button_action(sys::state& state) noexcept override {
		command::balance_budget(state, state.local_player_nation);
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		text::add_line(state, contents, "vanilla_budget_balance_tip");
		text::add_line_break_to_layout(state, contents);
		text::add_line(state, contents, "vanilla_budget_how_it_works");
	}
};
// covers page 1 while page 2 is shown, so taps and tooltips don't reach the elements below
class budget_page_blocker : public element_base {
public:
	message_result test_mouse(sys::state& state, int32_t x, int32_t y, mouse_probe_type type) noexcept override {
		return message_result::consumed;
	}
	void render(sys::state& state, int32_t x, int32_t y) noexcept override { }
};
// draws one piece of a vanilla graphic (source rectangle in texture pixels), transparency included
class budget_art_piece : public element_base {
public:
	dcon::gfx_object_id gfx{};
	float src_x = 0.0f;
	float src_y = 0.0f;
	float src_w = 0.0f;
	float src_h = 0.0f;
	void render(sys::state& state, int32_t x, int32_t y) noexcept override {
		if(!gfx)
			return;
		auto& gfx_def = state.ui_defs.gfx[gfx];
		if(!gfx_def.primary_texture_handle)
			return;
		auto handle = ogl::get_texture_handle(state, gfx_def.primary_texture_handle, gfx_def.is_partially_transparent());
		auto const& tex = state.open_gl.asset_textures[gfx_def.primary_texture_handle];
		if(!handle || tex.size_x <= 0 || tex.size_y <= 0)
			return;
		float const tw = float(tex.size_x);
		float const th = float(tex.size_y);
		float sy = src_y / th;
		float sh = src_h / th;
		if(gfx_def.is_vertically_flipped()) {
			sy = 1.0f - sy;
			sh = -sh;
		}
		ogl::render_subrect_alpha(state, float(x), float(y), float(base_data.size.x), float(base_data.size.y), src_x / tw, sy, src_w / tw, sh, handle);
	}
};
// page 2 totals: daily spending of the page's settings, or (Net) what they add to the daily balance
template<bool Net>
class budget_page2_total_text : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto const& d = vbudget::details(state);
		float const spending = float(d.domestic_investments.actual_spending + d.overseas_penalty.actual_spending
			+ d.subsidy.actual_spending + d.stockpile.actual_spending);
		if constexpr(Net)
			set_text(state, text::format_money(economy::estimate_tariff_export_income(state, state.local_player_nation) - spending));
		else
			set_text(state, text::format_money(spending));
	}
};

class budget_window : public window_element_base {
private:
	budget_take_loan_window* budget_take_loan_win = nullptr;
	budget_repay_loan_window* budget_repay_loan_win = nullptr;
	element_base* page2 = nullptr;
	element_base* close_btn = nullptr;
	dcon::gui_def_id main_bg_def{};
	dcon::gui_def_id take_loan_def{};
	// vanilla definitions page 2 borrows its look from
	dcon::gui_def_id bg_budget_def{};
	dcon::gui_def_id daily_expenses_def{};
	dcon::gui_def_id ind_sub_desc_def{};
	dcon::gui_def_id ind_sub_val_def{};
	dcon::gui_def_id total_exp_def{};
	dcon::gui_def_id section_desc_def{};
	dcon::gui_def_id exp_val_def{};
	dcon::gui_def_id gold_icon_def{};
	dcon::gui_def_id construction_icon_def{};
	dcon::gui_def_id admin_icon_def{};
	dcon::gui_def_id ind_sup_icon_def{};
	dcon::gui_def_id nat_stock_icon_def{};
	dcon::gui_def_id tariff_icon_def{};

public:
	void on_create(sys::state& state) noexcept override {
		window_element_base::on_create(state);

		auto win1337 = make_element_by_type<budget_take_loan_window>(state, state.ui_state.defs_by_name.find(state.lookup_key("take_loan_window"))->second.definition);
		budget_take_loan_win = win1337.get();
		win1337->base_data.position.y -= 66; // Nudge >w<
		win1337->set_visible(state, false);
		add_child_to_front(std::move(win1337));

		auto win101 = make_element_by_type<budget_repay_loan_window>(state, state.ui_state.defs_by_name.find(state.lookup_key("repay_loan_window"))->second.definition);
		budget_repay_loan_win = win101.get();
		win101->base_data.position.y -= 66; // Nudge >w<
		win101->set_visible(state, false);
		add_child_to_front(std::move(win101));

		// debt is automatic (vanilla-style), so no debt toggle

		// page 1 stays vanilla; the Alice-only settings live on a second page, drawn with the vanilla
		// expenses panel artwork (from bg_budget) so it reads as a continuation of the budget screen
		auto def_of = [&](std::string_view n) {
			auto it = state.ui_state.defs_by_name.find(state.lookup_key(n));
			return it != state.ui_state.defs_by_name.end() ? it->second.definition : dcon::gui_def_id{};
		};

		// page switch: a thin vanilla button in the empty bottom-left corner of the income panel
		constexpr xy_pair page_button_pos{ 52, 332 };
		if(take_loan_def) {
			auto more = make_element_by_type<budget_page_button>(state, take_loan_def);
			more->base_data.position = page_button_pos;
			more->to_page2 = true;
			more->set_label(state, "vanilla_budget_more_options");
			auto const more_width = more->base_data.size.x;
			add_child_to_front(std::move(more));
			// beside it: one tap sets taxes and spending the way the AI would
			auto balance = make_element_by_type<budget_balance_button>(state, take_loan_def);
			balance->base_data.position = xy_pair{ int16_t(page_button_pos.x + more_width + 6), page_button_pos.y };
			balance->set_button_text(state, text::produce_simple_string(state, "vanilla_budget_balance"));
			add_child_to_front(std::move(balance));
		}

		auto pg = std::make_unique<container_base>();
		pg->base_data.position = xy_pair{ 0, 0 };
		pg->base_data.size = base_data.size;
		if(main_bg_def) // a fresh sheet of the window's paper over page 1
			pg->add_child_to_back(make_element_by_type<image_element_base>(state, main_bg_def));
		{
			auto blocker = std::make_unique<budget_page_blocker>();
			blocker->base_data.position = xy_pair{ 0, 0 };
			blocker->base_data.size = base_data.size;
			pg->add_child_to_front(std::move(blocker));
		}

		// Page 2 fills the window with the vanilla expenses panel (bg_budget texture x 490..988), cut into pieces: the
		// frame, icons, value tags and totals keep their size, the plain middle stretches sideways, and the extra
		// height goes into the paper between the sections (filled with the panel's own plain paper).
		// All source coordinates below are panel-local: texture x minus 490.
		constexpr float tex_x = 490.0f;
		constexpr float col_l = 6.0f, col_m = 150.0f, col_r = 325.0f, col_end = 496.0f; // left | stretched | right
		constexpr float inner_l = 10.0f, inner_r = 490.0f;                              // inside the frame edges
		constexpr float paper_x0 = 30.0f, paper_y0 = 424.0f, paper_x1 = 320.0f, paper_y1 = 443.0f; // flat paper patch
		struct band {
			float y0, y1;
			int32_t kind; // 0 = kept, 1 = gap between sections, 2 = bottom row
		};
		constexpr band bands[] = { { 0, 147, 0 }, { 147, 150, 1 }, { 150, 203, 0 }, { 203, 206, 1 }, { 206, 258, 0 }, { 258, 261, 1 },
			{ 261, 339, 0 }, { 339, 342, 1 }, { 342, 422, 0 }, { 422, 424, 2 }, { 424, 452, 0 } };
		constexpr float src_h = 452.0f;
		float const dst_x = 24.0f;
		float const dst_w = float(base_data.size.x) - 44.0f;
		constexpr float dst_y = 9.0f;
		constexpr float dst_h = 616.0f;
		constexpr float bottom_extra = 30.0f;
		float const gap_extra = std::max(0.0f, (dst_h - src_h - bottom_extra) / 4.0f);
		float const mid_w = dst_w - (col_m - col_l) - (col_end - col_r);

		auto band_h = [&](band const& b) {
			return (b.y1 - b.y0) + (b.kind == 1 ? gap_extra : (b.kind == 2 ? bottom_extra : 0.0f));
		};
		auto map_x = [&](float sx) {
			if(sx < col_m)
				return dst_x + (sx - col_l);
			if(sx < col_r)
				return dst_x + (col_m - col_l) + (sx - col_m) * mid_w / (col_r - col_m);
			return dst_x + (col_m - col_l) + mid_w + (sx - col_r);
		};
		auto map_y = [&](float sy) {
			float y = dst_y;
			for(auto const& b : bands) {
				if(sy < b.y1)
					return y + (sy - b.y0) * band_h(b) / (b.y1 - b.y0);
				y += band_h(b);
			}
			return y;
		};

		dcon::gfx_object_id const art_gfx = bg_budget_def ? state.ui_defs.gui[bg_budget_def].data.image.gfx_object : dcon::gfx_object_id{};
		auto art = [&](float sx0, float sy0, float sx1, float sy1, float dx0, float dy0, float dx1, float dy1) {
			auto x0 = int16_t(std::lround(dx0)), y0 = int16_t(std::lround(dy0));
			auto x1 = int16_t(std::lround(dx1)), y1 = int16_t(std::lround(dy1));
			if(!art_gfx || x1 <= x0 || y1 <= y0)
				return;
			auto piece = std::make_unique<budget_art_piece>();
			piece->gfx = art_gfx;
			piece->src_x = tex_x + sx0;
			piece->src_y = sy0;
			piece->src_w = sx1 - sx0;
			piece->src_h = sy1 - sy0;
			piece->base_data.position = xy_pair{ x0, y0 };
			piece->base_data.size = xy_pair{ int16_t(x1 - x0), int16_t(y1 - y0) };
			pg->add_child_to_front(std::move(piece));
		};
		for(auto const& b : bands) {
			float const y0 = map_y(b.y0);
			float const y1 = y0 + band_h(b);
			if(b.kind == 0) {
				art(col_l, b.y0, col_m, b.y1, map_x(col_l), y0, map_x(col_m), y1);
				art(col_m, b.y0, col_r, b.y1, map_x(col_m), y0, map_x(col_r), y1);
				art(col_r, b.y0, col_end, b.y1, map_x(col_r), y0, dst_x + dst_w, y1);
			} else {
				// frame edges stretched down, the inside tiled with flat paper
				art(col_l, b.y0, inner_l, b.y1, map_x(col_l), y0, map_x(inner_l), y1);
				art(inner_r, b.y0, col_end, b.y1, map_x(inner_r), y0, dst_x + dst_w, y1);
				for(float x = map_x(inner_l); x < map_x(inner_r); x += (paper_x1 - paper_x0)) {
					float const w = std::min(paper_x1 - paper_x0, map_x(inner_r) - x);
					art(paper_x0, paper_y0, paper_x0 + w, paper_y1, x, y0, x + w, y1);
				}
			}
		}

		auto place = [&](std::unique_ptr<element_base> e, float x, float y) {
			if(!e)
				return;
			e->base_data.position = xy_pair{ int16_t(std::lround(x)), int16_t(std::lround(y)) };
			pg->add_child_to_front(std::move(e));
		};
		auto text_at = [&](dcon::gui_def_id d, std::string_view key, float x, float y) {
			if(!d)
				return;
			auto t = make_element_by_type<simple_text_element_base>(state, d);
			t->set_text(state, text::produce_simple_string(state, key));
			place(std::move(t), x, y);
		};
		auto icon_at = [&](dcon::gui_def_id d, float x, float y) {
			if(d)
				place(make_element_by_type<image_element_base>(state, d), x, y);
		};

		// title bar (centred, like vanilla's "daily expenses") and the summary row
		if(daily_expenses_def) {
			auto t = make_element_by_type<simple_text_element_base>(state, daily_expenses_def);
			t->set_text(state, text::produce_simple_string(state, "vanilla_budget_page2_title"));
			auto const w = float(t->base_data.size.x);
			place(std::move(t), dst_x + (dst_w - w) / 2.0f, map_y(15));
		}
		icon_at(gold_icon_def, map_x(25), map_y(37));
		text_at(ind_sub_desc_def, "vanilla_budget_page2_spending", map_x(64), map_y(43));
		if(ind_sub_val_def)
			place(make_element_by_type<budget_page2_total_text<false>>(state, ind_sub_val_def), map_x(402), map_y(45));
		if(total_exp_def) { // the big tag at the bottom: what this page adds to (or takes from) the treasury each day
			auto t = make_element_by_type<budget_page2_total_text<true>>(state, total_exp_def);
			auto const w = float(t->base_data.size.x);
			place(std::move(t), map_x(245 + w) - w, map_y(428)); // keeps its right edge inside the tag
		}

		// the five sections: strip tops in the artwork, tall or short like vanilla's
		struct section {
			float strip;
			bool tall;
		};
		constexpr section sections[5] = { { 70, true }, { 151, false }, { 207, false }, { 262, true }, { 343, true } };
		float const slider_x = map_x(147);
		auto const slider_w = int16_t(std::lround(map_x(402) - 24.0f - slider_x)); // up to the value tag
		auto wide = [&](auto ptr) -> std::unique_ptr<element_base> {
			ptr->set_total_width(state, slider_w);
			return ptr;
		};
		int32_t next = 0;
		auto add_row = [&](dcon::gui_def_id icon, std::string_view label_key, dcon::gui_def_id label_def_fallback, std::unique_ptr<element_base> slider, std::unique_ptr<element_base> value) {
			if(next >= 5)
				return;
			auto const& sec = sections[next++];
			float const strip_y = map_y(sec.strip);
			float const inner = sec.tall ? 36.0f : 24.0f; // slider and value line, as in vanilla
			icon_at(icon, map_x(25), strip_y - 7.0f);
			if(section_desc_def)
				text_at(section_desc_def, label_key, map_x(64), strip_y + 1.0f);
			else if(label_def_fallback)
				text_at(label_def_fallback, label_key, map_x(64), strip_y + 1.0f);
			place(std::move(slider), slider_x, strip_y + inner);
			place(std::move(value), map_x(407), strip_y + inner);
		};
		auto value_def = [&](std::string_view alice_def) { return exp_val_def ? exp_val_def : def_of(alice_def); };

		if(def_of("alice_domestic_investment_slider")) {
			add_row(construction_icon_def, "vanilla_budget_domestic_investment", def_of("alice_domestic_investment_label"),
				wide(make_element_by_type<domestic_investment_slider>(state, def_of("alice_domestic_investment_slider"))),
				make_element_by_type<domestic_investment_estimated_text>(state, value_def("alice_domestic_investment_value")));
		}
		if(def_of("alice_overseas_maintenance_slider")) {
			add_row(admin_icon_def, "BUDGET_OVERSEAS", def_of("alice_overseas_maintenance_label"),
				wide(make_element_by_type<overseas_maintenance_slider>(state, def_of("alice_overseas_maintenance_slider"))),
				make_element_by_type<overseas_maintenance_estimated_text>(state, value_def("alice_overseas_maintenance_value")));
		}
		if(def_of("alice_tariffs_export_slider")) {
			add_row(ind_sup_icon_def, "BUDGET_INDUSTRIAL_SUBSIDIES", def_of("alice_subsidies_label"),
				wide(make_element_by_type<budget_extra_slider<budget_slider_target::subsidies>>(state, def_of("alice_subsidies_slider"))),
				make_element_by_type<budget_extra_value_text<budget_slider_target::subsidies>>(state, value_def("alice_subsidies_value")));
			add_row(nat_stock_icon_def, "BUDGET_NATIONAL_STOCKPILE", def_of("alice_stockpile_spending_label"),
				wide(make_element_by_type<budget_extra_slider<budget_slider_target::stockpile_filling>>(state, def_of("alice_stockpile_spending_slider"))),
				make_element_by_type<budget_extra_value_text<budget_slider_target::stockpile_filling>>(state, value_def("alice_stockpile_spending_value")));
			add_row(tariff_icon_def, "alice_budget_tariffs_export", def_of("alice_tariffs_export_label"),
				wide(make_element_by_type<budget_extra_slider<budget_slider_target::tariffs_export>>(state, def_of("alice_tariffs_export_slider"))),
				make_element_by_type<budget_extra_value_text<budget_slider_target::tariffs_export>>(state, value_def("alice_tariffs_export_value")));
		}

		if(take_loan_def) { // in the panel's bottom row, left of the total tag
			auto back = make_element_by_type<budget_page_button>(state, take_loan_def);
			float const row_y = map_y(422);
			float const row_h = (424.0f - 422.0f) + bottom_extra;
			back->base_data.position = xy_pair{ int16_t(std::lround(map_x(30))), int16_t(std::lround(row_y + (row_h - float(back->base_data.size.y)) / 2.0f + 1.0f)) };
			back->to_page2 = false;
			back->set_label(state, "vanilla_budget_back");
			pg->add_child_to_front(std::move(back));
		}

		page2 = pg.get();
		pg->set_visible(state, false);
		add_child_to_front(std::move(pg));
		if(close_btn)
			move_child_to_front(close_btn);

		set_visible(state, false);
	}

	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override {
		{
			struct { std::string_view n; dcon::gui_def_id* d; } const wanted[] = {
				{ "bg_budget", &bg_budget_def }, { "daily_expenses", &daily_expenses_def }, { "ind_sub_desc", &ind_sub_desc_def },
				{ "ind_sub_val", &ind_sub_val_def }, { "total_exp", &total_exp_def }, { "education_desc", &section_desc_def },
				{ "exp_val_0", &exp_val_def }, { "icon_3", &gold_icon_def }, { "nat_stock_construction_icon", &construction_icon_def },
				{ "icon_8", &admin_icon_def }, { "icon_6", &ind_sup_icon_def }, { "icon_5", &nat_stock_icon_def }, { "icon_11", &tariff_icon_def } };
			for(auto const& w : wanted) {
				if(name == w.n)
					*w.d = id;
			}
		}
		if(name == "main_bg") {
			main_bg_def = id;
			return make_element_by_type<image_element_base>(state, id);
		} else if(name == "bg_budget") {
			return make_element_by_type<opaque_element_base>(state, id);
		} else if(name == "tariff_mid") { // vanilla centre mark: 0% on the tariff slider
			return make_element_by_type<image_element_base>(state, id);
		} else if(name == "close_button") {
			auto ptr = make_element_by_type<generic_close_button>(state, id);
			close_btn = ptr.get();
			return ptr;
		} else if(name == "tariffs_percent") {
			auto ptr = make_element_by_type<budget_tariff_percentage_text>(state, id);
			ptr->base_data.position.x += int16_t(10); //nudge
			return ptr;
		} else if(name == "total_funds_val") {
			return make_element_by_type<nation_budget_funds_text>(state, id);
		} else if(name == "national_bank_val") {
			return make_element_by_type<nation_budget_bank_text>(state, id);
		} else if(name == "debt_val") {
			return make_element_by_type<nation_budget_debt_text>(state, id);
		} else if(name == "interest_val") {
			return make_element_by_type<nation_budget_interest_text>(state, id);
		} else if(name == "tab_takenloans") {
			return make_element_by_type<debt_tab_button<false>>(state, id);
		} else if(name == "tab_givenloans") {
			return make_element_by_type<debt_tab_button<true>>(state, id);
		} else if(name == "take_loan") {
			take_loan_def = id; // its thin button look is reused for the page buttons
			return make_element_by_type<budget_take_loan_button>(state, id);
		} else if(name == "repay_loan") {
			return make_element_by_type<budget_repay_loan_button>(state, id);
		} else if(name == "gunboat_alert") {
			return make_element_by_type<invisible_element>(state, id);
		} else if(name == "chart_debt") {
			return make_element_by_type<debt_piechart>(state, id);
		} else if(name == "debt_listbox") {
			return make_element_by_type<debt_listbox>(state, id);
		} else if(name == "chart_0") {
			return make_element_by_type<satisfaction_graph<culture::pop_strata::poor>>(state, id);
		} else if(name == "chart_1") {
			return make_element_by_type<satisfaction_graph<culture::pop_strata::middle>>(state, id);
		} else if(name == "chart_2") {
			return make_element_by_type<satisfaction_graph<culture::pop_strata::rich>>(state, id);
		} else if(name == "overlay_0" || name == "overlay_1" || name == "overlay_2") {
			return make_element_by_type<invisible_element>(state, id);
		} else if(name == "nat_stock_val") {
			auto ptr = make_element_by_type<budget_actual_stockpile_spending_text>(state, id);
			ptr->expense = true;
			return ptr;
		} else if(name == "nat_stock_est") {
			auto ptr = make_element_by_type<budget_estimated_stockpile_spending_text>(state, id);
			ptr->expense = true;
			return ptr;
		} else if(name == "mil_cost_val") {
			auto ptr = make_element_by_type<budget_military_spending_text>(state, id);
			ptr->expense = true;
			return ptr;
		} else if(name == "overseas_cost_val") {
			auto ptr = make_element_by_type<budget_overseas_spending_text>(state, id);
			ptr->expense = true;
			return ptr;
		} else if(name == "tariff_val") {
			return make_element_by_type<budget_tariff_income_text>(state, id);
		} else if(name == "gold_inc") {
			return make_element_by_type<nation_gold_income_text>(state, id);
		} else if(name == "tax_0_inc") {
			return make_element_by_type<budget_stratified_tax_income_text<culture::pop_strata::poor, budget_slider_target::poor_tax>>( state, id);
		} else if(name == "tax_1_inc") {
			return make_element_by_type<budget_stratified_tax_income_text<culture::pop_strata::middle, budget_slider_target::middle_tax>>(state, id);
		} else if(name == "tax_2_inc") {
			return make_element_by_type<budget_stratified_tax_income_text<culture::pop_strata::rich, budget_slider_target::rich_tax>>( state, id);
		} else if(name == "exp_val_0") {
			auto ptr = make_element_by_type<budget_expenditure_text<culture::income_type::education, budget_slider_target::education>>( state, id);
			ptr->expense = true;
			return ptr;
		} else if(name == "exp_val_1") {
			auto ptr = make_element_by_type<budget_expenditure_text<culture::income_type::administration, budget_slider_target::admin>>(state, id);
			ptr->expense = true;
			return ptr;
		} else if(name == "exp_val_2") {
			auto ptr = make_element_by_type<budget_social_spending_text>(state, id);
			ptr->expense = true;
			return ptr;
		} else if(name == "exp_val_3") {
			auto ptr = make_element_by_type<budget_expenditure_text<culture::income_type::military, budget_slider_target::military>>(state, id);
			ptr->expense = true;
			return ptr;
		} else if(name == "admin_efficiency") {
			return make_element_by_type<nation_administrative_efficiency_text>(state, id);
		} else if(name == "interest_val") {
			return make_element_by_type<nation_loan_spending_text>(state, id);
		} else if(name == "ind_sub_val") {
			return make_element_by_type<nation_subsidy_spending_text>(state, id);
		} else if(name == "diplomatic_balance") {
			return make_element_by_type<nation_diplomatic_balance_text>(state, id);
		} else if(name == "total_inc") {
			return make_element_by_type<budget_income_projection_text>(state, id);
		} else if(name == "total_exp") {
			auto ptr = make_element_by_type<budget_expenditure_projection_text>(state, id);
			ptr->expense = true;
			return ptr;
		} else if(name == "balance") {
			return make_element_by_type<budget_balance_projection_text>(state, id);
		} else if(name == "tax_0_slider") {
			return make_element_by_type<budget_poor_tax_slider>(state, id);
		} else if(name == "tax_1_slider") {
			return make_element_by_type<budget_middle_tax_slider>(state, id);
		} else if(name == "tax_2_slider") {
			return make_element_by_type<budget_rich_tax_slider>(state, id);
		} else if(name == "land_stockpile_slider") {
			return make_element_by_type<budget_army_stockpile_slider>(state, id);
		} else if(name == "naval_stockpile_slider") {
			return make_element_by_type<budget_navy_stockpile_slider>(state, id);
		} else if(name == "projects_stockpile_slider") {
			return make_element_by_type<budget_construction_stockpile_slider>(state, id);
		} else if(name == "exp_0_slider") {
			return make_element_by_type<budget_education_slider>(state, id);
		} else if(name == "exp_1_slider") {
			return make_element_by_type<budget_administration_slider>(state, id);
		} else if(name == "exp_2_slider") {
			return make_element_by_type<budget_social_spending_slider>(state, id);
		} else if(name == "exp_3_slider") {
			return make_element_by_type<budget_military_spending_slider>(state, id);
		} else if(name == "tariff_slider") {
			return make_element_by_type<budget_tariff_slider>(state, id);
		} else if(name == "take_loan") {
			return make_element_by_type<budget_take_loan_button>(state, id);
		} else if(name == "repay_loan") {
			return make_element_by_type<budget_repay_loan_button>(state, id);
		} else if(name == "tax_0_pops") {
			return make_element_by_type<budget_pop_tax_list<culture::pop_strata::poor>>(state, id);
		} else if(name == "tax_1_pops") {
			return make_element_by_type<budget_pop_tax_list<culture::pop_strata::middle>>(state, id);
		} else if(name == "tax_2_pops") {
			return make_element_by_type<budget_pop_tax_list<culture::pop_strata::rich>>(state, id);
		} else if(name == "exp_0_pops") {
			return make_element_by_type<budget_small_pop_income_list<culture::income_type::education>>(state, id);
		} else if(name == "exp_1_pops") {
			return make_element_by_type<budget_small_pop_income_list<culture::income_type::administration>>(state, id);
			// } else if(name == "exp_2_pops") {   // intentionally unused
			// 	return make_element_by_type<budget_pop_income_list<culture::income_type::reforms>>(state, id);
		} else if(name == "exp_3_pops") {
			return make_element_by_type<budget_pop_income_list<culture::income_type::military>>(state, id);
		} else {
			return nullptr;
		}
	}

	message_result get(sys::state& state, Cyto::Any& payload) noexcept override {
		if(payload.holds_type<dcon::nation_id>()) {
			payload.emplace<dcon::nation_id>(state.local_player_nation);
			return message_result::consumed;
		}
		//=====================================================================
		else if(payload.holds_type<element_selection_wrapper<bool>>()) {
			bool type = any_cast<element_selection_wrapper<bool>>(payload).data;
			if(type) { // Take Loan Win.
				budget_take_loan_win->set_visible(state, true);
				move_child_to_front(budget_take_loan_win);
			} else { // Repay Loan Win.
				budget_repay_loan_win->set_visible(state, true);
				move_child_to_front(budget_repay_loan_win);
			}
			return message_result::consumed;
		} else if(payload.holds_type<budget_slider_signal>()) {
			impl_set(state, payload);
		} else if(payload.holds_type<budget_page_toggle>()) {
			if(page2) {
				page2->set_visible(state, any_cast<budget_page_toggle>(payload).page2);
				if(close_btn)
					move_child_to_front(close_btn);
				impl_on_update(state);
			}
			return message_result::consumed;
		}

		return message_result::unseen;
	}
};

} // namespace ui
