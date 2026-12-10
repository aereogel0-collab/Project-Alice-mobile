#include "custom_nations.hpp"
#include "system_state.hpp"
#include "nations.hpp"
#include "politics.hpp"
#include "province.hpp"
#include "map_modes.hpp"
#include "texture.hpp"
#include "text.hpp"
#include "demographics.hpp"
#include "place_names.hpp"

namespace nations::custom {

bool is_custom_tag(uint32_t identifying_int) {
	return char((identifying_int >> 16) & 0xFF) == tag_marker;
}
bool is_custom(sys::state& state, dcon::national_identity_id id) {
	return id && is_custom_tag(state.world.national_identity_get_identifying_int(id));
}

sys::custom_nation_design const* design_of(sys::state& state, dcon::national_identity_id id) {
	if(!is_custom(state, id))
		return nullptr;
	auto holder = state.world.national_identity_get_nation_from_identity_holder(id);
	if(!holder)
		return nullptr;
	auto const& d = state.world.nation_get_custom_design(holder);
	return d.in_use ? &d : nullptr;
}

sys::custom_flag_design const* flag_of(sys::state& state, dcon::national_identity_id id) {
	if(!design_of(state, id))
		return nullptr;
	auto const& f = state.world.nation_get_custom_flag(state.world.national_identity_get_nation_from_identity_holder(id));
	return (f.mode == 1 || f.mode == 2) ? &f : nullptr;
}

// a custom identity whose nation holds no land
dcon::national_identity_id free_identity(sys::state& state) {
	for(auto id : state.world.in_national_identity) {
		if(!is_custom_tag(id.get_identifying_int()))
			continue;
		auto holder = id.get_nation_from_identity_holder();
		if(!holder || holder.get_owned_province_count() == 0)
			return id.id;
	}
	return dcon::national_identity_id{};
}

dcon::political_party_id party_of_ideology(sys::state& state, dcon::national_identity_id ident, dcon::ideology_id ideology) {
	auto start = state.world.national_identity_get_political_party_first(ident).id.index();
	auto end = start + state.world.national_identity_get_political_party_count(ident);
	for(int32_t i = start; i < end; i++) {
		auto pid = dcon::political_party_id(dcon::political_party_id::value_base_t(i));
		if(state.world.political_party_get_ideology(pid) == ideology)
			return pid;
	}
	return dcon::political_party_id{};
}

bool party_available(sys::state& state, dcon::political_party_id p) {
	if(!p)
		return false;
	auto start_date = state.world.political_party_get_start_date(p);
	auto end_date = state.world.political_party_get_end_date(p);
	return (!start_date || start_date <= state.current_date) && (!end_date || end_date > state.current_date);
}

// ideologies the custom satellite can start with: its party for that ideology exists today, and the ideology is already
// in the game (socialism, communism, fascism and the like only once they have appeared)
std::vector<dcon::ideology_id> available_ideologies(sys::state& state) {
	std::vector<dcon::ideology_id> result;
	dcon::national_identity_id any_custom{};
	for(auto id : state.world.in_national_identity) {
		if(is_custom_tag(id.get_identifying_int())) {
			any_custom = id.id;
			break;
		}
	}
	if(!any_custom)
		return result;
	std::vector<dcon::ideology_id> not_yet;
	for(auto ideo : state.world.in_ideology) {
		if(party_available(state, party_of_ideology(state, any_custom, ideo.id)))
			(ideo.get_enabled() ? result : not_yet).push_back(ideo.id);
	}
	if(result.empty()) // never leaves the satellite without a party
		return not_yet;
	return result;
}

bool province_can_go(sys::state& state, dcon::nation_id source, dcon::province_id p) {
	return p && state.world.province_get_nation_from_province_ownership(p) == source
		&& state.world.province_get_nation_from_province_control(p) == source
		&& state.world.nation_get_capital(source) != p;
}

bool can_release(sys::state& state, dcon::nation_id source, release_data const& data) {
	if(!state.current_scene.game_in_progress)
		return false;
	if(!source || state.world.nation_get_owned_province_count(source) == 0)
		return false;
	if(state.world.nation_get_is_at_war(source))
		return false;
	if(data.province_count == 0 || data.province_count > max_provinces)
		return false;
	if(get_name(data.design).empty())
		return false;
	if(!free_identity(state))
		return false;
	if(!data.ruling_ideology || !state.world.ideology_is_valid(data.ruling_ideology))
		return false;
	for(uint32_t i = 0; i < data.province_count; ++i) {
		if(!province_can_go(state, source, data.provinces[i]))
			return false;
		for(uint32_t j = 0; j < i; ++j) {
			if(data.provinces[j] == data.provinces[i])
				return false;
		}
	}
	return true;
}

void execute_release(sys::state& state, dcon::nation_id source, release_data const& data) {
	if(!can_release(state, source, data))
		return;
	auto ident = free_identity(state);

	// the new country's culture and religion are those of most people in the land it gets
	std::vector<float> culture_size(state.world.culture_size(), 0.0f);
	std::vector<float> religion_size(state.world.religion_size(), 0.0f);
	dcon::province_id largest{};
	float largest_pop = -1.0f;
	for(uint32_t i = 0; i < data.province_count; ++i) {
		auto p = data.provinces[i];
		for(auto pl : state.world.province_get_pop_location(p)) {
			auto pop = pl.get_pop();
			if(auto c = pop.get_culture(); c)
				culture_size[c.id.index()] += pop.get_size();
			if(auto r = pop.get_religion(); r)
				religion_size[r.id.index()] += pop.get_size();
		}
		auto total = state.world.province_get_demographics(p, demographics::total);
		if(total > largest_pop) {
			largest_pop = total;
			largest = p;
		}
	}
	auto best = [](std::vector<float> const& v) {
		int32_t b = -1;
		for(int32_t i = 0; i < int32_t(v.size()); ++i) {
			if(v[i] > 0.0f && (b < 0 || v[i] > v[b]))
				b = i;
		}
		return b;
	};
	auto c = best(culture_size);
	auto r = best(religion_size);
	state.world.national_identity_set_primary_culture(ident, c >= 0 ? dcon::culture_id(dcon::culture_id::value_base_t(c)) : state.world.nation_get_primary_culture(source).id);
	state.world.national_identity_set_religion(ident, r >= 0 ? dcon::religion_id(dcon::religion_id::value_base_t(r)) : state.world.nation_get_religion(source).id);
	state.world.national_identity_set_capital(ident, largest);
	state.world.national_identity_set_color(ident, data.design.map_color);
	for(auto g : state.world.in_government_type)
		state.world.national_identity_set_government_color(ident, g, data.design.map_color);

	// a fresh start for a reused slot: only the tapped provinces are its cores
	while(true) {
		auto cores = state.world.national_identity_get_core(ident);
		if(cores.begin() == cores.end())
			break;
		state.world.delete_core((*cores.begin()).id);
	}
	for(uint32_t i = 0; i < data.province_count; ++i)
		state.world.try_create_core(data.provinces[i], ident);

	// released like vanilla's "release as vassal"
	nations::liberate_nation_from(state, ident, source);
	auto holder = state.world.national_identity_get_nation_from_identity_holder(ident);
	if(!holder)
		return;
	state.world.force_create_overlord(holder, source);
	state.trade_route_cached_values_out_of_date = true;
	if(state.world.nation_get_is_great_power(source))
		nations::sphere_nation(state, holder, source);
	nations::remove_cores_from_owned(state, holder, state.world.nation_get_identity_from_identity_holder(source));
	auto& inf = state.world.nation_get_infamy(source);
	state.world.nation_set_infamy(source, std::max(0.0f, inf + state.defines.release_nation_infamy));
	nations::adjust_prestige(state, source, state.defines.release_nation_prestige);

	auto design = data.design;
	design.in_use = 1;
	if(design.flag_copy_of) {
		auto copied = dcon::national_identity_id(dcon::national_identity_id::value_base_t(design.flag_copy_of - 1));
		if(!state.world.national_identity_is_valid(copied) || is_custom(state, copied))
			design.flag_copy_of = 0;
	}
	state.world.nation_set_custom_design(holder, design);
	auto flag = data.flag;
	if(flag.mode > 2 || (flag.mode == 2 && !flag.library_flag))
		flag.mode = 0;
	flag.padding = 0;
	state.world.nation_set_custom_flag(holder, flag);

	if(auto party = party_of_ideology(state, ident, data.ruling_ideology); party_available(state, party)) {
		// the inherited government must allow the chosen party; otherwise the closest government that does (same kind
		// of elections first), so the party is not swapped out at once
		auto gov = state.world.nation_get_government_type(holder);
		auto const bits = culture::to_bits(data.ruling_ideology);
		if(gov && (state.world.government_type_get_ideologies_allowed(gov) & bits) == 0) {
			dcon::government_type_id best{};
			int32_t best_score = -1;
			for(auto g : state.world.in_government_type) {
				if((g.get_ideologies_allowed() & bits) == 0)
					continue;
				int32_t score = 1;
				if(g.get_has_elections() == state.world.government_type_get_has_elections(gov))
					score += 2;
				if(g.get_can_appoint_ruling_party() == state.world.government_type_get_can_appoint_ruling_party(gov))
					score += 1;
				if(score > best_score) {
					best_score = score;
					best = g.id;
				}
			}
			if(best)
				politics::change_government_type(state, holder, best);
		}
		politics::set_ruling_party(state, holder, party);
		politics::recalculate_upper_house(state, holder);
	}
	politics::update_displayed_identity(state, holder);

	state.custom_designs_dirty.store(true, std::memory_order::release);
}

void begin_draft(sys::state& state) {
	draft = draft_state{};
	draft.active = true;
	auto& d = draft.data.design;
	// colours that differ from the player's own map colour
	auto const own = state.world.nation_get_color(state.local_player_nation);
	auto distance = [](uint32_t a, uint32_t b) {
		int32_t dr = int32_t(a & 0xFF) - int32_t(b & 0xFF);
		int32_t dg = int32_t((a >> 8) & 0xFF) - int32_t((b >> 8) & 0xFF);
		int32_t db = int32_t((a >> 16) & 0xFF) - int32_t((b >> 16) & 0xFF);
		return dr * dr + dg * dg + db * db;
	};
	uint32_t const start = uint32_t(state.current_date.value) % uint32_t(palette.size());
	d.map_color = palette[start];
	for(uint32_t i = 0; i < palette.size(); ++i) {
		auto c = palette[(start + i) % palette.size()];
		if(distance(c, own) > 90 * 90) {
			d.map_color = c;
			break;
		}
	}
	d.flag_colors[0] = d.map_color;
	d.flag_colors[1] = palette[1]; // white
	d.flag_colors[2] = palette[2]; // blue
	if(d.flag_colors[2] == d.map_color)
		d.flag_colors[2] = palette[3];
	d.flag_pattern = uint8_t(flag_pattern::horizontal_tricolour);
	// starts with the ruling ideology of the player's country when its party exists for satellites
	auto ideologies = available_ideologies(state);
	auto own_ideology = state.world.political_party_get_ideology(state.world.nation_get_ruling_party(state.local_player_nation));
	draft.data.ruling_ideology = ideologies.empty() ? dcon::ideology_id{} : ideologies.front();
	for(auto i : ideologies) {
		if(i == own_ideology)
			draft.data.ruling_ideology = i;
	}
}

bool draft_has_province(dcon::province_id p) {
	for(uint32_t i = 0; i < draft.data.province_count; ++i) {
		if(draft.data.provinces[i] == p)
			return true;
	}
	return false;
}

bool toggle_draft_province(sys::state& state, dcon::province_id p) {
	auto& d = draft.data;
	for(uint32_t i = 0; i < d.province_count; ++i) {
		if(d.provinces[i] == p) {
			d.provinces[i] = d.provinces[d.province_count - 1];
			d.provinces[d.province_count - 1] = dcon::province_id{};
			--d.province_count;
			return true;
		}
	}
	if(!province_can_go(state, state.local_player_nation, p) || d.province_count >= max_provinces)
		return false;
	d.provinces[d.province_count++] = p;
	return true;
}

std::vector<uint32_t> draft_map_colors(sys::state& state) {
	uint32_t province_size = state.world.province_size();
	uint32_t texture_size = province_size + 256 - province_size % 256;
	std::vector<uint32_t> prov_color(texture_size * 2, 0);
	auto dim = [](uint32_t c) {
		return uint32_t(float(c & 0xFF) * 0.45f) | (uint32_t(float((c >> 8) & 0xFF) * 0.45f) << 8)
			| (uint32_t(float((c >> 16) & 0xFF) * 0.45f) << 16);
	};
	auto const player = state.local_player_nation;
	for(auto p : state.world.in_province) {
		if(p.id.index() >= state.province_definitions.first_sea_province.index())
			continue;
		auto owner = p.get_nation_from_province_ownership();
		if(!owner)
			continue;
		auto i = province::to_map_id(p.id);
		uint32_t a = 0, b = 0;
		if(draft.edit_target) {
			if(owner.get_identity_from_identity_holder().id == draft.edit_target)
				a = b = draft.data.design.map_color;
			else if(owner == player)
				a = b = owner.get_color();
			else
				a = b = dim(owner.get_color());
		} else if(owner == player) {
			if(draft_has_province(p.id)) {
				a = b = draft.data.design.map_color;
			} else if(province_can_go(state, player, p.id)) {
				a = b = owner.get_color();
			} else { // capital or occupied: striped, cannot be released
				a = owner.get_color();
				b = dim(a);
			}
		} else {
			a = b = dim(owner.get_color());
		}
		prov_color[i] = a;
		prov_color[i + texture_size] = b;
	}
	return prov_color;
}

void restore_after_load(sys::state& state) {
	for(auto id : state.world.in_national_identity) {
		if(!is_custom_tag(id.get_identifying_int()))
			continue;
		auto holder = id.get_nation_from_identity_holder();
		if(!holder)
			continue;
		auto const& d = state.world.nation_get_custom_design(holder);
		if(!d.in_use)
			continue;
		id.set_color(d.map_color);
		for(auto g : state.world.in_government_type)
			id.set_government_color(g, d.map_color);
		// the identity's culture, religion and capital are scenario data: taken back from the nation
		id.set_primary_culture(holder.get_primary_culture());
		id.set_religion(holder.get_religion());
		id.set_capital(holder.get_capital());
	}
}

bool is_editable_by(sys::state& state, dcon::nation_id source, dcon::national_identity_id id) {
	if(!source || !is_custom(state, id))
		return false;
	auto holder = state.world.national_identity_get_nation_from_identity_holder(id);
	if(!holder || state.world.nation_get_owned_province_count(holder) == 0)
		return false;
	if(!state.world.nation_get_custom_design(holder).in_use)
		return false;
	return state.world.overlord_get_ruler(state.world.nation_get_overlord_as_subject(holder)) == source;
}

bool can_edit(sys::state& state, dcon::nation_id source, edit_data const& data) {
	if(!state.current_scene.game_in_progress)
		return false;
	if(!is_editable_by(state, source, data.target))
		return false;
	return !get_name(data.design).empty();
}

void execute_edit(sys::state& state, dcon::nation_id source, edit_data const& data) {
	if(!can_edit(state, source, data))
		return;
	auto holder = state.world.national_identity_get_nation_from_identity_holder(data.target);
	auto design = state.world.nation_get_custom_design(holder);
	// name, map colour and the pattern/copied flag; nothing else of the saved design changes
	std::memcpy(design.name, data.design.name, sizeof(design.name));
	design.name[sizeof(design.name) - 1] = 0;
	design.map_color = data.design.map_color & 0x00FFFFFF;
	for(uint32_t i = 0; i < 3; ++i)
		design.flag_colors[i] = data.design.flag_colors[i] & 0x00FFFFFF;
	design.flag_pattern = uint8_t(data.design.flag_pattern % uint8_t(flag_pattern::count));
	design.flag_copy_of = data.design.flag_copy_of;
	if(design.flag_copy_of) {
		auto copied = dcon::national_identity_id(dcon::national_identity_id::value_base_t(design.flag_copy_of - 1));
		if(!state.world.national_identity_is_valid(copied) || is_custom(state, copied))
			design.flag_copy_of = 0;
	}
	design.in_use = 1;
	state.world.nation_set_custom_design(holder, design);
	auto flag = data.flag;
	if(flag.mode > 2 || (flag.mode == 2 && !flag.library_flag))
		flag.mode = 0;
	flag.padding = 0;
	state.world.nation_set_custom_flag(holder, flag);

	state.world.national_identity_set_color(data.target, design.map_color);
	for(auto g : state.world.in_government_type)
		state.world.national_identity_set_government_color(data.target, g, design.map_color);
	politics::update_displayed_identity(state, holder);
	state.custom_designs_dirty.store(true, std::memory_order::release);
}

void begin_edit_draft(sys::state& state, dcon::national_identity_id id) {
	draft = draft_state{};
	draft.active = true;
	draft.edit_target = id;
	auto holder = state.world.national_identity_get_nation_from_identity_holder(id);
	draft.data.design = state.world.nation_get_custom_design(holder);
	draft.data.flag = state.world.nation_get_custom_flag(holder);
	draft.data.ruling_ideology = state.world.political_party_get_ideology(state.world.nation_get_ruling_party(holder));
	draft.data.province_count = 0;
}

void apply_designs(sys::state& state) {
	nations::place_names::apply_names(state); // renamed provinces and states
	for(auto id : state.world.in_national_identity) {
		if(!is_custom_tag(id.get_identifying_int()))
			continue;
		auto holder = id.get_nation_from_identity_holder();
		auto const* d = holder ? &state.world.nation_get_custom_design(holder) : nullptr;
		// unused slots read "Custom releasable" rather than their #00 tag wherever a list shows them
		auto const name = (d && d->in_use) ? std::string(get_name(*d)) : text::produce_simple_string(state, "vanilla_custom_title");
		auto const seq = state.add_locale_data_utf8(name);
		state.locale_key_to_text_sequence.insert_or_assign(id.get_name(), seq);
		state.locale_key_to_text_sequence.insert_or_assign(id.get_adjective(), seq);
		ogl::invalidate_flag_textures(state, id.id);
	}
	state.province_ownership_changed.store(true, std::memory_order::release);
	state.game_state_updated.store(true, std::memory_order::release); // windows showing the names
	if(state.current_scene.game_in_progress)
		map_mode::update_map_mode(state);
}

} // namespace nations::custom
