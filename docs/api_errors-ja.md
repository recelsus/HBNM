# API エラーコード一覧

すべてのAPIレスポンスは以下の形式で返します。

- 成功: `{ "ok": true, "data": { ... } }`
- 失敗: `{ "ok": false, "error": { "code": string, "message": string } }`

標準エラーコード

- `unauthorized` (401 Unauthorized)
  - 認証・認可に失敗した場合。詳細は返しません。
- `forbidden` (403 Forbidden)
  - アクセス権がない場合（使用箇所は限定的）。
- `bad_request` (400 Bad Request)
  - リクストが不正な場合（例: パラメータ不足、無効なSQLなど）。
- `not_found` (404 Not Found)
  - 対象リソースが存在しない場合（例: DBファイルが存在しない）。
- `method_not_allowed` (405 Method Not Allowed)
  - 許可されていないHTTPメソッドを使用した場合。
- `server_error` (500 Internal Server Error)
  - サーバ側の予期しないエラー。
- `query_timeout` (408 Request Timeout)
  - クエリの実行時間が制限を超えた場合。
- `result_limit_exceeded` (400 Bad Request)
  - 取得行数が上限（サーバ設定）を超えた場合。

備考

- 認証系の失敗は、理由を秘匿するため常に `unauthorized` を返します（roleの有無・違い等は外部に出しません）。
- 実装上の詳細メッセージはサーバ内部のログにのみ残す方針です。

