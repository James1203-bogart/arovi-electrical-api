#include "PostgresConnection.h"
#include "../Base/Environment.h"

#include <sqlite3.h>

#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
using SqliteConnection = std::unique_ptr<sqlite3, decltype(&sqlite3_close)>;
using SqliteStatement = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;

std::string sqliteText(sqlite3_stmt *statement, int column)
{
    const auto *value = sqlite3_column_text(statement, column);
    return value ? std::string(reinterpret_cast<const char *>(value)) : std::string{};
}

SqliteStatement prepare(sqlite3 *database, const char *sql)
{
    sqlite3_stmt *statement = nullptr;
    if (sqlite3_prepare_v2(database, sql, -1, &statement, nullptr) != SQLITE_OK)
    {
        throw std::runtime_error("Could not read the local SQLite database.");
    }
    return SqliteStatement(statement, &sqlite3_finalize);
}

bool hasTable(sqlite3 *database, const std::string &name)
{
    const auto statement = prepare(
        database,
        "SELECT 1 FROM sqlite_master WHERE type = 'table' AND name = ?;");
    sqlite3_bind_text(statement.get(), 1, name.c_str(), -1, SQLITE_TRANSIENT);
    return sqlite3_step(statement.get()) == SQLITE_ROW;
}

std::vector<std::vector<std::string>> readRows(sqlite3 *database,
                                               const std::string &table,
                                               const std::string &columns)
{
    const auto statement = prepare(database, ("SELECT " + columns + " FROM " + table + ";").c_str());
    std::vector<std::vector<std::string>> rows;
    int status = SQLITE_OK;
    while ((status = sqlite3_step(statement.get())) == SQLITE_ROW)
    {
        std::vector<std::string> row;
        const auto count = sqlite3_column_count(statement.get());
        row.reserve(static_cast<std::size_t>(count));
        for (int column = 0; column < count; ++column)
        {
            row.push_back(sqliteText(statement.get(), column));
        }
        rows.push_back(std::move(row));
    }
    if (status != SQLITE_DONE)
    {
        throw std::runtime_error("Could not read local SQLite table " + table + ".");
    }
    return rows;
}

std::int64_t postgresCount(PostgresConnection &database, const std::string &table)
{
    const auto result = database.execute("SELECT COUNT(*) FROM public." + table + ";");
    return std::stoll(PQgetvalue(result.get(), 0, 0));
}

std::size_t importInquiries(PostgresConnection &database,
                            const std::vector<std::vector<std::string>> &rows)
{
    for (const auto &row : rows)
    {
        database.execute(
            "INSERT INTO public.inquiries "
            "(id, name, email, phone, service, message, created_at) "
            "VALUES ($1, $2, $3, $4, $5, $6, $7::timestamptz);",
            row);
    }
    return rows.size();
}

std::size_t importPhases(PostgresConnection &database,
                         const std::vector<std::vector<std::string>> &rows)
{
    for (const auto &row : rows)
    {
        database.execute(
            "INSERT INTO public.board_phases (id, name, position, created_at) "
            "VALUES ($1, $2, $3, $4::timestamptz);",
            row);
    }
    return rows.size();
}

std::size_t importTasks(PostgresConnection &database,
                        const std::vector<std::vector<std::string>> &rows)
{
    for (const auto &row : rows)
    {
        database.execute(
            "INSERT INTO public.board_tasks "
            "(id, phase_id, title, description, due_date, created_at) "
            "VALUES ($1, $2, $3, $4, $5, $6::timestamptz);",
            row);
    }
    return rows.size();
}

void resetSequence(PostgresConnection &database, const std::string &table)
{
    database.execute(
        "SELECT setval(pg_get_serial_sequence('public." + table +
            "', 'id'), COALESCE(MAX(id), 1), MAX(id) IS NOT NULL) "
            "FROM public." + table + ";");
}
}

int main(int argc, char **argv)
{
    if (argc > 2)
    {
        std::cerr << "Usage: migrate-sqlite-to-supabase [sqlite-database-path]\n";
        return 2;
    }

    try
    {
        loadDotEnv();
        const auto connectionString = environmentValue("AROVI_DATABASE_URL");
        if (connectionString.empty())
        {
            std::cerr << "AROVI_DATABASE_URL is required in the API .env file.\n";
            return 1;
        }
        const std::string sqlitePath = argc == 2
            ? argv[1]
            : environmentValue("AROVI_DATABASE_PATH", "data/inquiries.sqlite3");

        sqlite3 *rawSqlite = nullptr;
        if (sqlite3_open_v2(sqlitePath.c_str(), &rawSqlite, SQLITE_OPEN_READONLY, nullptr) != SQLITE_OK)
        {
            if (rawSqlite)
            {
                sqlite3_close(rawSqlite);
            }
            throw std::runtime_error("Could not open the local SQLite database in read-only mode.");
        }
        SqliteConnection source(rawSqlite, &sqlite3_close);

        PostgresConnection destination(connectionString);
        initializePostgresSchema(destination);

        if (postgresCount(destination, "inquiries") != 0 ||
            postgresCount(destination, "board_phases") != 0 ||
            postgresCount(destination, "board_tasks") != 0)
        {
            std::cerr << "Migration stopped: the Supabase tables are not empty. "
                         "No records were changed.\n";
            return 1;
        }

        const auto inquiries = hasTable(source.get(), "inquiries")
            ? readRows(source.get(),
                       "inquiries",
                       "id, name, email, phone, service, message, created_at")
            : std::vector<std::vector<std::string>>{};
        const auto phases = hasTable(source.get(), "board_phases")
            ? readRows(source.get(), "board_phases", "id, name, position, created_at")
            : std::vector<std::vector<std::string>>{};
        const auto tasks = hasTable(source.get(), "board_tasks")
            ? readRows(source.get(),
                       "board_tasks",
                       "id, phase_id, title, description, due_date, created_at")
            : std::vector<std::vector<std::string>>{};

        destination.execute("BEGIN;");
        try
        {
            importInquiries(destination, inquiries);
            importPhases(destination, phases);
            importTasks(destination, tasks);
            if (phases.empty())
            {
                destination.execute(
                    "INSERT INTO public.board_phases (name, position) VALUES "
                    "('To do', 0), ('In progress', 1), ('For review', 2), ('Done', 3);");
            }
            resetSequence(destination, "inquiries");
            resetSequence(destination, "board_phases");
            resetSequence(destination, "board_tasks");
            destination.execute("COMMIT;");
        }
        catch (...)
        {
            destination.execute("ROLLBACK;");
            throw;
        }

        std::cout << "Migration completed: " << inquiries.size() << " inquiries, "
                  << phases.size() << " phases, and " << tasks.size()
                  << " tasks imported.\n";
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << "Migration failed: " << error.what() << '\n';
        return 1;
    }
}
