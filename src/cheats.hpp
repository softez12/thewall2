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
    std::string image;
    std::string author;
};

struct BadgeItem {
    std::string id;
    std::string label;
    std::string glyph = "\xE2\x98\x85";   // ★ по умолчанию (UTF-8)
    unsigned int color = 0xAA46FF;
    int shape = 0;
};

namespace Cheats {
    std::vector<CheatItem>& all();
    std::vector<BadgeItem>& badges();
    void load();
    void save();
    void add(const CheatItem& c);
    void replace_all(const std::vector<CheatItem>& items);
    void remove(const std::string& id);
    void add_badge(const BadgeItem& b);
    void remove_badge(const std::string& id);

    const CheatItem* find(const std::string& id);
    void update(const CheatItem& c);
    std::vector<const CheatItem*> search(const std::string& query);
}

#endif // THEWALL2_CHEATS_HPP
