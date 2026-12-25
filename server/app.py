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
  GET  /api/health   -> {"ok":true}

Хранение: файл DATA_FILE (по умолчанию cheats.json рядом со скриптом).
На бесплатном плане Render диск эфемерный — данные переживут сон сервиса,
но не редеплой. Чтобы сохранялись навсегда, добавьте Persistent Disk
и укажите DATA_FILE=/var/data/cheats.json.
"""
import json
import os
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

DATA_FILE = os.environ.get("DATA_FILE", os.path.join(os.path.dirname(os.path.abspath(__file__)), "cheats.json"))
TOKEN = os.environ.get("API_TOKEN", "")  # опционально: тот же токен в лаунчере
LOCK = threading.Lock()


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
        self.wfile.write(body)

    def _auth_ok(self):
        if not TOKEN:
            return True
        got = self.headers.get("Authorization", "")
        return got == "Bearer " + TOKEN

    def do_OPTIONS(self):
        self._json(204, {})

    def do_GET(self):
        path = self.path.split("?")[0].rstrip("/")
        if path in ("/api/health", "/health", ""):
            self._json(200, {"ok": True, "count": len(load())})
            return
        if path == "/api/cheats":
            with LOCK:
                items = load()
            self._json(200, {"cheats": items, "count": len(items)})
            return
        self._json(404, {"error": "not found"})

    def do_POST(self):
        path = self.path.split("?")[0].rstrip("/")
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


if __name__ == "__main__":
    port = int(os.environ.get("PORT", "10000"))
    print(f"[api] listening on 0.0.0.0:{port}, data={DATA_FILE}", flush=True)
    ThreadingHTTPServer(("0.0.0.0", port), Handler).serve_forever()
