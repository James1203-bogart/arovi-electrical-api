# Arovi Electrical Engineering API

C++17 REST API built with Drogon and PostgreSQL (Supabase). The React website is in the
[`arovi-web`](../arovi-web) folder.

## Requirements

- CMake 3.20+
- C++17 compiler
- Drogon
- OpenSSL
- PostgreSQL client library (`libpq`)
- SQLite3 (only for importing the existing local database)

On macOS with Homebrew, install the build dependencies with:

```sh
brew install cmake drogon openssl@3 libpq
```

Admin sign-in uses OpenSSL for password hashing and secure session tokens.

## Build and run

```sh
cmake -S . -B build
cmake --build build --parallel
```

If the active Apple Command Line Tools cannot link against its default SDK,
configure with a compatible installed SDK, for example:

```sh
cmake -S . -B build -DCMAKE_OSX_SYSROOT=/Library/Developer/CommandLineTools/SDKs/MacOSX26.5.sdk
cmake --build build
```

The API reads a `.env` file from the project root on startup. Add your Supabase
PostgreSQL connection URL and admin credentials there. Keep the file private;
it is ignored by Git. Existing shell environment variables take precedence
over values in `.env`.

```sh
AROVI_ADMIN_USERNAME=your-admin-username
AROVI_ADMIN_PASSWORD=your-unique-password-with-15-or-more-characters
AROVI_DATABASE_URL=postgresql://postgres.PROJECT_REF:URL_ENCODED_PASSWORD@aws-0-ap-northeast-2.pooler.supabase.com:6543/postgres?sslmode=require
```

Use the Supabase pooler connection details for the project, URL-encode special
characters in the database password, and require TLS with `sslmode=require`.
Do not commit or share the connection URL. The example configuration is in
[`.env.example`](./.env.example).

Before switching over, stop the API and import the local SQLite inquiries and
project board into an empty Supabase database:

```sh
chmod 600 .env
cmake --build build --parallel
./build/migrate-sqlite-to-supabase
```

The migration tool preserves IDs and timestamps for inquiries, phases, and
tasks, and refuses to import when the Supabase tables already contain data.
Review its imported record counts before starting the API.

Start the API from the project root:

```sh
./build/arovi-api
```

`AROVI_DATABASE_URL` is required. The API creates the required tables and
indexes in the Supabase `public` schema on startup. The existing SQLite
database is kept locally as a backup and is not used after the switch.

Admin sign-in will return `503` until admin credentials are configured. Admin
sessions use an HttpOnly, SameSite=Strict cookie, expire after eight hours, and
are limited to five failed sign-in attempts per IP address per 15 minutes. Set
`AROVI_COOKIE_SECURE=1` when serving the API over HTTPS.

The API listens on `http://127.0.0.1:8080` for local development. Set `PORT` to
change the port. Inquiry and board data are stored in Supabase; this starter
does not send email notifications.
For production, deploy behind a reverse proxy and configure appropriate
monitoring, backups, and inquiry-notification handling.

## Endpoints

- `GET /api/health` — API status.
- `GET /api/services` — electrical service catalog, including service detail
  bullets.
- `POST /api/inquiries` — save a customer inquiry as JSON:

```json
{
  "name": "Alex Customer",
  "email": "alex@example.com",
  "phone": "+1 555 0100",
  "service": "Electrical Design & Engineering Analysis",
  "message": "I would like to request an estimate."
}
```

- `POST /api/admin/login` — authenticate with the configured admin username and
  password, then set the admin session cookie.
- `GET /api/admin/session` — check the current admin session.
- `POST /api/admin/logout` — clear and revoke the current admin session.
- `GET /api/admin/inquiries` — list the 100 most recent inquiries; requires a
  valid admin session.
- `GET /api/admin/board` — list project phases and tasks; requires a valid admin
  session.
- `POST /api/admin/board/phases` — create a phase with `{"name":"Electrical
  installation"}`.
- `POST /api/admin/board/phases/delete` — delete an empty phase with
  `{"phaseId":1}`.
- `POST /api/admin/board/tasks` — create a task with `phaseId`, `title`, and
  optional `description` and `dueDate` (`YYYY-MM-DD`).
- `POST /api/admin/board/tasks/move` — move a task with `taskId` and `phaseId`.
- `POST /api/admin/board/tasks/delete` — delete a task with `{"taskId":1}`.
  Board endpoints require a valid admin session.

Name, email, service, and message are required. The service is free text and
does not need to match an entry in the service catalog. The API validates field
lengths and email format before saving an inquiry to Supabase.
# arovi-web
# arovi-web
# arovi-api
