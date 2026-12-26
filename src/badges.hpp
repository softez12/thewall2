#pragma once
#ifndef THEWALL2_BADGES_HPP
#define THEWALL2_BADGES_HPP

#include <string>
#include <vector>

namespace Badges {

// Описание значка: встроенные и созданные в админке выглядят одинаково.
struct Info {
    std::wstring id;
    std::wstring label;
    std::wstring glyph;     // смайл/символ
    unsigned color = 0xAA46FF;   // 0xRRGGBB
    int shape = 0;               // 0 круг, 1 плашка, 2 ромб
    bool custom = false;
};

const std::vector<Info>& builtin();
std::vector<Info> every();                         // встроенные + кастомные
bool find(const std::wstring& id, Info& out);      // поиск по всем

std::vector<std::wstring> for_user(const std::wstring& username);
bool grant(const std::wstring& username, const std::wstring& badge_id);
bool revoke(const std::wstring& username, const std::wstring& badge_id);
// записать список значков пользователя локально (кэш с сервера)
bool set_local(const std::wstring& username, const std::vector<std::wstring>& ids);

} // namespace Badges

#endif // THEWALL2_BADGES_HPP
