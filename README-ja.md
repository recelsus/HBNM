HBNM

HBNM は Drogon ベースの軽量Webサーバーです。プロキシ/静的配信/SQLite 読み取りAPI などを備え、Astro 等のフロントエンドと組み合わせて利用できます。バイナリ名は `hbnm` です。

主な機能
- ルート配信: プロキシ優先/ドキュメントルート優先を切替可能
- 静的配信: 一般的な拡張子の静的ファイルを配信
- SQLite 読み取り専用API: `POST /api/{db}.sqlite` に SELECT を送り、結果を JSON で返却
- ログ参照API: `GET /api/log`（admin ロール）
- レート制限: ON/OFF としきい値を設定ファイルから制御
- 許可オリジン: 設定/環境変数/CLI で統合
- 標準化JSONレスポンス: 成功/失敗ともに一定形式

ビルド
- 依存: Drogon, SQLite3, CMake 3.22+
- 手順:
  - `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release`
  - `cmake --build build -j`
  - ルートに `compile_commands.json` が作成/リンクされます

起動例
- 静的のみ: `./build/hbnm --doc-root ./public --proxy-prefer off`
- プロキシ優先: `./build/hbnm --proxy http://127.0.0.1:4321 --doc-root ./public --proxy-prefer on`
- ルートに read 必須: `./build/hbnm --root-require-read on`

設定
- 既定ファイル: `config/server.json`（ビルド時に `build/config/server.json` へコピー）
- 実行時の優先度: CLI > ENV > config > 既定値
- 代表的なENV:
  - `PORT`, `PROXY_URL`, `PROXY_PREFER`, `DOC_ROOT`, `ROOT_REQUIRE_READ`
  - `ALLOWED_ORIGINS`, `RATE_LIMIT_ENABLED`, `RATE_LIMIT_PUBLIC_MAX/WINDOW`, `RATE_LIMIT_API_MAX/WINDOW`
  - `DB_QUERY_TIMEOUT_MS`, `DB_QUERY_MAX_ROWS`

API 概要
- `POST /api/{db}.sqlite`:
  - ボディに単一 SELECT（WITH 可）を送信
  - 取得行数/実行時間の制限あり。超過時はエラー
  - 認証: IP ホワイトリスト or APIキー（read/write/admin）
- `GET /api/log`（admin ロール）

サービス（systemd）
- テンプレート: `docs/systemd/hbnm.service`
- 例: `/etc/systemd/system/hbnm.service` に配置して `systemctl enable --now hbnm`

ドキュメント
- 仕様: `docs/spec.md`
- エラーコード: `docs/api_errors-ja.md`

CLI / ENV 早見表

- 優先度: CLI > ENV > config (`config/server.json`) > 既定値

- サーバー
  - `--port <num>` / `-p <num>`
    - ENV: `PORT`
    - Config: `port`
  - `--proxy <url>` / `--proxy-url <url>`
    - ENV: `PROXY_URL`
    - Config: `proxy_url`
  - `--proxy-prefer on|off`
    - ENV: `PROXY_PREFER=1|0`
    - Config: `proxy_prefer`（既定: true）
  - `--doc-root <path>`
    - ENV: `DOC_ROOT`
    - Config: `doc_root`
  - `--root-require-read on|off`
    - ENV: `ROOT_REQUIRE_READ=1|0`
    - Config: `root_require_read`（既定: false）

- 許可オリジン（CORS）
  - `--allow-origin <origin>`（複数指定可）
    - ENV: `ALLOWED_ORIGINS`（カンマ区切り）
    - Config: `allowed_origins`（配列）
  - マージ方針: 全ソースから統合し重複は除去。起動時にfiltersへロード。

- レート制限
  - ON/OFF: `--rate-limit on|off`
    - ENV: `RATE_LIMIT_ENABLED=1|0`
    - Config: `rate_limit.enabled`（既定: true）
  - しきい値（configのみ、実行時にENVへ反映）:
    - public: `rate_limit.public.max`, `rate_limit.public.window_seconds`
      - 実行時ENV: `RATE_LIMIT_PUBLIC_MAX`, `RATE_LIMIT_PUBLIC_WINDOW`
    - api: `rate_limit.api.max`, `rate_limit.api.window_seconds`
      - 実行時ENV: `RATE_LIMIT_API_MAX`, `RATE_LIMIT_API_WINDOW`

- DBクエリ（読み取り専用/SELECT）
  - Config: `db_query.timeout_ms`, `db_query.max_rows`
  - ENV（任意の上書き）: `DB_QUERY_TIMEOUT_MS`, `DB_QUERY_MAX_ROWS`
  - エンドポイント: `POST /api/{db}.sqlite`（単一SELECT/WITHのみ・上限/タイムアウトあり）

注意
- 真偽ENVの評価は厳密: `1` が真、`0` は偽。他の文字列は保守的に扱い（例: `off/false/0` はレート制限無効）。
- 開発時のプロキシ例:
  - 同一コンテナ: `PROXY_URL=http://127.0.0.1:3000`
  - Docker Compose: `PROXY_URL=http://astro:3000`
