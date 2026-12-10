#pragma once
// Flags for custom satellites drawn from add-on assets the player copies into the game folder:
//
//   alice_extras/flag_editor/divisions/divN_L.png   pattern masks (white on transparent), divisions.txt: "N layers"
//   alice_extras/flag_editor/overlays/overN.png     symbols (white, a few in colour), overlays.txt: "N default-scale"
//   alice_extras/flags/NNNNN.png + index.txt        flag library: "hash<TAB>file<TAB>tag<TAB>variant[<TAB>name<TAB>Spanish
//                                                   name<TAB>1 if the name is the country's]"
//   alice_extras/fonts/*.ttf|otf + index.txt        extra fonts: "file<TAB>name"
//
// (the layout of Age of History 2's flag editor). Nothing here is part of the game state: designs are saved as
// sys::custom_flag_design and turned into pixels on the UI thread.

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
#include "container_types_dcon.hpp"

namespace sys {
struct state;
}

namespace nations::custom_flags {

// flags drawn by the designer: 3x the 68x44 of the asset masks
inline constexpr int32_t design_width = 204;
inline constexpr int32_t design_height = 132;

struct image {
	int32_t w = 0;
	int32_t h = 0;
	std::vector<uint8_t> rgba; // straight alpha
	bool valid() const {
		return w > 0 && h > 0 && rgba.size() == size_t(w) * size_t(h) * 4;
	}
};

struct division_info {
	uint16_t number = 0;
	uint8_t layers = 1; // background + (layers - 1) masks
};
struct symbol_info {
	uint16_t number = 0;
	float scale = 0.5f; // Age of History 2's default: height = scale * picture height / 44 of the flag's height
};
struct library_entry {
	uint32_t hash = 0;
	std::string file;
	std::string tag;
	std::string variant;
	std::string name;         // its name from Age of History 2 (may be empty)
	std::string name_es;      // the same in Spanish (may be empty)
	bool name_is_country = false; // the name is the country's, not this flag's: the variant is added to it
	std::string display;      // filled by refresh_library_names
	std::string search;       // lower-case display + tag
};
struct font_entry {
	std::string file;
	std::string name;
};

struct catalogue {
	bool loaded = false;
	std::vector<division_info> divisions;
	std::vector<symbol_info> symbols;
	std::vector<library_entry> library;
	std::unordered_map<uint32_t, uint32_t> library_by_hash;
	std::vector<font_entry> fonts;
	std::unordered_map<std::string, image> cache; // decoded masks and symbols
	std::string names_locale;                    // language the library names were made in
};

uint32_t name_hash(std::string_view file_name); // FNV-1a, never 0 (same as the pack builder)

// loads the index files once (cheap); the pictures are decoded when first drawn
catalogue& get(sys::state& state);
bool editor_available(sys::state& state);
bool library_available(sys::state& state);

// a mask or symbol picture (cached), or nullptr
image const* division_mask(sys::state& state, uint16_t number, uint32_t layer);
image const* symbol_picture(sys::state& state, uint16_t number);
symbol_info const* find_symbol(sys::state& state, uint16_t number);
division_info const* find_division(sys::state& state, uint16_t number);
// a library flag (not cached), empty if missing
image library_picture(sys::state& state, uint32_t hash);
library_entry const* find_library(sys::state& state, uint32_t hash);
// readable names for the library in the current language: "Germany (Monarchy)", country names from the game where the
// tag is one of its own
void refresh_library_names(sys::state& state);

// draws a designer flag
image compose(sys::state& state, sys::custom_flag_design const& design, int32_t w = design_width, int32_t h = design_height);
// a symbol placed with its default size for the current flag
sys::custom_flag_symbol default_symbol(sys::state& state, uint16_t number, uint32_t color);

// the extra fonts (alice_extras/fonts): file contents or empty
std::vector<char> font_file(sys::state& state, std::string_view file);

} // namespace nations::custom_flags
