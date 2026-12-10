#include "place_names.hpp"
#include "system_state.hpp"
#include <cstring>
#include <unordered_map>

namespace nations::place_names {

namespace {

std::string_view stored(char const* text, size_t size) {
	return std::string_view(text, strnlen(text, size));
}

// copies a name into a fixed buffer: trimmed, cut at a character boundary, zero terminated
void store(char* dest, size_t size, std::string_view text) {
	while(!text.empty() && (text.front() == ' ' || text.front() == '\t'))
		text.remove_prefix(1);
	while(!text.empty() && (text.back() == ' ' || text.back() == '\t'))
		text.remove_suffix(1);
	size_t n = std::min(text.size(), size - 1);
	while(n > 0 && n < text.size() && (uint8_t(text[n]) & 0xC0) == 0x80)
		--n;
	std::memset(dest, 0, size);
	std::memcpy(dest, text.data(), n);
	for(size_t i = 0; i < n; ++i) { // no control characters
		if(uint8_t(dest[i]) < 0x20)
			dest[i] = ' ';
	}
}

// the localised text each renamed key had before (-1: it had none), to put back when the name is removed. Reset when
// the locale text is reloaded (font or language change), which restores every key anyway.
std::unordered_map<uint32_t, int64_t> originals;
uint32_t originals_generation = ~uint32_t(0);

void set_key(sys::state& state, dcon::text_key key, std::string_view name) {
	if(!key)
		return;
	if(!originals.contains(key.value)) {
		auto it = state.locale_key_to_text_sequence.find(key);
		originals.insert_or_assign(key.value, it != state.locale_key_to_text_sequence.end() ? int64_t(it->second) : int64_t(-1));
	}
	state.locale_key_to_text_sequence.insert_or_assign(key, state.add_locale_data_utf8(name));
}

void restore_key(sys::state& state, dcon::text_key key) {
	auto it = originals.find(key.value);
	if(it == originals.end())
		return;
	if(it->second >= 0)
		state.locale_key_to_text_sequence.insert_or_assign(key, uint32_t(it->second));
	else
		state.locale_key_to_text_sequence.erase(key);
	originals.erase(it);
}

} // namespace

dcon::province_id state_anchor(sys::state& state, dcon::province_id p) {
	auto def = state.world.province_get_state_from_abstract_state_membership(p);
	if(!def)
		return p;
	dcon::province_id best{};
	for(auto m : state.world.state_definition_get_abstract_state_membership(def)) {
		auto q = m.get_province().id;
		if(!best || q.index() < best.index())
			best = q;
	}
	return best ? best : p;
}

std::string_view custom_province_name(sys::state& state, dcon::province_id p) {
	auto const& n = state.world.province_get_custom_names(p);
	return stored(n.province, sizeof(n.province));
}

std::string_view custom_state_name(sys::state& state, dcon::province_id p) {
	auto const& n = state.world.province_get_custom_names(state_anchor(state, p));
	return stored(n.state, sizeof(n.state));
}

bool can_rename(sys::state& state, dcon::nation_id source, rename_data const& data) {
	if(!state.current_scene.game_in_progress || !source)
		return false;
	if(!data.province || !state.world.province_is_valid(data.province) || data.what > 1)
		return false;
	if(data.province.index() >= state.province_definitions.first_sea_province.index())
		return false;
	if(state.world.province_get_nation_from_province_ownership(data.province) != source)
		return false;
	return data.what == 0 || bool(state.world.province_get_state_from_abstract_state_membership(data.province));
}

void execute_rename(sys::state& state, dcon::nation_id source, rename_data const& data) {
	if(!can_rename(state, source, data))
		return;
	auto const name = stored(data.name, sizeof(data.name));
	auto target = data.what == 0 ? data.province : state_anchor(state, data.province);
	auto names = state.world.province_get_custom_names(target);
	if(data.what == 0)
		store(names.province, sizeof(names.province), name);
	else
		store(names.state, sizeof(names.state), name);
	state.world.province_set_custom_names(target, names);
	state.custom_designs_dirty.store(true, std::memory_order::release);
}

void apply_names(sys::state& state) {
	if(originals_generation != state.font_generation) {
		originals.clear();
		originals_generation = state.font_generation;
	}
	for(auto p : state.world.in_province) {
		auto const& n = p.get_custom_names();
		auto const province_name = stored(n.province, sizeof(n.province));
		if(!province_name.empty())
			set_key(state, p.get_name(), province_name);
		else
			restore_key(state, p.get_name());
		// a state's name is on its first province only
		auto def = p.get_state_from_abstract_state_membership();
		if(!def)
			continue;
		auto const state_name = stored(n.state, sizeof(n.state));
		if(!state_name.empty())
			set_key(state, def.get_name(), state_name);
		else if(state_anchor(state, p.id) == p.id)
			restore_key(state, def.get_name());
	}
}

} // namespace nations::place_names
