# インストール手順

このドキュメントは、HBNM のビルドとインストールの基本手順を示します。

## ビルド（規定の手順）

以下の 3 コマンドのみでビルドできます。

```
mkdir -p build
cd build
cmake ..
make -j
```

補足:
- 既定では `Release`/`Debug` は環境の既定に依存します。切り替えたい場合は `-DCMAKE_BUILD_TYPE=Release` を付けてください。
- `build/config/server.json` がコピーされます。必要に応じて編集してください。
- ルートに `compile_commands.json` のリンク（Windowsはコピー）が作成されます。

## 実行

```
./build/hbnm --doc-root /path/to/public --proxy http://127.0.0.1:4321 --proxy-prefer on
```

主なオプション（CLI > ENV > config > 規定値の優先度で反映）:
- `--port|-p`, `PORT`, `config.port`
- `--proxy|--proxy-url`, `PROXY_URL`, `config.proxy_url`
- `--proxy-prefer on|off`, `PROXY_PREFER=1|0`, `config.proxy_prefer`
- `--doc-root`, `DOC_ROOT`, `config.doc_root`
- `--root-require-read on|off`, `ROOT_REQUIRE_READ=1|0`, `config.root_require_read`
- 許可オリジン: `--allow-origin`（複数指定可）, `ALLOWED_ORIGINS`, `config.allowed_origins[]`
- レート制限: `--rate-limit on|off`, `RATE_LIMIT_ENABLED=1|0`, `config.rate_limit.*`
- DBクエリ制限: `config.db_query.timeout_ms`, `config.db_query.max_rows`

## インストール

`CMAKE_INSTALL_PREFIX` が `/usr/local` の場合:

```
cd build
sudo make install
```

インストール先:
- バイナリ: `${CMAKE_INSTALL_PREFIX}/bin/hbnm`
- 設定: `/etc/hbnm/server.json`
- エラーページ（サンプル）: `${CMAKE_INSTALL_PREFIX}/share/hbnm/public/error/{404,502}.html`

## systemd サービス

テンプレート: `docs/systemd/hbnm.service`

例:
```
sudo cp docs/systemd/hbnm.service /etc/systemd/system/hbnm.service
sudo systemctl daemon-reload
sudo systemctl enable --now hbnm
```

必要に応じて `ExecStart`, `WorkingDirectory`, ENV を編集してください。

