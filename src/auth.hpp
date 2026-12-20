#pragma once
#include <string>
#include <vector>

struct Account {
    std::string username;
    std::string email;
    bool is_admin = false;
    bool valid = false;
    std::string token;
};

struct ChatItem {
    std::string name;
    std::string filePath;
    std::string desc;
    std::string imagePath;
    std::string url;
};

class Auth {
public:
    static Account register_account(const std::string& user, const std::string& email, const std::string& pass);
    static Account login(const std::string& user, const std::string& pass);
    static Account load_session();
    static bool save_session(const Account& acc);
    static void clear_session();

    static std::vector<ChatItem> get_chats();
    static bool add_chat(const std::string& name, const std::string& filePath,
                         const std::string& desc = "", const std::string& imagePath = "",
                         const std::string& url = "");
    static bool remove_chat(const std::string& name);
    static void refresh_chats(bool blocking = false);

    static void refresh_users(bool blocking = false);
    static std::vector<std::string> list_users();

    static bool set_admin_by_email(const Account& actor, const std::string& email, bool admin);
};
