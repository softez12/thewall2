#pragma once
#include <string>
#include <vector>
#include <windows.h>

namespace Badges {
struct BadgeDef {
    const wchar_t* id;
    const wchar_t* label;
    COLORREF color;
    const wchar_t* glyph;
};
const std::vector<BadgeDef>& all();
std::vector<std::wstring> for_user(const std::wstring& username);
bool grant(const std::wstring& username, const std::wstring& badge_id);
bool revoke(const std::wstring& username, const std::wstring& badge_id);
const BadgeDef* find(const std::wstring& id);
}