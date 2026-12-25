#include "profile.hpp"
#include <shlobj.h>
#include <fstream>
#include <windows.h>
#include <cstdlib>

static std::wstring prof_dir() {
    wchar_t p[MAX_PATH];
    SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, p);
    std::wstring d = std::wstring(p) + L"\\TheWall2";
    CreateDirectoryW(d.c_str(), nullptr);
    return d;
}

static std::wstring prof_file(const std::wstring& user) {
    return prof_dir() + L"\\profile_" + user + L".txt";
}

Profile::Data Profile::load(const std::wstring& user) {
    Data d;
    std::ifstream f(prof_file(user));
    if (!f) return d;
    std::string line;
    while (std::getline(f, line)) {
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq);
        std::string v = line.substr(eq + 1);

        if (k == "favorite_cheat") d.favorite_cheat = v;
        else if (k == "show_online_list") d.show_online_list = (v == "1");
        else if (k == "show_badges") d.show_badges = (v == "1");
        else if (k == "enable_animations") d.enable_animations = (v == "1");
        else if (k == "avatar_color") d.avatar_color = atoi(v.c_str());
        else if (k == "avatar_frame") d.avatar_frame = atoi(v.c_str());
        else if (k == "nick_effect") d.nick_effect = atoi(v.c_str());
        else if (k == "profile_theme") d.profile_theme = atoi(v.c_str());
        else if (k == "bg_style") d.bg_style = atoi(v.c_str());
        else if (k == "status_text") d.status_text = v;
        else if (k == "theme_pref") d.theme_pref = v;
        else if (k == "tag1") d.tags.push_back(v);
        else if (k == "tag2") d.tags.push_back(v);
        else if (k == "tag3") d.tags.push_back(v);
    }
    return d;
}

void Profile::save(const std::wstring& user, const Data& d) {
    std::ofstream f(prof_file(user), std::ios::trunc);
    if (!f) return;
    f << "favorite_cheat=" << d.favorite_cheat << "\n";
    f << "show_online_list=" << (d.show_online_list ? 1 : 0) << "\n";
    f << "show_badges=" << (d.show_badges ? 1 : 0) << "\n";
    f << "enable_animations=" << (d.enable_animations ? 1 : 0) << "\n";
    f << "avatar_color=" << d.avatar_color << "\n";
    f << "avatar_frame=" << d.avatar_frame << "\n";
    f << "nick_effect=" << d.nick_effect << "\n";
    f << "profile_theme=" << d.profile_theme << "\n";
    f << "bg_style=" << d.bg_style << "\n";
    f << "status_text=" << d.status_text << "\n";
    f << "theme_pref=" << d.theme_pref << "\n";
    for (size_t i = 0; i < d.tags.size() && i < 3; ++i) {
        f << "tag" << (i + 1) << "=" << d.tags[i] << "\n";
    }
}
