#pragma once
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
    static std::vector<std::string> list_users();
};
