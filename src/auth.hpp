#pragma once
#include <string>
struct Account { std::string username, token; bool valid = false; };
class Auth {
public:
 static Account register_account(const std::string&, const std::string&);
 static Account login(const std::string&, const std::string&);
 static bool save_session(const Account&);
 static Account load_session();
 static void clear_session();
 static bool is_admin(const Account&);
 static bool upload_chat(const Account&, const std::string&, const std::string&, const std::string&);
 static constexpr const wchar_t* HOST = L"api.thewall2.example";
 static constexpr const wchar_t* REGISTER_PATH = L"/api/v1/register";
 static constexpr const wchar_t* LOGIN_PATH = L"/api/v1/login";
};
