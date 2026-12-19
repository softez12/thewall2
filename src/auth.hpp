#pragma once
#include <string>
#include <vector>

struct Account {
    std::string username;
    std::string token;
    bool valid = false;
};

struct ChatItem {
    std::string name;
    std::string filePath;
};

class Auth {
public:
    static Account register_local(const std::string& user, const std::string& pass);
    static Account login_local(const std::string& user, const std::string& pass);
    static Account load_session();
    static bool save_session(const Account& acc);
    static void clear_session();
    static std::vector<ChatItem> get_chats();
    static bool add_chat(const std::string& name, const std::string& filePath);
    static bool is_admin(const Account& acc);
};
