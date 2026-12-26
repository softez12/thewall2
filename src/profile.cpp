#include "profile.hpp"
#include "fileio.hpp"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <cstring>

namespace {

std::wstring prof_file(const std::wstring& user) {
    return io::appdata_dir() + L"\\profile_" + io::to_wide(io::sanitize_name(io::to_utf8(user))) + L".txt";
}

const char* kB64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string b64_encode(const std::string& in) {
    std::string out;
    out.reserve((in.size() + 2) / 3 * 4);
    size_t i = 0;
    for (; i + 2 < in.size(); i += 3) {
        unsigned v = ((unsigned char)in[i] << 16) | ((unsigned char)in[i + 1] << 8) | (unsigned char)in[i + 2];
        out += kB64[(v >> 18) & 63]; out += kB64[(v >> 12) & 63];
        out += kB64[(v >> 6) & 63];  out += kB64[v & 63];
    }
    if (i + 1 == in.size()) {
        unsigned v = (unsigned char)in[i] << 16;
        out += kB64[(v >> 18) & 63]; out += kB64[(v >> 12) & 63]; out += "==";
    } else if (i + 2 == in.size()) {
        unsigned v = ((unsigned char)in[i] << 16) | ((unsigned char)in[i + 1] << 8);
        out += kB64[(v >> 18) & 63]; out += kB64[(v >> 12) & 63]; out += kB64[(v >> 6) & 63]; out += '=';
    }
    return out;
}

std::string b64_decode(const std::string& in) {
    std::string out;
    unsigned acc = 0;
    int bits = 0;
    for (char c : in) {
        const char* p = strchr(kB64, c);
        if (c == '=' || c == '\0') break;
        if (!p) continue;
        acc = (acc << 6) | (unsigned)(p - kB64);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out += (char)((acc >> bits) & 0xFF);
        }
    }
    return out;
}

// расширение файла по сигнатуре (GDI+ читает по содержимому, но так понятнее)
std::string img_ext(const std::string& b) {
    if (b.size() >= 8 && (unsigned char)b[0] == 0x89 && b.compare(1, 3, "PNG") == 0) return ".png";
    if (b.size() >= 3 && (unsigned char)b[0] == 0xFF && (unsigned char)b[1] == 0xD8) return ".jpg";
    if (b.size() >= 3 && b.compare(0, 3, "GIF") == 0) return ".gif";
    if (b.size() >= 2 && b.compare(0, 2, "BM") == 0) return ".bmp";
    if (b.size() >= 12 && b.compare(0, 4, "RIFF") == 0 && b.compare(8, 4, "WEBP") == 0) return ".webp";
    return ".img";
}

int to_int(const std::string& v, int fallback) {
    if (v.empty()) return fallback;
    char* end = nullptr;
    long r = strtol(v.c_str(), &end, 10);
    if (end == v.c_str()) return fallback;
    return (int)r;
}

} // namespace

Profile::Data Profile::from_text(const std::string& text) {
    Data d;
    if (text.empty()) return d;

    for (const std::string& line : io::lines(text)) {
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = io::trim(line.substr(0, eq));
        std::string v = line.substr(eq + 1);

        if (k == "favorite_cheat") d.favorite_cheat = v;
        else if (k == "show_online_list") d.show_online_list = (v == "1");
        else if (k == "show_badges") d.show_badges = (v == "1");
        else if (k == "enable_animations") d.enable_animations = (v == "1");
        else if (k == "enable_sound") d.enable_sound = (v == "1");
        else if (k == "show_stats") d.show_stats = (v == "1");
        else if (k == "avatar_color") d.avatar_color = to_int(v, 0);
        else if (k == "avatar_frame") d.avatar_frame = to_int(v, 0);
        else if (k == "nick_effect") d.nick_effect = to_int(v, 0);
        else if (k == "profile_theme") d.profile_theme = to_int(v, 0);
        else if (k == "bg_style") d.bg_style = to_int(v, 0);
        else if (k == "status_text") d.status_text = v;
        else if (k == "bio") d.bio = v;
        else if (k == "link_yt") d.link_yt = v;
        else if (k == "link_other") d.link_other = v;
        else if (k == "link_other_name") d.link_other_name = v;
        else if (k == "banner") d.banner = to_int(v, 0);
        else if (k == "avatar_image") d.avatar_image = v;
        else if (k == "banner_image") d.banner_image = v;
        else if (k == "avatar_shape") d.avatar_shape = to_int(v, 0);
        else if (k == "avatar_glow") d.avatar_glow = to_int(v, 1);
        else if (k == "ui_radius") d.ui_radius = to_int(v, 1);
        else if (k == "ui_glass") d.ui_glass = to_int(v, 1);
        else if (k == "ui_glow") d.ui_glow = to_int(v, 1);
        else if (k == "perf_level") d.perf_level = to_int(v, 0);
        else if (k == "accent_pref") d.accent_pref = to_int(v, 0);
        else if (k == "bg_intensity") d.bg_intensity = to_int(v, 1);
        else if (k == "theme_pref") d.theme_pref = v;
        else if (k == "favorite_dll") d.favorite_dll = v;
        else if (k == "prof_opacity") d.prof_opacity = to_int(v, 100);
        else if (k == "prof_blur") d.prof_blur = to_int(v, 0);
        else if (k == "prof_radius") d.prof_radius = to_int(v, 1);
        else if (k == "prof_border") d.prof_border = to_int(v, 0);
        else if (k == "avatar_size") d.avatar_size = to_int(v, 1);
        else if (k == "name_color") d.name_color = v;
        else if (k == "banner_speed") d.banner_speed = to_int(v, 1);
        else if (k == "bio_size") d.bio_size = to_int(v, 1);
        else if (k.rfind("tag", 0) == 0 && !v.empty()) d.tags.push_back(v);
        else if (k.rfind("fav", 0) == 0 && !v.empty()) d.favorites.push_back(v);
    }
    if (d.avatar_color < 0) d.avatar_color = 0;
    if (d.avatar_frame < 0) d.avatar_frame = 0;
    if (d.nick_effect < 0) d.nick_effect = 0;
    return d;
}

std::string Profile::to_text(const Data& d) {
    std::string body;
    body += "favorite_cheat=" + d.favorite_cheat + "\n";
    body += std::string("show_online_list=") + (d.show_online_list ? "1" : "0") + "\n";
    body += std::string("show_badges=") + (d.show_badges ? "1" : "0") + "\n";
    body += std::string("enable_animations=") + (d.enable_animations ? "1" : "0") + "\n";
    body += std::string("enable_sound=") + (d.enable_sound ? "1" : "0") + "\n";
    body += std::string("show_stats=") + (d.show_stats ? "1" : "0") + "\n";
    body += "avatar_color=" + std::to_string(d.avatar_color) + "\n";
    body += "avatar_frame=" + std::to_string(d.avatar_frame) + "\n";
    body += "nick_effect=" + std::to_string(d.nick_effect) + "\n";
    body += "profile_theme=" + std::to_string(d.profile_theme) + "\n";
    body += "bg_style=" + std::to_string(d.bg_style) + "\n";
    body += "status_text=" + d.status_text + "\n";
    body += "bio=" + d.bio + "\n";
    body += "link_yt=" + d.link_yt + "\n";
    body += "link_other=" + d.link_other + "\n";
    body += "link_other_name=" + d.link_other_name + "\n";
    body += "banner=" + std::to_string(d.banner) + "\n";
    body += "avatar_image=" + d.avatar_image + "\n";
    body += "banner_image=" + d.banner_image + "\n";
    body += "avatar_shape=" + std::to_string(d.avatar_shape) + "\n";
    body += "avatar_glow=" + std::to_string(d.avatar_glow) + "\n";
    body += "ui_radius=" + std::to_string(d.ui_radius) + "\n";
    body += "ui_glass=" + std::to_string(d.ui_glass) + "\n";
    body += "ui_glow=" + std::to_string(d.ui_glow) + "\n";
    body += "perf_level=" + std::to_string(d.perf_level) + "\n";
    body += "accent_pref=" + std::to_string(d.accent_pref) + "\n";
    body += "bg_intensity=" + std::to_string(d.bg_intensity) + "\n";
    body += "theme_pref=" + d.theme_pref + "\n";
    body += "favorite_dll=" + d.favorite_dll + "\n";
    body += "prof_opacity=" + std::to_string(d.prof_opacity) + "\n";
    body += "prof_blur=" + std::to_string(d.prof_blur) + "\n";
    body += "prof_radius=" + std::to_string(d.prof_radius) + "\n";
    body += "prof_border=" + std::to_string(d.prof_border) + "\n";
    body += "avatar_size=" + std::to_string(d.avatar_size) + "\n";
    body += "name_color=" + d.name_color + "\n";
    body += "banner_speed=" + std::to_string(d.banner_speed) + "\n";
    body += "bio_size=" + std::to_string(d.bio_size) + "\n";
    for (size_t i = 0; i < d.tags.size() && i < 6; ++i) {
        body += "tag" + std::to_string(i + 1) + "=" + d.tags[i] + "\n";
    }
    for (size_t i = 0; i < d.favorites.size(); ++i) {
        body += "fav" + std::to_string(i + 1) + "=" + d.favorites[i] + "\n";
    }
    return body;
}

Profile::Data Profile::load(const std::wstring& user) {
    return from_text(io::read_text(prof_file(user)));
}

bool Profile::save(const std::wstring& user, const Data& d) {
    return io::write_all(prof_file(user), to_text(d));
}

// ---- передача на сервер: картинки уходят в base64, локальные пути не передаются ----

std::string Profile::to_remote(const Data& d) {
    Data c = d;
    c.avatar_image.clear();
    c.banner_image.clear();
    std::string t = to_text(c);
    auto add_img = [&](const std::string& path, const char* key) {
        if (path.empty()) return;
        std::string bytes;
        if (!io::read_all(io::to_wide(path), bytes) || bytes.empty()) return;
        if (bytes.size() > 4u * 1024u * 1024u) return;   // слишком большую картинку не шлём
        t += std::string(key) + "=" + b64_encode(bytes) + "\n";
    };
    add_img(d.avatar_image, "avatar_b64");
    add_img(d.banner_image, "banner_b64");
    return t;
}

Profile::Data Profile::from_remote(const std::string& text, const std::wstring& user) {
    Data d = from_text(text);
    d.avatar_image.clear();
    d.banner_image.clear();
    std::string safe = io::sanitize_name(io::to_utf8(user));
    for (const std::string& line : io::lines(text)) {
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq);
        if (k != "avatar_b64" && k != "banner_b64") continue;
        std::string bytes = b64_decode(line.substr(eq + 1));
        if (bytes.empty()) continue;
        std::string ext = img_ext(bytes);
        std::wstring path = io::appdata_dir() + L"\\img_" + io::to_wide(safe) +
                            (k == "avatar_b64" ? L"_avatar" : L"_banner") + io::to_wide(ext);
        if (!io::write_all(path, bytes)) continue;
        if (k == "avatar_b64") d.avatar_image = io::to_utf8(path);
        else d.banner_image = io::to_utf8(path);
    }
    return d;
}

bool Profile::is_favorite(const Data& d, const std::string& id) {
    return std::find(d.favorites.begin(), d.favorites.end(), id) != d.favorites.end();
}

void Profile::toggle_favorite(Data& d, const std::string& id) {
    auto it = std::find(d.favorites.begin(), d.favorites.end(), id);
    if (it != d.favorites.end()) d.favorites.erase(it);
    else if (!id.empty()) d.favorites.push_back(id);
}
