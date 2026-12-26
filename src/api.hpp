#pragma once
#ifndef THEWALL2_API_HPP
#define THEWALL2_API_HPP

#include <string>
#include <vector>

struct CheatItem;

// Синхронизация библиотеки читов с сервером (render.com и любой другой).
// Конфиг: %APPDATA%\TheWall2\server.txt  (url / token / auto)
//
//   GET  {url}/api/cheats   -> {"cheats":[{id,name,desc,url,image,author}, ...]}
//   POST {url}/api/cheats   <- то же тело, сервер заменяет свой список
namespace Api {

void load_config();
std::wstring base_url();
void set_base_url(const std::wstring& url);
bool auto_sync();
void set_auto_sync(bool on);
bool has_server();

// --- аккаунты на сервере (регистрация/вход) ---
// POST {url}/api/register {"username","password","email"} -> {"ok":true} | {"ok":false,"error":"..."}
// POST {url}/api/login    {"username","password"}         -> {"ok":true,"email":"..."} | {"ok":false,"error":"..."}
bool server_register(const std::string& user, const std::string& pass,
                     const std::string& email, std::string& err);
bool server_login(const std::string& user, const std::string& pass,
                  std::string& email, std::string& err);

void request_pull(bool silent = false);   // silent: без уведомлений и статуса (регулярное обновление)     // скачать список с сервера (сливается с локальным)
void request_push();     // отправить локальный список на сервер (полная замена)

// Поштучная работа с сервером: чужие читы не затираются.
void upload_cheat(const CheatItem& c);          // POST /api/cheats/add
void remove_cheat(const std::string& id);       // POST /api/cheats/remove
void upload_cheats(const std::vector<CheatItem>& items);

// --- присутствие (кто онлайн) на сервере ---
void presence_push(const std::string& user, const std::string& fav, long long epoch,
                   const std::string& style = std::string());   // style: "цвет.рамка.форма.свечение"
void request_presence();          // асинхронно обновляет кэш
std::string presence_text();
void request_users();                // асинхронно: список всех пользователей сервера
struct ServerUser { std::string name, email; long long created = 0; };
std::vector<ServerUser> server_user_list();   // все пользователи сервера с email и датой регистрации
std::vector<std::string> server_users(); // последний ответ /api/users (имена)      // последний ответ: строки "user|online|favorite|epoch|style"

// --- профиль на сервере (картинки внутри текста в base64) ---
// POST {url}/api/profile {"username","text"}; GET {url}/api/profile?username=... -> текст | 404
void profile_push(const std::string& user, const std::string& text);   // в фоне, последняя версия побеждает
void request_profile(const std::string& user);                          // в фоне
// true, если ответ пришёл: code = 200 (text — профиль) или 404 (профиля на сервере нет)
bool take_profile(const std::string& user, int& code, std::string& text);

// --- значки на сервере (выдаёт только владелец) ---
// GET {url}/api/badges?username=... -> строки id | 404 (записи нет)
void badges_push(const std::string& admin, const std::string& admin_hash,
                 const std::string& target, const std::vector<std::string>& ids);
void request_badges(const std::string& user);
bool take_badges(const std::string& user, int& code, std::string& text);

// UI-поток: забирает готовые результаты. Возвращает событие:
// 0 — ничего, 1 — список скачан, 2 — успешно отправлено, 3 — ошибка
int tick();
std::wstring event_text();   // сообщение для тоста
std::wstring status();       // текущий статус для интерфейса
int  state();                // 0 idle, 1 busy, 2 ok, 3 error

// Диагностика: стучимся в /api/health и рассказываем, что ответил сервер.
void probe_server();

void shutdown();

} // namespace Api

#endif // THEWALL2_API_HPP
