#pragma once
// Renaming your own provinces and states (the province window: tap the province or state name). Only what is shown
// changes: the names live in province.custom_names (saved) and replace the localised text of the province's or the
// state's name key on the UI thread, like the custom satellites' names (custom_nations.cpp). Nothing in the game
// logic looks at them.

#include <cstdint>
#include <string_view>
#include "container_types_dcon.hpp"

namespace sys {
struct state;
}

namespace nations::place_names {

struct rename_data {
	dcon::province_id province;
	uint8_t what = 0; // 0: the province, 1: its state
	char name[sys::custom_place_names::name_bytes] = { 0 }; // UTF-8; empty = the usual name again
};

// a state's own name is kept on its first province (the lowest id of the state definition)
dcon::province_id state_anchor(sys::state& state, dcon::province_id p);
bool can_rename(sys::state& state, dcon::nation_id source, rename_data const& data);
void execute_rename(sys::state& state, dcon::nation_id source, rename_data const& data);
// UI thread: the names into the locale text (and the usual ones back where a name was removed)
void apply_names(sys::state& state);
// the name given to a province / its state, empty if none
std::string_view custom_province_name(sys::state& state, dcon::province_id p);
std::string_view custom_state_name(sys::state& state, dcon::province_id p);

} // namespace nations::place_names
