# Installation Guide

This document describes how to build and install HBNM.

## Build (default flow)

The common three-step build is supported:

```
mkdir -p build
cd build
cmake ..
make -j
```

Notes:
- Build type follows your environment by default. To choose explicitly: `-DCMAKE_BUILD_TYPE=Release`.
- `build/config/server.json` is copied; edit as needed.
- A `compile_commands.json` link (copy on Windows) is created at the repository root.

## Run

```
./build/hbnm --doc-root /path/to/public --proxy http://127.0.0.1:4321 --proxy-prefer on
```

Main options (precedence: CLI > ENV > config > defaults):
- `--port|-p`, `PORT`, `config.port`
- `--proxy|--proxy-url`, `PROXY_URL`, `config.proxy_url`
- `--proxy-prefer on|off`, `PROXY_PREFER=1|0`, `config.proxy_prefer`
- `--doc-root`, `DOC_ROOT`, `config.doc_root`
- `--root-require-read on|off`, `ROOT_REQUIRE_READ=1|0`, `config.root_require_read`
- Allowed origins: `--allow-origin` (repeatable), `ALLOWED_ORIGINS`, `config.allowed_origins[]`
- Rate limit: `--rate-limit on|off`, `RATE_LIMIT_ENABLED=1|0`, `config.rate_limit.*`
- DB query: `config.db_query.timeout_ms`, `config.db_query.max_rows`

## Install

Assuming `CMAKE_INSTALL_PREFIX=/usr/local`:

```
cd build
sudo make install
```

Install locations:
- Binary: `${CMAKE_INSTALL_PREFIX}/bin/hbnm`
- Config: `/etc/hbnm/server.json`
- Error pages (samples): `${CMAKE_INSTALL_PREFIX}/share/hbnm/public/error/{404,502}.html`

## systemd service

Template: `docs/systemd/hbnm.service`

Example:
```
sudo cp docs/systemd/hbnm.service /etc/systemd/system/hbnm.service
sudo systemctl daemon-reload
sudo systemctl enable --now hbnm
```

Edit `ExecStart`, `WorkingDirectory`, and ENV as needed.
