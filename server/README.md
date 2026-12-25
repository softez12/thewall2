# The Wall — сервер библиотеки (v2)

Один файл на стандартной библиотеке Python: **ничего устанавливать не нужно**.
Хранит **читы** и **пользователей** в SQLite. Полностью совместим с лаунчером
4.x (те же адреса `/api/...`), поэтому менять exe не требуется — достаточно
указать новый адрес сервера.

```
server/app.py     — сам сервер (API + страница состояния)
server/data/      — локальная база (library.db), в git не попадает
render.yaml       — готовый blueprint для render.com
```

---

## 1. Что умеет

| Метод | Адрес | Что делает |
|---|---|---|
| GET | `/` | страница состояния (открывается в браузере) |
| GET | `/api/health` | `{ok, version, cheats, users, uptime}` |
| GET | `/api/cheats?q=текст` | список читов (или поиск) |
| POST | `/api/cheats/add` | добавить/обновить чит (нужен токен) |
| POST | `/api/cheats/remove` | удалить чит по `id` (нужен токен) |
| POST | `/api/cheats` | полная замена списка (нужен токен) |
| POST | `/api/cheats/<id>/download` | +1 к счётчику скачиваний |
| POST | `/api/register` | регистрация → `{ok, token}` |
| POST | `/api/login` | вход → `{ok, token}` |
| POST | `/api/logout` | выход по токену |
| POST | `/api/password` | смена пароля по сессии |
| GET | `/api/me` | кто я по токену |
| GET | `/api/users` | список пользователей |
| POST/GET | `/api/presence` | кто в сети (лаунчер) |
| GET | `/api/stats` | сводка |
| GET | `/api/export` | бэкап базы в JSON (нужен токен) |
| POST | `/api/import` | восстановление из бэкапа (нужен токен) |

Пароли — **PBKDF2-SHA256, 120 000 итераций** (старые SHA-256 хэши из
`users.json` проверяются и автоматически обновляются при входе).
Есть лимиты на регистрацию/вход (антибрутфорс), CORS, WAL-режим SQLite.

---

## 2. Запуск локально

```bash
python server/app.py                     # http://127.0.0.1:10000
PORT=8080 DATA_DIR=./data python server/app.py
API_TOKEN=мой_секрет python server/app.py   # включить защиту изменений
```

Проверка:

```bash
curl http://127.0.0.1:10000/api/health
curl -X POST http://127.0.0.1:10000/api/register \
     -d '{"username":"ShowYT","password":"ghj123","email":"me@mail.ru"}'
curl -X POST http://127.0.0.1:10000/api/cheats/add \
     -H 'Authorization: Bearer мой_секрет' \
     -d '{"cheat":{"name":"AimBot","desc":"платный","author":"ShowYT"}}'
```

---

## 3. Хостинг на render.com — по шагам

### 3.1 Залей код на GitHub

```bash
git add server render.yaml && git commit -m "server v2" && git push
```

### 3.1.5 Если деплой упал: «Exited with status 1»

Это ошибка **запуска** (код уже стартовал и упал). Три причины по частоте:

1. **Start Command не совпадает с путём файла.** Если `app.py` лежит в корне
   репозитория — `python app.py`; если в папке `server/` — `python server/app.py`.
   Проверь: Settings → **Start Command**.
2. **`DATA_DIR=/var/data`, а диск не подключён.** Каталог недоступен → падение.
   Либо добавь Disk (Settings → Disks, mount `/var/data`), либо поставь
   `DATA_DIR=./data`. Начиная с версии 2.1 сервер сам откатывается на `./data`
   и пишет в лог «ВНИМАНИЕ: DATA_DIR=... недоступен».
3. **Неверная версия Python.** Поставь `PYTHON_VERSION=3.11.9`.

Что смотреть: **Logs** (вкладка Logs → Live tail), там будет traceback.
Коммит в скриншоте `cd0ab93` — значит деплоился не тот код/настройки:
после правок нажми **Manual Deploy → Clear build cache & deploy**.

### 3.2 Создай сервис

1. Зайди на **<https://dashboard.render.com>** → **New +** → **Web Service**.
2. **Connect** репозиторий `softez12/thewall2` (дай Render доступ к GitHub).
3. Заполни:

   | Поле | Значение |
   |---|---|
   | **Name** | `thewall-library` |
   | **Region** | `Frankfurt (EU Central)` — ближе к России |
   | **Branch** | `main` (или своя ветка) |
   | **Runtime** | `Python 3` |
   | **Build Command** | `echo no-deps` |
   | **Start Command** | `python server/app.py` |
   | **Instance Type** | `Free` (для начала) |

4. **Environment Variables** → добавь:

   | Key | Value |
   |---|---|
   | `PYTHON_VERSION` | `3.11.9` |
   | `API_TOKEN` | длинный случайный секрет (например, `openssl rand -hex 24`) |
   | `DATA_DIR` | `/var/data` |

   `API_TOKEN` — это «пароль администратора»: без него никто не сможет
   добавлять/удалять читы через API. Тот же токен вписывается в лаунчер
   (вторая строка `server.txt`).

5. **Create Web Service** → ждёшь 1–2 минуты → сверху появится адрес вида
   `https://thewall-library.onrender.com`. Открой его в браузере — должна
   открыться страница состояния с цифрами (читы/пользователи/в сети).

### 3.3 Диск, чтобы данные не пропадали

На бесплатном плане файловая система эфемерная: после сна/деплоя база
пересоздаётся (пользователи и читы пропадут).

**Вариант А — платный диск (надёжно, ~$7/мес):**

1. В сервисе: **Settings → Disks → Add Disk**.
2. **Name** `data`, **Mount Path** `/var/data`, **Size** `1 GB`.
3. Ещё раз проверь, что `DATA_DIR=/var/data`.
4. **Manual Deploy → Deploy latest commit**.

Теперь `library.db` лежит на постоянном диске и переживает редеплой.

**Вариант Б — остаться на free (бесплатно):**

- Оставь `DATA_DIR` без диска (данные будут в `server/data/` внутри контейнера).
- Периодически сохраняй бэкап и восстанавливай после рестарта:

  ```bash
  curl -H "Authorization: Bearer $TOKEN" https://АДРЕС/api/export > backup.json
  curl -X POST -H "Authorization: Bearer $TOKEN" --data @backup.json https://АДРЕС/api/import
  ```

- Также помогает переезд на бесплатный Postgres (Neon / Render Postgres) —
  тогда хранилище надо заменить на `psycopg`; скажи, и я перепишу слой БД.

### 3.4 Blueprint (всё одной кнопкой)

В репозитории лежит `render.yaml`. На Render: **New + → Blueprint** → выбери
репозиторий → **Apply**. Render сам создаст сервис с нужными переменными,
health-check и диском (измени `plan: free` на `starter`, если нужен диск).

### 3.5 Не давай сервису засыпать (free-план)

Free-сервис спит через 15 минут без запросов, первый запрос после сна ~30 с —
лаунчер это переживает (таймаут 8 с и повтор), но лучше держать тёплым:

- <https://uptimerobot.com> → Monitor `HTTPS` → `https://АДРЕС/api/health`
  каждые 5 минут. Бесплатно.

### 3.6 Свой домен (необязательно)

**Settings → Custom Domain** → добавь `api.твойдомен.ru` → Render даст
CNAME-запись → прописываешь её у регистратора. HTTPS выдаётся автоматически.

---

## 4. Как переключить лаунчер на новый сервер

Адрес хранится в файле (создаётся сам при первом запуске):

```
%APPDATA%\TheWall2\server.txt
```

Строки:

```
1: https://твой-сервис.onrender.com
2: API_TOKEN (можно пусто, если не включал)
3: 1
```

Сохрани файл, перезапусти лаунчер → кнопка «Проверить» в настройках должна
показать «сервер доступен». Либо впиши адрес прямо в exe по умолчанию:
`src/api.cpp`, строка `const std::wstring kDefaultServer = L"...";` и пересобери.

---

## 5. Частые проблемы

| Симптом | Причина и решение |
|---|---|
| `404` на `/api/health` | У сервиса в Render выбран **статический сайт** или Start Command не `python server/app.py`. Проверь Settings → Start Command, затем Manual Deploy. |
| `Application failed to respond` | Сервер слушает не тот порт: он обязан брать `$PORT` (у нас так и есть). Смотри Logs. |
| Данные пропали после деплоя | Нет диска: см. 3.3. |
| `unauthorized` при добавлении чита | В `API_TOKEN` задан секрет, а в лаунчере он пустой/другой. |
| Первый запрос ~30 с | Free-план уснул: см. 3.5. |
| Кириллица «кракозябрами» | Везде `charset=utf-8`, но убедись, что клиент шлёт `Content-Type: application/json`. |

Логи: **Render → сервис → Logs** (там же видны все запросы вида
`[api] IP "GET /api/cheats HTTP/1.1" 200`).
