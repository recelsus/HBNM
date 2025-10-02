# API Error Codes

All API responses follow a common envelope:

- Success: `{ "ok": true, "data": { ... } }`
- Failure: `{ "ok": false, "error": { "code": string, "message": string } }`

Standard error codes

- `unauthorized` (401 Unauthorized)
  - Authentication/authorization failure. Details are not exposed.
- `forbidden` (403 Forbidden)
  - Insufficient permission (rarely used).
- `bad_request` (400 Bad Request)
  - Invalid request (e.g., missing parameter, invalid SQL).
- `not_found` (404 Not Found)
  - Resource does not exist (e.g., DB file not found).
- `method_not_allowed` (405 Method Not Allowed)
  - HTTP method not allowed.
- `server_error` (500 Internal Server Error)
  - Unexpected server-side error.
- `query_timeout` (408 Request Timeout)
  - Query took longer than configured timeout.
- `result_limit_exceeded` (400 Bad Request)
  - Result row count exceeded configured limit.

Notes

- For auth failures, we always return `unauthorized` to avoid leaking details (e.g., role).
- Implementation details are logged internally, not exposed in responses.
