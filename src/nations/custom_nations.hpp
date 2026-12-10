#pragma once
// Player-made satellites: Release nations -> "Custom releasable".
//
// The scenario reserves custom_identity_count spare national identities, tagged #00, #01, ... (a '#' can never
// appear in a real tag), each with one party per ideology. Releasing a custom satellite picks a free one, gives it
// cores on the provinces the player tapped, releases it as a vassal and stores the player's design (name, colours,
// flag) in nation.custom_design, which is saved. The name, colours and flag are (re)applied to the identity on the UI
// thread whenever a design changes or a game is loaded (apply_custom_designs).

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <vector>
#include "container_types_dcon.hpp"

namespace sys {
struct state;
}

namespace nations::custom {

constexpr uint32_t identity_count = 16;
constexpr char tag_marker = '#';
constexpr uint32_t max_provinces = 64; // provinces a single custom release can take

// a palette that reads well both on the map and in flags (0x00BBGGRR, like sys::pack_color)
constexpr uint32_t rgb(uint32_t r, uint32_t g, uint32_t b) {
	return (r & 0xFF) | ((g & 0xFF) << 8) | ((b & 0xFF) << 16);
}
constexpr std::array<uint32_t, 16> palette = {
	rgb(200, 30, 40), rgb(240, 240, 240), rgb(30, 50, 140), rgb(20, 20, 20),
	rgb(240, 200, 40), rgb(30, 120, 50), rgb(110, 30, 120), rgb(90, 170, 220),
	rgb(230, 120, 30), rgb(130, 70, 30), rgb(170, 30, 70), rgb(120, 200, 90),
	rgb(60, 60, 60), rgb(150, 150, 150), rgb(250, 160, 170), rgb(20, 110, 120)
};

// vanilla-looking flag layouts made of rectangles; colour slots 0..2 of the design
enum class flag_pattern : uint8_t {
	horizontal_tricolour,
	vertical_tricolour,
	horizontal_bicolour,
	vertical_bicolour,
	nordic_cross,
	centred_cross,
	wide_band,     // 1:2:1 horizontal bands, like Spain
	canton,        // field with a top-left canton
	border,        // field with a border
	hoist_triangle_steps, // stepped bar at the hoist (rectangle approximation of a hoist triangle)
	count
};
constexpr std::array<std::string_view, size_t(flag_pattern::count)> pattern_names = {
	"Horizontal tricolour", "Vertical tricolour", "Horizontal bicolour", "Vertical bicolour", "Nordic cross",
	"Centred cross", "Wide band", "Canton", "Border", "Hoist bar"
};

struct flag_rect {
	float x0, y0, x1, y1; // fractions of the flag, y grows downwards
	uint8_t slot;         // colour slot 0..2
};

// the rectangles of a pattern, painted in order (later ones on top)
inline std::vector<flag_rect> pattern_rects(flag_pattern p) {
	switch(p) {
	case flag_pattern::horizontal_tricolour:
		return { { 0, 0, 1, 1.0f / 3, 0 }, { 0, 1.0f / 3, 1, 2.0f / 3, 1 }, { 0, 2.0f / 3, 1, 1, 2 } };
	case flag_pattern::vertical_tricolour:
		return { { 0, 0, 1.0f / 3, 1, 0 }, { 1.0f / 3, 0, 2.0f / 3, 1, 1 }, { 2.0f / 3, 0, 1, 1, 2 } };
	case flag_pattern::horizontal_bicolour:
		return { { 0, 0, 1, 0.5f, 0 }, { 0, 0.5f, 1, 1, 1 } };
	case flag_pattern::vertical_bicolour:
		return { { 0, 0, 0.5f, 1, 0 }, { 0.5f, 0, 1, 1, 1 } };
	case flag_pattern::nordic_cross:
		return { { 0, 0, 1, 1, 0 }, { 0.28f, 0, 0.44f, 1, 1 }, { 0, 0.40f, 1, 0.60f, 1 }, { 0.32f, 0, 0.40f, 1, 2 }, { 0, 0.45f, 1, 0.55f, 2 } };
	case flag_pattern::centred_cross:
		return { { 0, 0, 1, 1, 0 }, { 0.42f, 0.15f, 0.58f, 0.85f, 1 }, { 0.25f, 0.40f, 0.75f, 0.60f, 1 } };
	case flag_pattern::wide_band:
		return { { 0, 0, 1, 1, 0 }, { 0, 0.25f, 1, 0.75f, 1 }, { 0.12f, 0.38f, 0.28f, 0.62f, 2 } };
	case flag_pattern::canton:
		return { { 0, 0, 1, 1, 0 }, { 0, 0, 0.45f, 0.5f, 1 }, { 0.15f, 0.15f, 0.30f, 0.35f, 2 } };
	case flag_pattern::border:
		return { { 0, 0, 1, 1, 1 }, { 0.10f, 0.15f, 0.90f, 0.85f, 0 }, { 0.40f, 0.35f, 0.60f, 0.65f, 2 } };
	case flag_pattern::hoist_triangle_steps:
		return { { 0, 0, 1, 0.5f, 1 }, { 0, 0.5f, 1, 1, 2 }, { 0, 0, 0.12f, 1, 0 }, { 0.12f, 0.12f, 0.22f, 0.88f, 0 },
			{ 0.22f, 0.25f, 0.30f, 0.75f, 0 }, { 0.30f, 0.38f, 0.36f, 0.62f, 0 } };
	default:
		return { { 0, 0, 1, 1, 0 } };
	}
}

constexpr int32_t flag_width = 96;
constexpr int32_t flag_height = 64;

// RGBA pixels of a pattern flag, top row first
inline std::vector<uint8_t> paint_flag(sys::custom_nation_design const& d) {
	std::vector<uint8_t> px(size_t(flag_width * flag_height * 4), 255);
	auto pattern = d.flag_pattern < uint8_t(flag_pattern::count) ? flag_pattern(d.flag_pattern) : flag_pattern::horizontal_tricolour;
	for(auto const& r : pattern_rects(pattern)) {
		uint32_t const c = d.flag_colors[r.slot < 3 ? r.slot : 0];
		int32_t const x0 = int32_t(r.x0 * flag_width + 0.5f), x1 = int32_t(r.x1 * flag_width + 0.5f);
		int32_t const y0 = int32_t(r.y0 * flag_height + 0.5f), y1 = int32_t(r.y1 * flag_height + 0.5f);
		for(int32_t y = std::max(0, y0); y < std::min(flag_height, y1); ++y) {
			for(int32_t x = std::max(0, x0); x < std::min(flag_width, x1); ++x) {
				auto* p = &px[size_t((y * flag_width + x) * 4)];
				p[0] = uint8_t(c & 0xFF);
				p[1] = uint8_t((c >> 8) & 0xFF);
				p[2] = uint8_t((c >> 16) & 0xFF);
				p[3] = 255;
			}
		}
	}
	return px;
}

inline void set_name(sys::custom_nation_design& d, std::string_view name) {
	std::memset(d.name, 0, sizeof(d.name));
	// keep whole UTF-8 characters
	size_t n = std::min(name.size(), size_t(sys::custom_nation_design::name_bytes - 1));
	while(n > 0 && n < name.size() && (uint8_t(name[n]) & 0xC0) == 0x80)
		--n;
	std::memcpy(d.name, name.data(), n);
}
inline std::string_view get_name(sys::custom_nation_design const& d) {
	size_t n = 0;
	while(n < sizeof(d.name) && d.name[n] != 0)
		++n;
	return std::string_view(d.name, n);
}

// what a custom release sends over the command queue
struct release_data {
	sys::custom_nation_design design;
	dcon::ideology_id ruling_ideology;
	uint8_t province_count = 0;
	std::array<dcon::province_id, max_provinces> provinces;
	sys::custom_flag_design flag; // designer or library flag (mode 1, 2); mode 0: the pattern/copy in design
};

// changing an existing custom satellite afterwards: only its name, map colour and flag (nothing about land, people,
// party or relations), so the game state around it is untouched
struct edit_data {
	dcon::national_identity_id target;
	sys::custom_nation_design design;
	sys::custom_flag_design flag;
};

bool is_custom_tag(uint32_t identifying_int);
bool is_custom(sys::state& state, dcon::national_identity_id id);
// the saved design of a custom identity's nation, if a satellite was made with it
sys::custom_nation_design const* design_of(sys::state& state, dcon::national_identity_id id);
// its designer or library flag (mode 1 or 2), if it has one
sys::custom_flag_design const* flag_of(sys::state& state, dcon::national_identity_id id);
dcon::national_identity_id free_identity(sys::state& state);
std::vector<dcon::ideology_id> available_ideologies(sys::state& state);
bool province_can_go(sys::state& state, dcon::nation_id source, dcon::province_id p);
bool can_release(sys::state& state, dcon::nation_id source, release_data const& data);
void execute_release(sys::state& state, dcon::nation_id source, release_data const& data);
// a custom satellite of source (alive, made with a design, source its overlord)
bool is_editable_by(sys::state& state, dcon::nation_id source, dcon::national_identity_id id);
bool can_edit(sys::state& state, dcon::nation_id source, edit_data const& data);
void execute_edit(sys::state& state, dcon::nation_id source, edit_data const& data);
// the satellite being designed in the custom release scene (UI thread only)
struct draft_state {
	release_data data;
	bool active = false;
	bool picking_flag = false; // the next map tap copies the flag of the country owning that province
	uint8_t paint_target = 0;  // what a palette tap paints: 0 map colour, 1..3 flag colours
	dcon::national_identity_id edit_target; // editing this existing satellite (name, colour, flag) instead of a new one
};
inline draft_state draft;

// starts a new design for the player's country (UI thread)
void begin_draft(sys::state& state);
// starts editing an existing satellite: its current name, colours and flag (UI thread)
void begin_edit_draft(sys::state& state, dcon::national_identity_id id);
// adds or removes a tapped province (UI thread); returns false if it cannot go to the satellite
bool toggle_draft_province(sys::state& state, dcon::province_id p);
bool draft_has_province(dcon::province_id p);
// map colours of the custom release scene: tapped provinces in the satellite's colour, the rest of the
// player's land in its own colour, foreign land dimmed
std::vector<uint32_t> draft_map_colors(sys::state& state);

// after a load (game state): the identities' map colours from the saved designs
void restore_after_load(sys::state& state);
// UI thread: names and flags of all custom identities from their saved designs
void apply_designs(sys::state& state);

} // namespace nations::custom
