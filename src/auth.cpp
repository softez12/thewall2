#include "auth.hpp"
#include "crypto.hpp"
#include "fileio.hpp"

#include <algorithm>
#include <ctime>
#include <map>

namespace {

Account g_current;
std::string g_last_error;

std::wstring users_dir() {
    std::wstring d = io::appdata_dir() + L"\\users";
    io::ensure_dir(d);
    return d;
}

std::wstring user_file(const std::string& u) {
    return users_dir() + L"\\" + io::to_wide(io::sanitize_name(u)) + L".txt";
}

std::string hash_pass(const std::string& user, const std::string& pass) {
    return Crypto::sha256("thewall2$" + user + "$" + pass);
}

std::map<std::string, std::string> read_pairs(const std::wstring& path) {
    std::map<std::string, std::string> kv;
    std::string text = io::read_text(path);
    for (const std::string& line : io::lines(text)) {
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        kv[io::trim(line.substr(0, eq))] = line.substr(eq + 1);
    }
    return kv;
}

bool write_account(const std::string& user, const std::string& email, const std::string& pass) {
    std::string body;
    body += "pass_sha256=" + hash_pass(user, pass) + "\n";
    body += "email=" + email + "\n";
    body += "created=" + std::to_string((long long)time(nullptr)) + "\n";
    return io::write_all(user_file(user), body);
}

} // namespace

bool Auth::validate_username(const std::string& user, std::string& err) {
    err.clear();
    std::string clean = io::trim(user);
    if (clean.size() < 2) { err = "имя слишком короткое (минимум 2 символа)"; return false; }
    if (clean.size() > 24) { err = "имя слишком длинное (максимум 24 символа)"; return false; }
    if (io::sanitize_name(clean) != clean) { err = "в имени есть недопустимые символы"; return false; }
    if (clean.find(' ') == 0) { err = "имя не может начинаться с пробела"; return false; }
    return true;
}

bool Auth::login(const std::string& user, const std::string& pass) {
    g_last_error.clear();
    std::string name = io::trim(user);
    if (name.empty() || pass.empty()) { g_last_error = "заполните все поля"; return false; }
    if (io::sanitize_name(name) != name) { g_last_error = "неверное имя или пароль"; return false; }

    std::wstring path = user_file(name);
    if (!io::exists(path)) { g_last_error = "аккаунт не найден"; return false; }

    auto kv = read_pairs(path);
    std::string email = kv.count("email") ? kv["email"] : "";
    std::string stored_hash = kv.count("pass_sha256") ? kv["pass_sha256"] : "";
    std::string legacy = kv.count("pass") ? kv["pass"] : "";

    bool ok = false;
    if (!stored_hash.empty()) {
        ok = (stored_hash == hash_pass(name, pass));
    } else if (!legacy.empty()) {
        ok = (legacy == pass);
        if (ok) write_account(name, email, pass); // миграция на хеш
    }
    if (!ok) { g_last_error = "неверное имя или пароль"; return false; }

    g_current = Account{};
    g_current.valid = true;
    g_current.username = name;
    g_current.email = email;
    return true;
}

bool Auth::register_user(const std::string& user,
                         const std::string& email,
                         const std::string& pass) {
    g_last_error.clear();
    std::string name = io::trim(user);
    std::string err;
    if (!validate_username(name, err)) { g_last_error = err; return false; }
    if (pass.size() < 4) { g_last_error = "пароль слишком короткий (минимум 4 символа)"; return false; }
    if (io::exists(user_file(name))) { g_last_error = "это имя уже занято"; return false; }
    if (!write_account(name, io::trim(email), pass)) { g_last_error = "не удалось сохранить аккаунт"; return false; }

    g_current = Account{};
    g_current.valid = true;
    g_current.username = name;
    g_current.email = io::trim(email);
    return true;
}

namespace {
std::wstring session_file() { return io::appdata_dir() + L"/session.txt"; }
const long long kSessionSec = 30LL * 24 * 3600;   // 30 дней
}

bool Auth::save_session(const std::string& user) {
    std::string name = io::trim(user);
    if (name.empty() || !io::exists(user_file(name))) return false;
    auto kv = read_pairs(user_file(name));
    std::string stored = kv.count("pass_sha256") ? kv["pass_sha256"] : "";
    if (stored.empty()) return false;
    long long exp = (long long)time(nullptr) + kSessionSec;
    std::string token = hash_pass(name, "session|" + stored + "|" + std::to_string(exp));
    std::string body = "user=" + name + "\nexpires=" + std::to_string(exp) + "\ntoken=" + token + "\n";
    return io::write_all(session_file(), body);
}

bool Auth::restore_session() {
    auto kv = read_pairs(session_file());
    if (!kv.count("user") || !kv.count("expires") || !kv.count("token")) return false;
    std::string name = kv["user"];
    long long exp = strtoll(kv["expires"].c_str(), nullptr, 10);
    if (name.empty() || exp <= (long long)time(nullptr) || !io::exists(user_file(name))) {
        forget_session();
        return false;
    }
    auto acc = read_pairs(user_file(name));
    std::string stored = acc.count("pass_sha256") ? acc["pass_sha256"] : "";
    if (stored.empty() || kv["token"] != hash_pass(name, "session|" + stored + "|" + std::to_string(exp))) {
        forget_session();
        return false;
    }
    g_current = Account{};
    g_current.valid = true;
    g_current.username = name;
    g_current.email = acc.count("email") ? acc["email"] : "";
    return true;
}

void Auth::forget_session() { io::write_all(session_file(), ""); }

void Auth::clear_session() { g_current = Account{}; }
Account Auth::current() { return g_current; }
std::string Auth::current_pass_hash() {
    if (!g_current.valid) return std::string();
    return read_pairs(user_file(g_current.username))["pass_sha256"];
}
std::string Auth::last_error() { return g_last_error; }

std::vector<std::string> Auth::list_users() {
    std::vector<std::string> out;
    std::wstring d = users_dir();
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW((d + L"\\*.txt").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::wstring w = fd.cFileName;
        if (w.size() > 4 && w.compare(w.size() - 4, 4, L".txt") == 0)
            w = w.substr(0, w.size() - 4);
        out.push_back(io::to_utf8(w));
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(out.begin(), out.end());
    return out;
}

void Auth::ensure_admin() {
    // Админ создаётся только если аккаунтов ещё нет вообще.
    if (!list_users().empty()) return;
    if (io::exists(user_file("ShowYT"))) return;
    write_account("ShowYT", "admin@thewall.local", "ghj123");
}
