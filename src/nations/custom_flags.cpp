#include "custom_flags.hpp"
#include "system_state.hpp"
#include "simple_fs.hpp"
#include "nations.hpp"
#include "text.hpp"
#include "custom_nations.hpp"
#undef STB_IMAGE_IMPLEMENTATION // texture.cpp holds the implementation
#include "stb_image.h"
#include <algorithm>
#include <cmath>

namespace nations::custom_flags {

uint32_t name_hash(std::string_view file_name) {
	uint32_t h = 0x811C9DC5u;
	for(unsigned char c : file_name) {
		h ^= c;
		h *= 0x01000193u;
	}
	return h ? h : 1u;
}

namespace {

// alice_extras/<sub>, where sub may name nested folders with '/'
simple_fs::directory extras_dir(sys::state& state, native_string_view sub) {
	auto root = simple_fs::get_root(state.common_fs);
	auto dir = simple_fs::open_directory(root, NATIVE("alice_extras"));
	size_t start = 0;
	while(start < sub.size()) {
		auto end = sub.find(NATIVE('/'), start);
		if(end == native_string_view::npos)
			end = sub.size();
		dir = simple_fs::open_directory(dir, sub.substr(start, end - start));
		start = end + 1;
	}
	return dir;
}

std::string read_text(sys::state& state, native_string_view sub, native_string_view file) {
	auto dir = extras_dir(state, sub);
	auto f = simple_fs::open_file(dir, file);
	if(!f)
		return {};
	auto content = simple_fs::view_contents(*f);
	return std::string(content.data, content.data + content.file_size);
}

template<typename F>
void for_each_line(std::string const& text, F&& f) {
	size_t start = 0;
	while(start < text.size()) {
		auto end = text.find('\n', start);
		if(end == std::string::npos)
			end = text.size();
		auto line = std::string_view(text).substr(start, end - start);
		while(!line.empty() && (line.back() == '\r' || line.back() == ' '))
			line.remove_suffix(1);
		if(!line.empty() && line.front() != '#')
			f(line);
		start = end + 1;
	}
}

std::vector<std::string_view> split(std::string_view line, char sep) {
	std::vector<std::string_view> parts;
	size_t start = 0;
	while(start <= line.size()) {
		auto end = line.find(sep, start);
		if(end == std::string_view::npos)
			end = line.size();
		parts.push_back(line.substr(start, end - start));
		start = end + 1;
	}
	return parts;
}

image decode_png(sys::state& state, native_string_view sub, native_string const& file) {
	image result;
	auto dir = extras_dir(state, sub);
	auto f = simple_fs::open_file(dir, file);
	if(!f)
		return result;
	auto content = simple_fs::view_contents(*f);
	int32_t w = 0, h = 0, channels = 0;
	auto* data = stbi_load_from_memory(reinterpret_cast<uint8_t const*>(content.data), int32_t(content.file_size), &w, &h, &channels, 4);
	if(!data)
		return result;
	result.w = w;
	result.h = h;
	result.rgba.assign(data, data + size_t(w) * size_t(h) * 4);
	stbi_image_free(data);
	return result;
}

// premultiplied bilinear sample of a straight-alpha picture at (u, v) in its pixel space
void sample(image const& img, float u, float v, float out[4]) {
	u -= 0.5f;
	v -= 0.5f;
	int32_t x0 = int32_t(std::floor(u)), y0 = int32_t(std::floor(v));
	float fx = u - float(x0), fy = v - float(y0);
	out[0] = out[1] = out[2] = out[3] = 0.0f;
	for(int32_t j = 0; j < 2; ++j) {
		for(int32_t i = 0; i < 2; ++i) {
			int32_t x = std::clamp(x0 + i, 0, img.w - 1), y = std::clamp(y0 + j, 0, img.h - 1);
			float wgt = (i ? fx : 1.0f - fx) * (j ? fy : 1.0f - fy);
			auto const* p = &img.rgba[(size_t(y) * size_t(img.w) + size_t(x)) * 4];
			float a = float(p[3]) / 255.0f * wgt;
			out[0] += float(p[0]) / 255.0f * a;
			out[1] += float(p[1]) / 255.0f * a;
			out[2] += float(p[2]) / 255.0f * a;
			out[3] += a;
		}
	}
}

// draws a premultiplied colour (r, g, b, a) over the straight-alpha canvas pixel
void blend(uint8_t* dst, float r, float g, float b, float a) {
	if(a <= 0.0f)
		return;
	float const da = float(dst[3]) / 255.0f;
	float const out_a = a + da * (1.0f - a);
	if(out_a <= 0.0f)
		return;
	auto mix = [&](uint8_t d, float s) {
		float v = (s + float(d) / 255.0f * da * (1.0f - a)) / out_a;
		return uint8_t(std::clamp(v * 255.0f + 0.5f, 0.0f, 255.0f));
	};
	dst[0] = mix(dst[0], r);
	dst[1] = mix(dst[1], g);
	dst[2] = mix(dst[2], b);
	dst[3] = uint8_t(std::clamp(out_a * 255.0f + 0.5f, 0.0f, 255.0f));
}

float channel(uint32_t c, int32_t shift) {
	return float((c >> shift) & 0xFF) / 255.0f;
}

} // namespace

catalogue& get(sys::state& state) {
	static catalogue cat;
	if(cat.loaded)
		return cat;
	cat.loaded = true;

	for_each_line(read_text(state, NATIVE("flag_editor"), NATIVE("divisions.txt")), [&](std::string_view line) {
		auto p = split(line, ' ');
		if(p.size() < 2)
			return;
		division_info d;
		d.number = uint16_t(std::strtol(std::string(p[0]).c_str(), nullptr, 10));
		d.layers = uint8_t(std::clamp(std::strtol(std::string(p[1]).c_str(), nullptr, 10), 1l, long(sys::custom_flag_design::max_layers + 1)));
		cat.divisions.push_back(d);
	});
	for_each_line(read_text(state, NATIVE("flag_editor"), NATIVE("overlays.txt")), [&](std::string_view line) {
		auto p = split(line, ' ');
		if(p.size() < 2)
			return;
		symbol_info s;
		s.number = uint16_t(std::strtol(std::string(p[0]).c_str(), nullptr, 10));
		s.scale = std::clamp(float(std::strtod(std::string(p[1]).c_str(), nullptr)), 0.05f, 2.0f);
		cat.symbols.push_back(s);
	});
	for_each_line(read_text(state, NATIVE("flags"), NATIVE("index.txt")), [&](std::string_view line) {
		auto p = split(line, '\t');
		if(p.size() < 4)
			return;
		library_entry e;
		e.hash = uint32_t(std::strtoul(std::string(p[0]).c_str(), nullptr, 16));
		e.file = std::string(p[1]);
		e.tag = std::string(p[2]);
		e.variant = std::string(p[3]);
		if(p.size() >= 5)
			e.name = std::string(p[4]);
		if(p.size() >= 6)
			e.name_es = std::string(p[5]);
		if(p.size() >= 7)
			e.name_is_country = p[6] == "1";
		if(!e.hash || cat.library_by_hash.contains(e.hash))
			return;
		cat.library_by_hash.insert_or_assign(e.hash, uint32_t(cat.library.size()));
		cat.library.push_back(std::move(e));
	});
	for_each_line(read_text(state, NATIVE("fonts"), NATIVE("index.txt")), [&](std::string_view line) {
		auto p = split(line, '\t');
		if(p.size() < 2 || p[0].empty())
			return;
		cat.fonts.push_back(font_entry{ std::string(p[0]), std::string(p[1]) });
	});
	return cat;
}

bool editor_available(sys::state& state) {
	auto& c = get(state);
	return !c.divisions.empty() && !c.symbols.empty();
}
bool library_available(sys::state& state) {
	return !get(state).library.empty();
}

division_info const* find_division(sys::state& state, uint16_t number) {
	for(auto& d : get(state).divisions) {
		if(d.number == number)
			return &d;
	}
	return nullptr;
}
symbol_info const* find_symbol(sys::state& state, uint16_t number) {
	for(auto& s : get(state).symbols) {
		if(s.number == number)
			return &s;
	}
	return nullptr;
}

image const* division_mask(sys::state& state, uint16_t number, uint32_t layer) {
	auto& c = get(state);
	auto key = "d" + std::to_string(number) + "_" + std::to_string(layer);
	if(auto it = c.cache.find(key); it != c.cache.end())
		return it->second.valid() ? &it->second : nullptr;
	auto img = decode_png(state, NATIVE("flag_editor/divisions"), simple_fs::utf8_to_native("div" + std::to_string(number) + "_" + std::to_string(layer) + ".png"));
	auto& slot = c.cache[key] = std::move(img);
	return slot.valid() ? &slot : nullptr;
}

image const* symbol_picture(sys::state& state, uint16_t number) {
	auto& c = get(state);
	auto key = "s" + std::to_string(number);
	if(auto it = c.cache.find(key); it != c.cache.end())
		return it->second.valid() ? &it->second : nullptr;
	auto img = decode_png(state, NATIVE("flag_editor/overlays"), simple_fs::utf8_to_native("over" + std::to_string(number) + ".png"));
	auto& slot = c.cache[key] = std::move(img);
	return slot.valid() ? &slot : nullptr;
}

library_entry const* find_library(sys::state& state, uint32_t hash) {
	auto& c = get(state);
	if(auto it = c.library_by_hash.find(hash); it != c.library_by_hash.end())
		return &c.library[it->second];
	return nullptr;
}

image library_picture(sys::state& state, uint32_t hash) {
	auto const* e = find_library(state, hash);
	if(!e)
		return image{};
	return decode_png(state, NATIVE("flags"), simple_fs::utf8_to_native(e->file));
}

void refresh_library_names(sys::state& state) {
	auto& c = get(state);
	std::string const locale{ state.user_settings.locale };
	if(c.names_locale == locale && (c.library.empty() || !c.library.front().display.empty()))
		return;
	c.names_locale = locale;

	std::unordered_map<uint32_t, dcon::national_identity_id> by_tag;
	for(auto id : state.world.in_national_identity)
		by_tag.insert_or_assign(id.get_identifying_int(), id.id);

	auto const monarchy = text::produce_simple_string(state, "vanilla_flag_variant_m");
	auto const communist = text::produce_simple_string(state, "vanilla_flag_variant_c");
	auto const fascist = text::produce_simple_string(state, "vanilla_flag_variant_f");
	auto const variant = text::produce_simple_string(state, "vanilla_flag_variant");
	auto const custom = text::produce_simple_string(state, "vanilla_flag_custom");
	auto lower = [](std::string s) {
		for(auto& ch : s) {
			if(ch >= 'A' && ch <= 'Z')
				ch = char(ch - 'A' + 'a');
		}
		return s;
	};

	for(auto& e : c.library) {
		std::string base;
		if(!e.name.empty()) {
			// Age of History 2's own name, in Spanish when the game is
			bool const spanish = locale.starts_with("es") && !e.name_es.empty();
			e.display = spanish ? e.name_es : e.name;
			if(e.name_is_country && !e.variant.empty()) {
				auto const label = e.variant == "m" ? monarchy : e.variant == "c" ? communist : e.variant == "f" ? fascist : variant + " " + e.variant;
				e.display += " (" + label + ")";
			}
			e.search = lower(e.display + " " + e.name + " " + e.tag);
			continue;
		}
		if(e.tag == "*") {
			e.display = custom + " " + e.variant;
			e.search = lower(e.display);
			continue;
		}
		if(e.tag.size() == 3) {
			auto up = [](char ch) { return (ch >= 'a' && ch <= 'z') ? char(ch - 'a' + 'A') : ch; };
			auto it = by_tag.find(nations::tag_to_int(up(e.tag[0]), up(e.tag[1]), up(e.tag[2])));
			if(it != by_tag.end() && !nations::custom::is_custom(state, it->second))
				base = text::produce_simple_string(state, state.world.national_identity_get_name(it->second));
		}
		if(base.empty()) {
			base = e.tag;
			if(!base.empty() && base[0] >= 'a' && base[0] <= 'z')
				base[0] = char(base[0] - 'a' + 'A');
		}
		std::string suffix;
		if(e.variant == "m")
			suffix = monarchy;
		else if(e.variant == "c")
			suffix = communist;
		else if(e.variant == "f")
			suffix = fascist;
		else if(!e.variant.empty())
			suffix = variant + " " + e.variant;
		e.display = suffix.empty() ? base : base + " (" + suffix + ")";
		e.search = lower(e.display + " " + e.tag);
	}
}

sys::custom_flag_symbol default_symbol(sys::state& state, uint16_t number, uint32_t color) {
	sys::custom_flag_symbol s;
	s.symbol = uint16_t(number + 1);
	s.color = color;
	float size = 0.5f;
	if(auto const* info = find_symbol(state, number)) {
		size = info->scale;
		if(auto const* pic = symbol_picture(state, number))
			size = info->scale * float(pic->h) / 44.0f;
	}
	s.size = uint16_t(std::clamp(size, 0.05f, 2.0f) * 1000.0f);
	return s;
}

image compose(sys::state& state, sys::custom_flag_design const& d, int32_t w, int32_t h) {
	image out;
	out.w = w;
	out.h = h;
	out.rgba.resize(size_t(w) * size_t(h) * 4);
	for(size_t i = 0; i < size_t(w) * size_t(h); ++i) {
		out.rgba[i * 4 + 0] = uint8_t(d.background & 0xFF);
		out.rgba[i * 4 + 1] = uint8_t((d.background >> 8) & 0xFF);
		out.rgba[i * 4 + 2] = uint8_t((d.background >> 16) & 0xFF);
		out.rgba[i * 4 + 3] = 255;
	}

	// pattern: each mask in its colour, stretched over the whole flag
	if(d.division) {
		auto const number = uint16_t(d.division - 1);
		auto const* info = find_division(state, number);
		uint32_t const masks = info ? std::min(uint32_t(info->layers) - 1, sys::custom_flag_design::max_layers) : 0;
		for(uint32_t l = 0; l < masks; ++l) {
			auto const* mask = division_mask(state, number, l);
			if(!mask)
				continue;
			float const cr = channel(d.layer_colors[l], 0), cg = channel(d.layer_colors[l], 8), cb = channel(d.layer_colors[l], 16);
			for(int32_t y = 0; y < h; ++y) {
				for(int32_t x = 0; x < w; ++x) {
					float s[4];
					sample(*mask, (float(x) + 0.5f) * float(mask->w) / float(w), (float(y) + 0.5f) * float(mask->h) / float(h), s);
					if(s[3] > 0.0f)
						blend(&out.rgba[(size_t(y) * size_t(w) + size_t(x)) * 4], cr * s[3], cg * s[3], cb * s[3], s[3]);
				}
			}
		}
	}

	// symbols: tinted, centred where placed, height a share of the flag's
	for(auto const& sym : d.symbols) {
		if(!sym.symbol)
			continue;
		auto const* pic = symbol_picture(state, uint16_t(sym.symbol - 1));
		if(!pic)
			continue;
		float const sh = std::max(1.0f, float(sym.size) / 1000.0f * float(h));
		float const sw = sh * float(pic->w) / float(pic->h);
		float const cx = float(sym.x) / 1000.0f * float(w), cy = float(sym.y) / 1000.0f * float(h);
		float const left = cx - sw / 2.0f, top = cy - sh / 2.0f;
		int32_t const x0 = std::max(0, int32_t(std::floor(left))), x1 = std::min(w, int32_t(std::ceil(left + sw)));
		int32_t const y0 = std::max(0, int32_t(std::floor(top))), y1 = std::min(h, int32_t(std::ceil(top + sh)));
		float const tr = channel(sym.color, 0), tg = channel(sym.color, 8), tb = channel(sym.color, 16);
		// shrinking a lot: average a few samples so thin lines do not vanish
		int32_t const ss = (float(pic->h) / sh > 1.8f) ? 3 : 1;
		for(int32_t y = y0; y < y1; ++y) {
			for(int32_t x = x0; x < x1; ++x) {
				float acc[4] = { 0, 0, 0, 0 };
				for(int32_t j = 0; j < ss; ++j) {
					for(int32_t i = 0; i < ss; ++i) {
						float const px = float(x) + (float(i) + 0.5f) / float(ss), py = float(y) + (float(j) + 0.5f) / float(ss);
						float const u = (px - left) / sw * float(pic->w), v = (py - top) / sh * float(pic->h);
						if(u < 0.0f || v < 0.0f || u > float(pic->w) || v > float(pic->h))
							continue;
						float s[4];
						sample(*pic, u, v, s);
						for(int32_t k = 0; k < 4; ++k)
							acc[k] += s[k];
					}
				}
				float const n = float(ss * ss);
				float const a = acc[3] / n;
				if(a > 0.0f)
					blend(&out.rgba[(size_t(y) * size_t(w) + size_t(x)) * 4], acc[0] / n * tr, acc[1] / n * tg, acc[2] / n * tb, a);
			}
		}
	}
	return out;
}

std::vector<char> font_file(sys::state& state, std::string_view file) {
	auto dir = extras_dir(state, NATIVE("fonts"));
	auto f = simple_fs::open_file(dir, simple_fs::utf8_to_native(file));
	if(!f)
		return {};
	auto content = simple_fs::view_contents(*f);
	return std::vector<char>(content.data, content.data + content.file_size);
}

} // namespace nations::custom_flags
