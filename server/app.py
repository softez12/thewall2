"""
Минимальный сервер библиотеки читов для The Wall Loader v3.

Деплой на Render:
  New -> Web Service -> подключить репозиторий -> Runtime: Python
  Build Command: (пусто)
  Start Command: python server/app.py
  (Render сам передаст $PORT)

API:
  GET  /api/cheats   -> {"cheats":[{id,name,desc,url,image,author}, ...]}
  POST /api/cheats   <- {"cheats":[...]}  (полная замена списка)
  POST /api/cheats/add    <- {"cheat":{...}}  добавить один чит (не затирая чужие)
  POST /api/cheats/remove <- {"id":"..."}     удалить один чит
  GET  /api/health   -> {"ok":true}

Аккаунты и присутствие (использует лаунчер):
  POST /api/register <- {"username","password","email"} -> {"ok":true} | {"ok":false,"error":".."}
  POST /api/login    <- {"username","password"}         -> {"ok":true,"email":".."} | {"ok":false,"error":".."}
  GET  /api/users    -> {"users":[{username,email,created}], "count":N}
  POST /api/presence <- {"username","favorite","epoch","online":true}
  GET  /api/profile?username=... -> текст профиля (строки «ключ=значение», картинки в base64) | 404
  GET  /api/badges?username=... -> строки id значков | 404 (записи нет)
  POST /api/badges <- {"admin","admin_hash","target","badges":[...]}  (только владелец ShowYT)
  POST /api/profile <- {"username","text"}  (сохраняет текст профиля целиком)
  GET  /api/presence[?fmt=lines] -> {"peers":[...]} | строки "user|online|favorite|epoch|style"

Хранение: файл DATA_FILE (по умолчанию cheats.json рядом со скриптом).
На бесплатном плане Render диск эфемерный — данные переживут сон сервиса,
но не редеплой. Чтобы сохранялись навсегда, добавьте Persistent Disk
и укажите DATA_FILE=/var/data/cheats.json.
"""
import hashlib
import json
import os
import re
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

DATA_FILE = os.environ.get("DATA_FILE", os.path.join(os.path.dirname(os.path.abspath(__file__)), "cheats.json"))
USERS_FILE = os.environ.get("USERS_FILE", os.path.join(os.path.dirname(os.path.abspath(DATA_FILE)), "users.json"))
TOKEN = os.environ.get("API_TOKEN", "")  # опционально: тот же токен в лаунчере
STORAGE_PERSISTENT = True                # проверяется при запуске (_check_storage)
LOCK = threading.Lock()
SERVER_VERSION = "3.0-json"   # версия из репозитория: по /api/health видно, что запущено на сервере


def load():
    try:
        with open(DATA_FILE, "r", encoding="utf-8") as f:
            data = json.load(f)
            if isinstance(data, dict):
                return data.get("cheats", [])
            return data if isinstance(data, list) else []
    except (FileNotFoundError, json.JSONDecodeError, OSError):
        return []


def save(items):
    tmp = DATA_FILE + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        json.dump({"cheats": items}, f, ensure_ascii=False, indent=2)
    os.replace(tmp, DATA_FILE)


# ---------------------------- аккаунты ----------------------------

def _read_json(path, default):
    try:
        with open(path, "r", encoding="utf-8") as f:
            return json.load(f)
    except (FileNotFoundError, json.JSONDecodeError, OSError):
        return default


def _write_json(path, data):
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        json.dump(data, f, ensure_ascii=False, indent=2)
    os.replace(tmp, path)


def load_users():
    data = _read_json(USERS_FILE, {})
    return data if isinstance(data, dict) else {}


def save_users(users):
    _write_json(USERS_FILE, users)


PROFILES_FILE = os.environ.get("PROFILES_FILE", os.path.join(os.path.dirname(os.path.abspath(USERS_FILE)), "profiles.json"))
PROFILE_MAX_BYTES = 40 * 1024 * 1024
BADGES_FILE = os.environ.get("BADGES_FILE", os.path.join(os.path.dirname(os.path.abspath(USERS_FILE)), "badges.json"))
OWNER_NAME = "ShowYT"   # только этот аккаунт выдаёт и снимает значки


def load_badges():
    data = _read_json(BADGES_FILE, {})
    return data if isinstance(data, dict) else {}


def save_badges(data):
    _write_json(BADGES_FILE, data)


def load_profiles():
    data = _read_json(PROFILES_FILE, {})
    return data if isinstance(data, dict) else {}


def save_profiles(profiles):
    _write_json(PROFILES_FILE, profiles)


def hash_pass(username, password):
    return hashlib.sha256(("thewall2$" + username + "$" + password).encode("utf-8")).hexdigest()


def check_user(username, password):
    users = load_users()
    rec = users.get(username)
    if not rec:
        return None, "аккаунт не найден на сервере"
    if rec.get("pass_sha256") != hash_pass(username, password):
        return None, "неверное имя или пароль"
    return rec, None


PRESENCE = {}
PRESENCE_WINDOW = 150


def presence_add(username, favorite, epoch, online, style=""):
    PRESENCE[username] = {
        "username": username,
        "favorite": favorite[:64],
        "epoch": int(epoch or time.time()),
        "online": bool(online),
        "style": str(style)[:32],   # «цвет.рамка.форма.свечение» — стиль аватарки
    }


def presence_list():
    now = time.time()
    out = []
    for rec in PRESENCE.values():
        fresh = (now - rec["epoch"]) < PRESENCE_WINDOW
        online = rec["online"] and fresh
        out.append({
            "username": rec["username"],
            "favorite": rec["favorite"],
            "online": online,
            "epoch": rec["epoch"],
            "style": rec.get("style", ""),
        })
    out.sort(key=lambda r: (not r["online"], r["username"].lower()))
    return out


class Handler(BaseHTTPRequestHandler):
    server_version = "TheWallLibrary/1.0"

    def _json(self, code, payload):
        body = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Access-Control-Allow-Origin", "*")
        self.send_header("Access-Control-Allow-Headers", "Content-Type, Authorization")
        self.send_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS")
        self.end_headers()
        if self.command != "HEAD":   # HEAD (его шлёт UptimeRobot) — только заголовки
            self.wfile.write(body)

    def _text(self, code, text):
        body = text.encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "text/plain; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Access-Control-Allow-Origin", "*")
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(body)

    def _body(self):
        length = int(self.headers.get("Content-Length") or 0)
        raw = self.rfile.read(length) if length else b"{}"
        try:
            data = json.loads(raw.decode("utf-8") or "{}")
        except (json.JSONDecodeError, UnicodeDecodeError):
            return None
        return data if isinstance(data, dict) else None

    def _auth_ok(self):
        if not TOKEN:
            return True
        got = self.headers.get("Authorization", "")
        return got == "Bearer " + TOKEN

    def do_HEAD(self):
        self.do_GET()

    def do_OPTIONS(self):
        self._json(204, {})

    def do_GET(self):
        path = self.path.split("?")[0].rstrip("/")
        if path in ("/api/health", "/health", ""):
            self._json(200, {"ok": True, "version": SERVER_VERSION, "count": len(load()),
                             "cheats": len(load()), "users": len(load_users()),
                             "storage": "json", "profiles_file": PROFILES_FILE,
                             "storage_persistent": STORAGE_PERSISTENT})
            return
        if path == "/api/cheats":
            with LOCK:
                items = load()
            self._json(200, {"cheats": items, "count": len(items)})
            return
        if path == "/api/users":
            users = load_users()
            self._json(200, {
                "count": len(users),
                "users": [
                    {"username": u, "email": r.get("email", ""), "created": r.get("created", 0)}
                    for u, r in sorted(users.items())
                ],
            })
            return
        if path == "/api/badges":
            from urllib.parse import parse_qs, urlparse
            q = parse_qs(urlparse(self.path).query)
            username = (q.get("username", [""])[0]).strip()
            with LOCK:
                ids = load_badges().get(username)
            if ids is None:
                self._json(404, {"ok": False, "error": "нет записи"})
            else:
                self._text(200, "\n".join(str(x) for x in ids))
            return
        if path == "/api/profile":
            from urllib.parse import parse_qs, urlparse
            q = parse_qs(urlparse(self.path).query)
            username = (q.get("username", [""])[0]).strip()
            with LOCK:
                text = load_profiles().get(username)
            if text is None:
                self._json(404, {"ok": False, "error": "профиль не найден"})
            else:
                self._text(200, text)
            return
        if path == "/api/presence":
            peers = presence_list()
            if "fmt=lines" in self.path:
                lines = "\n".join(
                    f'{p["username"]}|{"online" if p["online"] else "offline"}|{p["favorite"]}|{int(p["epoch"])}|{p.get("style", "")}'
                    for p in peers
                )
                self._text(200, lines)
            else:
                self._json(200, {"peers": peers, "count": len(peers)})
            return
        self._json(404, {"error": "not found"})

    def do_POST(self):
        path = self.path.split("?")[0].rstrip("/")

        if path == "/api/register":
            data = self._body()
            if data is None:
                self._json(400, {"ok": False, "error": "bad json"})
                return
            username = str(data.get("username", "")).strip()
            password = str(data.get("password", ""))
            email = str(data.get("email", "")).strip()[:120]
            if not re.fullmatch(r"[\w.\-А-Яа-яЁё]{2,24}", username, re.UNICODE):
                self._json(200, {"ok": False, "error": "имя: 2-24 символа, без пробелов"})
                return
            if len(password) < 4:
                self._json(200, {"ok": False, "error": "пароль слишком короткий (минимум 4)"})
                return
            users = load_users()
            if username in users:
                self._json(200, {"ok": False, "error": "это имя уже занято"})
                return
            users[username] = {
                "pass_sha256": hash_pass(username, password),
                "email": email,
                "created": int(time.time()),
            }
            save_users(users)
            presence_add(username, "", int(time.time()), False)
            self._json(200, {"ok": True, "username": username, "email": email})
            return

        if path == "/api/login":
            data = self._body()
            if data is None:
                self._json(400, {"ok": False, "error": "bad json"})
                return
            username = str(data.get("username", "")).strip()
            password = str(data.get("password", ""))
            rec, err = check_user(username, password)
            if err:
                self._json(200, {"ok": False, "error": err})
                return
            self._json(200, {"ok": True, "username": username, "email": rec.get("email", "")})
            return

        if path == "/api/badges":
            data = self._body()
            if data is None:
                self._json(400, {"ok": False, "error": "bad json"})
                return
            admin = str(data.get("admin", "")).strip()
            admin_hash = str(data.get("admin_hash", ""))
            target = str(data.get("target", "")).strip()
            ids = data.get("badges")
            if admin != OWNER_NAME:
                self._json(403, {"ok": False, "error": "значки выдаёт только владелец"})
                return
            with LOCK:
                users = load_users()
                rec = users.get(admin)
                if not rec or rec.get("pass_sha256") != admin_hash:
                    self._json(403, {"ok": False, "error": "неверные данные владельца"})
                    return
                if target not in users or not isinstance(ids, list):
                    self._json(200, {"ok": False, "error": "нет такого пользователя или списка"})
                    return
                clean = [str(x)[:40] for x in ids[:60]]
                data_b = load_badges()
                data_b[target] = clean
                save_badges(data_b)
            self._json(200, {"ok": True})
            return

        if path == "/api/profile":
            data = self._body()
            if data is None:
                self._json(400, {"ok": False, "error": "bad json"})
                return
            username = str(data.get("username", "")).strip()
            text = data.get("text")
            if not username or not isinstance(text, str):
                self._json(200, {"ok": False, "error": "нет имени или профиля"})
                return
            if len(text.encode("utf-8")) > PROFILE_MAX_BYTES:
                self._json(200, {"ok": False, "error": "профиль слишком большой"})
                return
            with LOCK:
                profiles = load_profiles()
                profiles[username] = text
                save_profiles(profiles)
            self._json(200, {"ok": True})
            return

        if path == "/api/presence":
            data = self._body()
            if data is None:
                self._json(400, {"ok": False, "error": "bad json"})
                return
            username = str(data.get("username", "")).strip()
            if not username:
                self._json(400, {"ok": False, "error": "no username"})
                return
            presence_add(username, str(data.get("favorite", "")),
                         data.get("epoch") or time.time(), bool(data.get("online", True)),
                         str(data.get("style", "")))
            self._json(200, {"ok": True})
            return

        if path in ("/api/cheats/add", "/api/cheats/remove"):
            if not self._auth_ok():
                self._json(401, {"error": "unauthorized"})
                return
            data = self._body()
            if data is None:
                self._json(400, {"error": "bad json"})
                return
            with LOCK:
                items = load()
                if path == "/api/cheats/add":
                    it = data.get("cheat") if isinstance(data.get("cheat"), dict) else data
                    name = str(it.get("name", "")).strip()
                    if not name:
                        self._json(400, {"error": "нужно название чита"})
                        return
                    new_id = str(it.get("id") or f"c{len(items) + 1}")
                    rec = {
                        "id": new_id,
                        "name": name[:64],
                        "desc": str(it.get("desc", ""))[:300],
                        "url": str(it.get("url", ""))[:500],
                        "image": str(it.get("image", ""))[:500],
                        "author": str(it.get("author", ""))[:64],
                        "created": int(time.time()),
                    }
                    dup = next((i for i, x in enumerate(items)
                                if str(x.get("id")) == new_id or
                                (x.get("name") == rec["name"] and x.get("author") == rec["author"])),
                               None)
                    if dup is None:
                        items.append(rec)
                    else:
                        items[dup] = rec
                    save(items)
                    self._json(200, {"ok": True, "count": len(items), "id": new_id})
                    return
                # remove
                rid = str(data.get("id", ""))
                items = [x for x in items if str(x.get("id")) != rid]
                save(items)
                self._json(200, {"ok": True, "count": len(items)})
                return

        if path != "/api/cheats":
            self._json(404, {"error": "not found"})
            return
        if not self._auth_ok():
            self._json(401, {"error": "unauthorized"})
            return
        length = int(self.headers.get("Content-Length") or 0)
        raw = self.rfile.read(length) if length else b"{}"
        try:
            data = json.loads(raw.decode("utf-8") or "{}")
        except (json.JSONDecodeError, UnicodeDecodeError):
            self._json(400, {"error": "bad json"})
            return
        items = data.get("cheats") if isinstance(data, dict) else data
        if not isinstance(items, list):
            self._json(400, {"error": "expected {cheats:[...]}"})
            return
        clean = []
        for it in items:
            if not isinstance(it, dict):
                continue
            name = str(it.get("name", "")).strip()
            if not name:
                continue
            clean.append({
                "id": str(it.get("id") or f"c{len(clean) + 1}"),
                "name": name[:64],
                "desc": str(it.get("desc", ""))[:300],
                "url": str(it.get("url", ""))[:500],
                "image": str(it.get("image", ""))[:500],
                "author": str(it.get("author", ""))[:64],
            })
        with LOCK:
            save(clean)
        self._json(200, {"ok": True, "count": len(clean)})

    def log_message(self, fmt, *args):
        print("[api]", fmt % args, flush=True)


def _dir_writable(path):
    d = os.path.dirname(os.path.abspath(path))
    try:
        os.makedirs(d, exist_ok=True)
        probe = os.path.join(d, ".write_probe")
        with open(probe, "w") as f:
            f.write("ok")
        os.remove(probe)
        return True
    except OSError:
        return False


def _check_storage():
    """Если папка данных (например, /var/data) недоступна — пишем рядом с кодом, сервер не падает.
    В этом случае storage_persistent=false: данные переживут только текущий запуск."""
    global DATA_FILE, USERS_FILE, PROFILES_FILE, BADGES_FILE, STORAGE_PERSISTENT
    paths = [DATA_FILE, USERS_FILE, PROFILES_FILE, BADGES_FILE]
    if all(_dir_writable(p) for p in paths):
        STORAGE_PERSISTENT = True
        return
    STORAGE_PERSISTENT = False
    base = os.path.dirname(os.path.abspath(__file__))
    DATA_FILE = os.path.join(base, "cheats.json")
    USERS_FILE = os.path.join(base, "users.json")
    PROFILES_FILE = os.path.join(base, "profiles.json")
    BADGES_FILE = os.path.join(base, "badges.json")
    print("[api] ВНИМАНИЕ: папка данных недоступна, данные НЕ постоянные: " + base, flush=True)


if __name__ == "__main__":
    _check_storage()
    port = int(os.environ.get("PORT", "10000"))
    print(f"[api] listening on 0.0.0.0:{port}, data={DATA_FILE}, persistent={STORAGE_PERSISTENT}", flush=True)
    ThreadingHTTPServer(("0.0.0.0", port), Handler).serve_forever()
