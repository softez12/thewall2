"""
The Wall Loader — сервер библиотеки читов и аккаунтов (v2).

Один файл, только стандартная библиотека Python: ничего ставить не нужно.
Хранилище — SQLite (WAL). Данные лежат в каталоге DATA_DIR.

Запуск локально:
    python server/app.py                # http://127.0.0.1:10000
    PORT=8080 DATA_DIR=./data python server/app.py

Переменные окружения:
    PORT         порт (Render передаёт сам)
    DATA_DIR     каталог с library.db (+ импорт старых *.json)
    API_TOKEN    токен администратора: без него нельзя менять список читов
    ALLOW_ORIGIN CORS-Origin (по умолчанию *)
    READ_ONLY    =1 — запретить регистрацию

API (совместим с лаунчером 4.x):
    GET  /                     -> страница состояния (открыть в браузере)
    GET  /api/health           -> {"ok", "cheats", "users", "uptime", "version"}
    GET  /api/cheats[?q=]      -> {"cheats":[...], "count":N}
    POST /api/cheats/add       <- {"cheat":{...}}      (нужен токен, если задан)
    POST /api/cheats/remove    <- {"id":"..."}         (нужен токен)
    POST /api/cheats           <- {"cheats":[...]}     (полная замена, нужен токен)
    POST /api/cheats/<id>/download -> {"ok":true,"downloads":N}
    POST /api/register         <- {"username","password","email"} -> {"ok":true}
    POST /api/login            <- {"username","password"} -> {"ok":true,"token":"..."}
    POST /api/logout           <- {"token":"..."}
    POST /api/password         <- {"token","old","new"}
    GET  /api/me[?token=...]   -> {"ok":true,"username","email"}
    GET  /api/users            -> {"users":[{username,email,created}], "count":N}
    POST /api/presence         <- {"username","favorite","epoch","online"}
    GET  /api/presence[?fmt=lines] -> {"peers":[...]} | строки
    GET  /api/stats            -> сводка
"""
import hashlib
import hmac
import json
import os
import re
import secrets
import signal
import sqlite3
import sys
import tempfile
import threading
import time
from collections import deque
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

VERSION = "2.0"
STARTED = time.time()

HERE = os.path.dirname(os.path.abspath(__file__))


def _writable(path: str) -> bool:
    """Каталог существует/создаётся и в него реально можно писать."""
    try:
        os.makedirs(path, exist_ok=True)
        probe = os.path.join(path, ".write_test")
        with open(probe, "w", encoding="utf-8") as f:
            f.write("ok")
        os.remove(probe)
        return True
    except OSError:
        return False


def _pick_data_dir() -> str:
    """Выбирает каталог для базы так, чтобы сервер НЕ падал при старте.

    Частая ошибка деплоя: указали DATA_DIR=/var/data, но диск не подключён —
    каталог недоступен, и процесс завершается с кодом 1. Здесь мы мягко
    откатываемся на локальный каталог и пишем об этом в лог.
    """
    candidates = []
    env = os.environ.get("DATA_DIR", "").strip()
    if env:
        candidates.append(env)
    candidates += ["/var/data", os.path.join(HERE, "data"),
                   os.path.join(os.getcwd(), "data"), tempfile.gettempdir()]
    for path in candidates:
        if _writable(path):
            if env and os.path.abspath(path) != os.path.abspath(env):
                print("[api] ВНИМАНИЕ: DATA_DIR=%s недоступен (нет диска?), "
                      "использую %s" % (env, path), flush=True)
            return path
    return tempfile.gettempdir()


DATA_DIR = _pick_data_dir()
DB_PATH = os.path.join(DATA_DIR, "library.db")
API_TOKEN = os.environ.get("API_TOKEN", "").strip()
ALLOW_ORIGIN = os.environ.get("ALLOW_ORIGIN", "*").strip() or "*"
READ_ONLY = os.environ.get("READ_ONLY", "") in ("1", "true", "yes")

WINDOW = 30        # окно активности присутствия, сек
SESSION_TTL = 30 * 24 * 3600
PBKDF2_ITER = 120_000

_local = threading.local()
_write_lock = threading.Lock()
_rate = {}
_rate_lock = threading.Lock()


# ----------------------------------------------------------------- база
def db() -> sqlite3.Connection:
    conn = getattr(_local, "conn", None)
    if conn is None:
        os.makedirs(DATA_DIR, exist_ok=True)
        conn = sqlite3.connect(DB_PATH, timeout=15, check_same_thread=False)
        conn.row_factory = sqlite3.Row
        conn.execute("PRAGMA journal_mode=WAL")
        conn.execute("PRAGMA synchronous=NORMAL")
        conn.execute("PRAGMA busy_timeout=8000")
        _local.conn = conn
    return conn


SCHEMA = """
CREATE TABLE IF NOT EXISTS cheats (
    id TEXT PRIMARY KEY,
    name TEXT NOT NULL,
    desc TEXT DEFAULT '',
    url TEXT DEFAULT '',
    image TEXT DEFAULT '',
    author TEXT DEFAULT '',
    created INTEGER DEFAULT 0,
    downloads INTEGER DEFAULT 0
);
CREATE TABLE IF NOT EXISTS users (
    username TEXT PRIMARY KEY COLLATE NOCASE,
    pass_hash TEXT NOT NULL,
    algo TEXT DEFAULT 'pbkdf2',
    email TEXT DEFAULT '',
    created INTEGER DEFAULT 0,
    last_login INTEGER DEFAULT 0,
    banned INTEGER DEFAULT 0
);
CREATE TABLE IF NOT EXISTS sessions (
    token TEXT PRIMARY KEY,
    username TEXT NOT NULL,
    created INTEGER DEFAULT 0
);
CREATE TABLE IF NOT EXISTS presence (
    username TEXT PRIMARY KEY COLLATE NOCASE,
    favorite TEXT DEFAULT '',
    epoch INTEGER DEFAULT 0,
    online INTEGER DEFAULT 0
);
CREATE TABLE IF NOT EXISTS meta (k TEXT PRIMARY KEY, v TEXT);
"""


def init_db():
    with _write_lock:
        c = db()
        c.executescript(SCHEMA)
        c.commit()
    migrate_json()


def migrate_json():
    """Переносит старые cheats.json / users.json в SQLite (один раз)."""
    c = db()
    done = c.execute("SELECT v FROM meta WHERE k='migrated_json'").fetchone()
    if done:
        return
    for path in (os.path.join(HERE, "cheats.json"), os.path.join(DATA_DIR, "cheats.json")):
        try:
            with open(path, "r", encoding="utf-8") as f:
                raw = json.load(f)
            items = raw.get("cheats", []) if isinstance(raw, dict) else raw
            for it in items or []:
                if not isinstance(it, dict) or not str(it.get("name", "")).strip():
                    continue
                c.execute(
                    "INSERT OR IGNORE INTO cheats(id,name,desc,url,image,author,created) "
                    "VALUES(?,?,?,?,?,?,?)",
                    (
                        str(it.get("id") or "c" + secrets.token_hex(4)),
                        str(it.get("name"))[:64],
                        str(it.get("desc", ""))[:300],
                        str(it.get("url", ""))[:500],
                        str(it.get("image", ""))[:500],
                        str(it.get("author", ""))[:64],
                        int(it.get("created") or time.time()),
                    ),
                )
        except (FileNotFoundError, json.JSONDecodeError, OSError):
            pass
    for path in (os.path.join(HERE, "users.json"), os.path.join(DATA_DIR, "users.json")):
        try:
            with open(path, "r", encoding="utf-8") as f:
                users = json.load(f)
            if not isinstance(users, dict):
                continue
            for name, rec in users.items():
                if not isinstance(rec, dict) or not rec.get("pass_sha256"):
                    continue
                c.execute(
                    "INSERT OR IGNORE INTO users(username,pass_hash,algo,email,created) "
                    "VALUES(?,?,'sha256',?,?)",
                    (name, rec["pass_sha256"], str(rec.get("email", ""))[:120],
                     int(rec.get("created") or time.time())),
                )
        except (FileNotFoundError, json.JSONDecodeError, OSError):
            pass
    c.execute("INSERT OR REPLACE INTO meta(k,v) VALUES('migrated_json','1')")
    c.commit()


# ------------------------------------------------------------- пароли
def hash_pbkdf2(password: str) -> str:
    salt = secrets.token_hex(16)
    digest = hashlib.pbkdf2_hmac("sha256", password.encode("utf-8"), salt.encode("utf-8"), PBKDF2_ITER)
    return f"pbkdf2${PBKDF2_ITER}${salt}${digest.hex()}"


def legacy_sha256(username: str, password: str) -> str:
    return hashlib.sha256(("thewall2$" + username + "$" + password).encode("utf-8")).hexdigest()


def verify_password(username: str, password: str, stored: str, algo: str):
    """-> (ok, нужно_обновить_хэш)"""
    if algo == "sha256" or stored.count("$") == 0:
        ok = hmac.compare_digest(stored, legacy_sha256(username, password))
        return ok, ok          # при успехе перезапишем на pbkdf2
    try:
        _, iters, salt, digest = stored.split("$", 3)
        calc = hashlib.pbkdf2_hmac("sha256", password.encode("utf-8"), salt.encode("utf-8"), int(iters))
        return hmac.compare_digest(calc.hex(), digest), False
    except (ValueError, TypeError):
        return False, False


def issue_token(username: str) -> str:
    token = secrets.token_urlsafe(32)
    c = db()
    c.execute("INSERT INTO sessions(token,username,created) VALUES(?,?,?)",
              (token, username, int(time.time())))
    c.execute("DELETE FROM sessions WHERE created < ?", (int(time.time()) - SESSION_TTL,))
    c.commit()
    return token


def user_by_token(token: str):
    if not token:
        return None
    row = db().execute(
        "SELECT u.* FROM sessions s JOIN users u ON u.username = s.username "
        "WHERE s.token = ? AND s.created > ?",
        (token, int(time.time()) - SESSION_TTL),
    ).fetchone()
    return row


# ------------------------------------------------------------ чистка
def rate_ok(bucket: str, limit: int, per_sec: int) -> bool:
    now = time.time()
    with _rate_lock:
        q = _rate.setdefault(bucket, deque())
        while q and now - q[0] > per_sec:
            q.popleft()
        if len(q) >= limit:
            return False
        q.append(now)
    return True


# ------------------------------------------------------------ хелперы
def clean_cheat(it: dict) -> dict:
    return {
        "id": str(it.get("id") or "c" + secrets.token_hex(4))[:40],
        "name": str(it.get("name", "")).strip()[:64],
        "desc": str(it.get("desc", ""))[:300],
        "url": str(it.get("url", ""))[:500],
        "image": str(it.get("image", ""))[:500],
        "author": str(it.get("author", ""))[:64],
        "created": int(it.get("created") or time.time()),
    }


def cheat_row(row) -> dict:
    return {
        "id": row["id"], "name": row["name"], "desc": row["desc"], "url": row["url"],
        "image": row["image"], "author": row["author"], "created": row["created"],
        "downloads": row["downloads"],
    }


def presence_list():
    now = time.time()
    rows = db().execute("SELECT * FROM presence ORDER BY username").fetchall()
    out = []
    for r in rows:
        fresh = (now - r["epoch"]) < WINDOW
        out.append({
            "username": r["username"],
            "favorite": r["favorite"],
            "online": bool(r["online"]) and fresh,
            "epoch": r["epoch"],
        })
    out.sort(key=lambda p: (not p["online"], p["username"].lower()))
    return out


USER_RE = re.compile(r"[\w.\-А-Яа-яЁё]{2,24}", re.UNICODE)


# ------------------------------------------------------------ сервер
class Handler(BaseHTTPRequestHandler):
    server_version = "TheWallLibrary/" + VERSION
    protocol_version = "HTTP/1.1"

    # ---------------- ответы ----------------
    def _common(self, code: int, ctype: str, body: bytes):
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Access-Control-Allow-Origin", ALLOW_ORIGIN)
        self.send_header("Access-Control-Allow-Headers", "Content-Type, Authorization")
        self.send_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS")
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(body)

    def _json(self, code: int, payload):
        self._common(code, "application/json; charset=utf-8",
                     json.dumps(payload, ensure_ascii=False).encode("utf-8"))

    def _text(self, code: int, text: str, ctype="text/plain; charset=utf-8"):
        self._common(code, ctype, text.encode("utf-8"))

    def _body(self):
        try:
            length = int(self.headers.get("Content-Length") or 0)
        except ValueError:
            length = 0
        if length <= 0:
            return {}
        if length > 1_000_000:
            return None
        raw = self.rfile.read(length)
        try:
            data = json.loads(raw.decode("utf-8") or "{}")
        except (json.JSONDecodeError, UnicodeDecodeError):
            return None
        return data if isinstance(data, dict) else None

    def _bearer(self) -> str:
        got = self.headers.get("Authorization", "")
        if got.lower().startswith("bearer "):
            return got[7:].strip()
        return ""

    def _admin_ok(self) -> bool:
        if not API_TOKEN:
            return True
        return hmac.compare_digest(self._bearer(), API_TOKEN)

    def _ip(self) -> str:
        fwd = self.headers.get("X-Forwarded-For", "")
        return (fwd.split(",")[0].strip() if fwd else self.client_address[0]) or "?"

    def log_message(self, fmt, *args):
        sys.stdout.write("[api] %s %s\n" % (self._ip(), fmt % args))
        sys.stdout.flush()

    # ---------------- GET ----------------
    def do_OPTIONS(self):
        self._json(204, {})

    def do_HEAD(self):
        self.do_GET()

    def do_GET(self):
        try:
            self._get()
        except Exception as exc:                     # noqa: BLE001
            print("[api] GET error:", repr(exc), flush=True)
            self._json(500, {"ok": False, "error": "internal error"})

    def _get(self):
        path = self.path.split("?")[0].rstrip("/") or "/"
        query = self.path.split("?", 1)[1] if "?" in self.path else ""

        if path in ("/", "/index", "/api"):
            self._text(200, self._status_html(), "text/html; charset=utf-8")
            return
        if path in ("/api/health", "/health"):
            c = db()
            self._json(200, {
                "ok": True,
                "version": VERSION,
                "cheats": c.execute("SELECT COUNT(*) n FROM cheats").fetchone()["n"],
                "users": c.execute("SELECT COUNT(*) n FROM users").fetchone()["n"],
                "uptime": int(time.time() - STARTED),
                "storage": "sqlite",
                "read_only": READ_ONLY,
            })
            return
        if path == "/api/cheats":
            c = db()
            q = ""
            for part in query.split("&"):
                if part.startswith("q="):
                    q = part[2:].strip()
            if q:
                like = "%" + q.replace("%", "") + "%"
                rows = c.execute(
                    "SELECT * FROM cheats WHERE name LIKE ? OR desc LIKE ? OR author LIKE ? "
                    "ORDER BY created DESC", (like, like, like)).fetchall()
            else:
                rows = c.execute("SELECT * FROM cheats ORDER BY created ASC").fetchall()
            items = [cheat_row(r) for r in rows]
            self._json(200, {"cheats": items, "count": len(items)})
            return
        if path == "/api/users":
            rows = db().execute(
                "SELECT username,email,created FROM users ORDER BY username").fetchall()
            self._json(200, {
                "count": len(rows),
                "users": [{"username": r["username"], "email": r["email"],
                           "created": r["created"]} for r in rows],
            })
            return
        if path == "/api/presence":
            peers = presence_list()
            if "fmt=lines" in query:
                lines = "\n".join(
                    '%s|%s|%s|%d' % (p["username"], "online" if p["online"] else "offline",
                                     p["favorite"], int(p["epoch"])) for p in peers)
                self._text(200, lines)
            else:
                self._json(200, {"peers": peers, "count": len(peers)})
            return
        if path == "/api/stats":
            c = db()
            top = c.execute("SELECT name,downloads FROM cheats ORDER BY downloads DESC LIMIT 5").fetchall()
            self._json(200, {
                "cheats": c.execute("SELECT COUNT(*) n FROM cheats").fetchone()["n"],
                "users": c.execute("SELECT COUNT(*) n FROM users").fetchone()["n"],
                "online": sum(1 for p in presence_list() if p["online"]),
                "top": [{"name": r["name"], "downloads": r["downloads"]} for r in top],
            })
            return
        if path == "/api/export":
            if not self._admin_ok():
                self._json(401, {"ok": False, "error": "unauthorized"})
                return
            c = db()
            self._json(200, {
                "ok": True,
                "cheats": [cheat_row(r) for r in c.execute("SELECT * FROM cheats ORDER BY created").fetchall()],
                "users": [{"username": r["username"], "pass_hash": r["pass_hash"], "algo": r["algo"],
                           "email": r["email"], "created": r["created"]}
                          for r in c.execute("SELECT * FROM users ORDER BY username").fetchall()],
            })
            return

        if path == "/api/me":
            token = self._bearer()
            if not token:
                for part in query.split("&"):
                    if part.startswith("token="):
                        token = part[6:]
            row = user_by_token(token)
            if not row:
                self._json(401, {"ok": False, "error": "сессия истекла"})
                return
            self._json(200, {"ok": True, "username": row["username"], "email": row["email"],
                             "created": row["created"]})
            return

        self._json(404, {"ok": False, "error": "not found", "path": path})

    # ---------------- POST ----------------
    def do_POST(self):
        try:
            self._post()
        except Exception as exc:                     # noqa: BLE001
            print("[api] POST error:", repr(exc), flush=True)
            self._json(500, {"ok": False, "error": "internal error"})

    def _post(self):
        path = self.path.split("?")[0].rstrip("/")
        data = self._body()
        if data is None:
            self._json(400, {"ok": False, "error": "bad json"})
            return

        # ---------- аккаунты ----------
        if path == "/api/register":
            if READ_ONLY:
                self._json(200, {"ok": False, "error": "регистрация временно закрыта"})
                return
            if not rate_ok("reg:" + self._ip(), 10, 3600):
                self._json(200, {"ok": False, "error": "слишком много попыток, подождите"})
                return
            username = str(data.get("username", "")).strip()
            password = str(data.get("password", ""))
            email = str(data.get("email", "")).strip()[:120]
            if not USER_RE.fullmatch(username):
                self._json(200, {"ok": False, "error": "имя: 2-24 символа, без пробелов"})
                return
            if len(password) < 4:
                self._json(200, {"ok": False, "error": "пароль слишком короткий (минимум 4)"})
                return
            c = db()
            if c.execute("SELECT 1 FROM users WHERE username = ?", (username,)).fetchone():
                self._json(200, {"ok": False, "error": "это имя уже занято"})
                return
            with _write_lock:
                c.execute(
                    "INSERT INTO users(username,pass_hash,algo,email,created,last_login) "
                    "VALUES(?,?,'pbkdf2',?,?,?)",
                    (username, hash_pbkdf2(password), email, int(time.time()), int(time.time())))
                c.execute("INSERT OR IGNORE INTO presence(username,favorite,epoch,online) "
                          "VALUES(?,'',?,0)", (username, int(time.time())))
                c.commit()
            token = issue_token(username)
            self._json(200, {"ok": True, "username": username, "email": email, "token": token})
            return

        if path == "/api/login":
            if not rate_ok("login:" + self._ip(), 20, 300):
                self._json(200, {"ok": False, "error": "слишком много попыток входа"})
                return
            username = str(data.get("username", "")).strip()
            password = str(data.get("password", ""))
            row = db().execute("SELECT * FROM users WHERE username = ?", (username,)).fetchone()
            if not row:
                self._json(200, {"ok": False, "error": "аккаунт не найден на сервере"})
                return
            if row["banned"]:
                self._json(200, {"ok": False, "error": "аккаунт заблокирован"})
                return
            ok, upgrade = verify_password(username, password, row["pass_hash"], row["algo"])
            if not ok:
                self._json(200, {"ok": False, "error": "неверное имя или пароль"})
                return
            c = db()
            with _write_lock:
                if upgrade:
                    c.execute("UPDATE users SET pass_hash=?, algo='pbkdf2' WHERE username=?",
                              (hash_pbkdf2(password), row["username"]))
                c.execute("UPDATE users SET last_login=? WHERE username=?",
                          (int(time.time()), row["username"]))
                c.commit()
            token = issue_token(row["username"])
            self._json(200, {"ok": True, "username": row["username"],
                             "email": row["email"], "token": token})
            return

        if path == "/api/logout":
            token = str(data.get("token") or self._bearer())
            c = db()
            with _write_lock:
                c.execute("DELETE FROM sessions WHERE token=?", (token,))
                c.commit()
            self._json(200, {"ok": True})
            return

        if path == "/api/password":
            row = user_by_token(str(data.get("token") or self._bearer()))
            if not row:
                self._json(401, {"ok": False, "error": "сессия истекла"})
                return
            ok, _ = verify_password(row["username"], str(data.get("old", "")),
                                    row["pass_hash"], row["algo"])
            new = str(data.get("new", ""))
            if not ok:
                self._json(200, {"ok": False, "error": "старый пароль неверный"})
                return
            if len(new) < 4:
                self._json(200, {"ok": False, "error": "новый пароль слишком короткий"})
                return
            c = db()
            with _write_lock:
                c.execute("UPDATE users SET pass_hash=?, algo='pbkdf2' WHERE username=?",
                          (hash_pbkdf2(new), row["username"]))
                c.execute("DELETE FROM sessions WHERE username=?", (row["username"],))
                c.commit()
            self._json(200, {"ok": True})
            return

        if path == "/api/import":
            if not self._admin_ok():
                self._json(401, {"ok": False, "error": "unauthorized"})
                return
            c = db()
            n_c = n_u = 0
            with _write_lock:
                for it in (data.get("cheats") or []):
                    if not isinstance(it, dict) or not str(it.get("name", "")).strip():
                        continue
                    rec = clean_cheat(it)
                    c.execute(
                        "INSERT INTO cheats(id,name,desc,url,image,author,created) "
                        "VALUES(?,?,?,?,?,?,?) ON CONFLICT(id) DO UPDATE SET "
                        "name=excluded.name,desc=excluded.desc,url=excluded.url,"
                        "image=excluded.image,author=excluded.author",
                        (rec["id"], rec["name"], rec["desc"], rec["url"],
                         rec["image"], rec["author"], rec["created"]))
                    n_c += 1
                for u in (data.get("users") or []):
                    if not isinstance(u, dict) or not u.get("username") or not u.get("pass_hash"):
                        continue
                    c.execute(
                        "INSERT OR IGNORE INTO users(username,pass_hash,algo,email,created) "
                        "VALUES(?,?,?,?,?)",
                        (str(u["username"])[:24], str(u["pass_hash"]), str(u.get("algo") or "sha256"),
                         str(u.get("email", ""))[:120], int(u.get("created") or time.time())))
                    n_u += 1
                c.commit()
            self._json(200, {"ok": True, "cheats": n_c, "users": n_u})
            return

        # ---------- присутствие ----------
        if path == "/api/presence":
            username = str(data.get("username", "")).strip()
            if not username:
                self._json(400, {"ok": False, "error": "no username"})
                return
            c = db()
            with _write_lock:
                c.execute(
                    "INSERT INTO presence(username,favorite,epoch,online) VALUES(?,?,?,?) "
                    "ON CONFLICT(username) DO UPDATE SET favorite=excluded.favorite, "
                    "epoch=excluded.epoch, online=excluded.online",
                    (username, str(data.get("favorite", ""))[:64],
                     int(data.get("epoch") or time.time()),
                     1 if data.get("online", True) else 0))
                c.commit()
            self._json(200, {"ok": True})
            return

        # ---------- читы ----------
        if path == "/api/cheats/add":
            if not self._admin_ok():
                self._json(401, {"ok": False, "error": "unauthorized"})
                return
            it = data.get("cheat") if isinstance(data.get("cheat"), dict) else data
            rec = clean_cheat(it)
            if not rec["name"]:
                self._json(400, {"ok": False, "error": "нужно название чита"})
                return
            c = db()
            with _write_lock:
                old = c.execute("SELECT id FROM cheats WHERE id=? OR (name=? AND author=?)",
                                (rec["id"], rec["name"], rec["author"])).fetchone()
                if old:
                    rec["id"] = old["id"]
                    c.execute("UPDATE cheats SET name=?,desc=?,url=?,image=?,author=? WHERE id=?",
                              (rec["name"], rec["desc"], rec["url"], rec["image"],
                               rec["author"], rec["id"]))
                else:
                    c.execute("INSERT INTO cheats(id,name,desc,url,image,author,created) "
                              "VALUES(?,?,?,?,?,?,?)",
                              (rec["id"], rec["name"], rec["desc"], rec["url"],
                               rec["image"], rec["author"], rec["created"]))
                c.commit()
                total = c.execute("SELECT COUNT(*) n FROM cheats").fetchone()["n"]
            self._json(200, {"ok": True, "id": rec["id"], "count": total})
            return

        if path == "/api/cheats/remove":
            if not self._admin_ok():
                self._json(401, {"ok": False, "error": "unauthorized"})
                return
            rid = str(data.get("id", ""))
            c = db()
            with _write_lock:
                c.execute("DELETE FROM cheats WHERE id=?", (rid,))
                c.commit()
                total = c.execute("SELECT COUNT(*) n FROM cheats").fetchone()["n"]
            self._json(200, {"ok": True, "count": total})
            return

        if path.startswith("/api/cheats/") and path.endswith("/download"):
            cid = path[len("/api/cheats/"):-len("/download")]
            c = db()
            with _write_lock:
                c.execute("UPDATE cheats SET downloads = downloads + 1 WHERE id=?", (cid,))
                c.commit()
                row = c.execute("SELECT downloads FROM cheats WHERE id=?", (cid,)).fetchone()
            if not row:
                self._json(404, {"ok": False, "error": "чит не найден"})
                return
            self._json(200, {"ok": True, "downloads": row["downloads"]})
            return

        if path == "/api/cheats":
            if not self._admin_ok():
                self._json(401, {"ok": False, "error": "unauthorized"})
                return
            items = data.get("cheats") if isinstance(data.get("cheats"), list) else None
            if items is None:
                self._json(400, {"ok": False, "error": "expected {cheats:[...]}"})
                return
            clean = [clean_cheat(it) for it in items if isinstance(it, dict)
                     and str(it.get("name", "")).strip()]
            c = db()
            with _write_lock:
                c.execute("DELETE FROM cheats")
                for rec in clean:
                    c.execute("INSERT INTO cheats(id,name,desc,url,image,author,created) "
                              "VALUES(?,?,?,?,?,?,?)",
                              (rec["id"], rec["name"], rec["desc"], rec["url"],
                               rec["image"], rec["author"], rec["created"]))
                c.commit()
            self._json(200, {"ok": True, "count": len(clean)})
            return

        self._json(404, {"ok": False, "error": "not found", "path": path})

    # ---------------- страница состояния ----------------
    def _status_html(self) -> str:
        c = db()
        cheats = c.execute("SELECT COUNT(*) n FROM cheats").fetchone()["n"]
        users = c.execute("SELECT COUNT(*) n FROM users").fetchone()["n"]
        online = sum(1 for p in presence_list() if p["online"])
        up = int(time.time() - STARTED)
        html = """<!doctype html><html lang="ru"><head><meta charset="utf-8">
<title>The Wall · сервер библиотеки</title>
<style>
body{margin:0;font:15px/1.5 -apple-system,Segoe UI,Roboto,sans-serif;color:#e9edf5;
background:radial-gradient(1200px 600px at 50% -10%,#1d2a44,#0a0f18 60%);min-height:100vh;
display:flex;align-items:center;justify-content:center}
.card{width:min(560px,92vw);padding:28px 30px;border-radius:20px;background:rgba(255,255,255,.04);
border:1px solid rgba(255,255,255,.08);box-shadow:0 30px 80px rgba(0,0,0,.5)}
h1{margin:0 0 4px;font-size:22px;letter-spacing:.5px}
.badge{display:inline-block;padding:3px 10px;border-radius:99px;background:#1d7a4d;font-size:12px;
font-weight:600;margin-left:8px;vertical-align:middle}
.grid{display:grid;grid-template-columns:repeat(3,1fr);gap:10px;margin:20px 0}
.cell{background:rgba(255,255,255,.05);border-radius:12px;padding:12px;text-align:center}
.n{font-size:24px;font-weight:700}.l{font-size:12px;opacity:.6}
code{background:rgba(255,255,255,.08);padding:1px 6px;border-radius:6px;font-size:13px}
ul{margin:8px 0 0 18px;padding:0;opacity:.85;font-size:13px}li{margin:3px 0}
</style></head><body><div class="card">
<h1>The Wall · сервер библиотеки<span class="badge">online</span></h1>
<div style="opacity:.65;font-size:13px">версия %VERSION% · sqlite · uptime %UPTIME%</div>
<div class="grid">
<div class="cell"><div class="n">%CHEATS%</div><div class="l">читов</div></div>
<div class="cell"><div class="n">%USERS%</div><div class="l">пользователей</div></div>
<div class="cell"><div class="n">%ONLINE%</div><div class="l">в сети</div></div>
</div>
<div style="font-size:13px;opacity:.8">Этот адрес и есть сервер для лаунчера — вставьте его в
<code>%APPDATA%\\TheWall2\\server.txt</code> (первая строка).</div>
<ul>
<li><code>GET /api/health</code> — проверка</li>
<li><code>GET /api/cheats</code> · <code>POST /api/cheats/add</code></li>
<li><code>POST /api/register</code> · <code>POST /api/login</code></li>
<li><code>GET /api/presence?fmt=lines</code></li>
</ul>
</div></body></html>"""
        return (html.replace("%VERSION%", VERSION).replace("%UPTIME%", fmt_uptime(up))
                    .replace("%CHEATS%", str(cheats)).replace("%USERS%", str(users))
                    .replace("%ONLINE%", str(online)))


def fmt_uptime(sec: int) -> str:
    if sec < 60:
        return "%d с" % sec
    if sec < 3600:
        return "%d мин" % (sec // 60)
    if sec < 86400:
        return "%d ч %d мин" % (sec // 3600, (sec % 3600) // 60)
    return "%d д %d ч" % (sec // 86400, (sec % 86400) // 3600)


def main():
    port = int(os.environ.get("PORT", "10000"))
    init_db()
    srv = ThreadingHTTPServer(("0.0.0.0", port), Handler)
    srv.daemon_threads = True

    def stop(*_):
        print("[api] shutting down", flush=True)
        try:
            srv.shutdown()
        except Exception:                      # noqa: BLE001
            pass

    try:
        signal.signal(signal.SIGTERM, stop)
        signal.signal(signal.SIGINT, stop)
    except (ValueError, AttributeError):
        pass

    print("[api] The Wall library v%s" % VERSION, flush=True)
    print("[api] python=%s cwd=%s script=%s" % (sys.version.split()[0], os.getcwd(),
                                                os.path.abspath(__file__)), flush=True)
    print("[api] listening on 0.0.0.0:%d" % port, flush=True)
    print("[api] db=%s admin_token=%s" % (DB_PATH, "on" if API_TOKEN else "off"), flush=True)
    try:
        srv.serve_forever()
    finally:
        srv.server_close()


if __name__ == "__main__":
    try:
        main()
    except SystemExit:
        raise
    except BaseException:                      # noqa: BLE001
        import traceback
        traceback.print_exc()
        print("[api] сервер остановлен из-за ошибки выше; проверь DATA_DIR / права на каталог",
              file=sys.stderr, flush=True)
        sys.exit(1)
