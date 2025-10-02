HBNM

HBNM is a lightweight web server built on Drogon. It supports reverse proxying, static file serving, and read-only SQLite querying, designed to work well with Astro/React frontends. The binary name is `hbnm`.

Features
- Root delivery: switchable precedence between proxy and document root
- Static serving: common static file types
- Read-only SQLite API: send a SELECT to `POST /api/{db}.sqlite` and get JSON rows back
- Access-log API: `GET /api/log` (admin role)
- Rate limiting: on/off and thresholds from config
- Allowed origins: merge from config/env/CLI
- Standardized JSON responses for success and error

Build
- Dependencies: Drogon, SQLite3, CMake 3.22+
- Steps:
  - `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release`
  - `cmake --build build -j`
  - `compile_commands.json` is created/linked at repository root

Run examples
- Static only: `./build/hbnm --doc-root ./public --proxy-prefer off`
- Proxy first: `./build/hbnm --proxy http://127.0.0.1:4321 --doc-root ./public --proxy-prefer on`
- Require read role at root: `./build/hbnm --root-require-read on`

Configuration
- Default file: `config/server.json` (copied to `build/config/server.json` at build time)
- Precedence: CLI > ENV > config > defaults
- Common ENV:
  - `PORT`, `PROXY_URL`, `PROXY_PREFER`, `DOC_ROOT`, `ROOT_REQUIRE_READ`
  - `ALLOWED_ORIGINS`, `RATE_LIMIT_ENABLED`, `RATE_LIMIT_PUBLIC_MAX/WINDOW`, `RATE_LIMIT_API_MAX/WINDOW`
  - `DB_QUERY_TIMEOUT_MS`, `DB_QUERY_MAX_ROWS`

API Overview
- `POST /api/{db}.sqlite`:
  - Body: single SELECT (WITH supported)
  - Limits on rows/time; exceeding returns an error
  - Auth: IP whitelist or API key (read/write/admin)
- `GET /api/log` (admin role)

Service (systemd)
- Template: `docs/systemd/hbnm.service`
- Example: place to `/etc/systemd/system/hbnm.service` and `systemctl enable --now hbnm`

Docs
- Spec (JP): `docs/spec.md`
- Error codes (EN/JA): `docs/api_errors.md`, `docs/api_errors-ja.md`

CLI and ENV Reference

- Precedence: CLI > ENV > config (`config/server.json`) > built-in defaults

- Server
  - `--port <num>` / `-p <num>`
    - ENV: `PORT`
    - Config: `port`
  - `--proxy <url>` / `--proxy-url <url>`
    - ENV: `PROXY_URL`
    - Config: `proxy_url`
  - `--proxy-prefer on|off`
    - ENV: `PROXY_PREFER=1|0`
    - Config: `proxy_prefer` (default: true)
  - `--doc-root <path>`
    - ENV: `DOC_ROOT`
    - Config: `doc_root`
  - `--root-require-read on|off`
    - ENV: `ROOT_REQUIRE_READ=1|0`
    - Config: `root_require_read` (default: false)

- CORS / Allowed Origins
  - `--allow-origin <origin>` (repeatable)
    - ENV: `ALLOWED_ORIGINS` (comma-separated)
    - Config: `allowed_origins` (array)
  - Merge strategy: all sources are combined and de-duplicated; filters load this set at startup.

- Rate Limit
  - Toggle: `--rate-limit on|off`
    - ENV: `RATE_LIMIT_ENABLED=1|0`
    - Config: `rate_limit.enabled` (default: true)
  - Thresholds (config only; exported to ENV at runtime):
    - Public: `rate_limit.public.max`, `rate_limit.public.window_seconds`
      - Runtime ENV (autofilled): `RATE_LIMIT_PUBLIC_MAX`, `RATE_LIMIT_PUBLIC_WINDOW`
    - API: `rate_limit.api.max`, `rate_limit.api.window_seconds`
      - Runtime ENV (autofilled): `RATE_LIMIT_API_MAX`, `RATE_LIMIT_API_WINDOW`

- DB Query (read-only / SELECT)
  - Config: `db_query.timeout_ms`, `db_query.max_rows`
  - ENV (optional overrides): `DB_QUERY_TIMEOUT_MS`, `DB_QUERY_MAX_ROWS`
  - Endpoint: `POST /api/{db}.sqlite` (single SELECT/WITH only; limits enforced)

Notes
- Bool ENV values are strict: `1` means true; `0` means false. Other strings are treated conservatively (e.g., `off/false/0` disable rate limit).
- For development, proxy to local dev servers:
  - Same container: `PROXY_URL=http://127.0.0.1:3000`
  - Docker Compose: `PROXY_URL=http://astro:3000`
