#pragma once
#ifndef THEWALL2_CHEATS_HPP
#define THEWALL2_CHEATS_HPP

#include <string>
#include <vector>

struct CheatItem {
    std::string id;
    std::string name;
    std::string desc;
    std::string url;
    std::string image;   // путь к скриншоту
    std::string author;
};

struct BadgeItem {
    std::string id;
    std::string label;
    unsigned int color;  // 0xRRGGBB
};

namespace Cheats {
    std::vector<CheatItem>& all();
    std::vector<BadgeItem>& badges();
    void load();
    void save();
    void add(const CheatItem& c);
    void remove(const std::string& id);
    void add_badge(const BadgeItem& b);
    void remove_badge(const std::string& id);
}

#endif // THEWALL2_CHEATS_HPP