#pragma once
#ifndef THEWALL2_AUTH_HPP
#define THEWALL2_AUTH_HPP

#include <string>
#include <vector>
#include <windows.h>

struct Account {
    bool valid = false;
    std::string username;
    std::string email;
};

class Auth {
public:
    static bool login(const std::string& user, const std::string& pass);
    static bool register_user(const std::string& user,
                              const std::string& email,
                              const std::string& pass);
    static void clear_session();
    static Account current();
    // хеш пароля текущего аккаунта (тот же, что на сервере) — для подтверждения владельца
    static std::string current_pass_hash();
    static std::vector<std::string> list_users();
    static void ensure_admin();
    // «Запомнить меня»: сессия на 30 дней (токен привязан к хешу пароля)
    static bool save_session(const std::string& user);
    static bool restore_session();      // true — вход восстановлен без пароля
    static void forget_session();

    // Человекочитаемая причина последней неудачи (UTF-8), пусто при успехе.
    static std::string last_error();
    // Проверка корректности ника без обращения к диску.
    static bool validate_username(const std::string& user, std::string& err);
};

#endif // THEWALL2_AUTH_HPP
