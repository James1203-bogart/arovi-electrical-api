#include "board_store.h"

#include <sqlite3.h>

#include <filesystem>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace
{
void execute(sqlite3 *database, const char *sql)
{
    char *errorMessage = nullptr;
    if (sqlite3_exec(database, sql, nullptr, nullptr, &errorMessage) != SQLITE_OK)
    {
        const std::string error = errorMessage ? errorMessage : sqlite3_errmsg(database);
        sqlite3_free(errorMessage);
        throw std::runtime_error("SQLite error: " + error);
    }
}

class Statement
{
  public:
    Statement(sqlite3 *database, const char *sql)
        : database_(database)
    {
        if (sqlite3_prepare_v2(database, sql, -1, &statement_, nullptr) != SQLITE_OK)
        {
            throw std::runtime_error("Could not prepare board statement: " +
                                     std::string(sqlite3_errmsg(database)));
        }
    }

    ~Statement()
    {
        sqlite3_finalize(statement_);
    }

    sqlite3_stmt *get() const
    {
        return statement_;
    }

    void bindText(int index, const std::string &value)
    {
        if (sqlite3_bind_text(statement_, index, value.c_str(), -1, SQLITE_TRANSIENT) != SQLITE_OK)
        {
            throw std::runtime_error("Could not bind board value: " +
                                     std::string(sqlite3_errmsg(database_)));
        }
    }

    void bindInt64(int index, std::int64_t value)
    {
        if (sqlite3_bind_int64(statement_, index, value) != SQLITE_OK)
        {
            throw std::runtime_error("Could not bind board identifier: " +
                                     std::string(sqlite3_errmsg(database_)));
        }
    }

  private:
    sqlite3 *database_;
    sqlite3_stmt *statement_{nullptr};
};

std::string columnText(sqlite3_stmt *statement, int index)
{
    const auto *value = sqlite3_column_text(statement, index);
    return value ? std::string(reinterpret_cast<const char *>(value)) : std::string{};
}

std::int64_t lastInsertedId(sqlite3 *database)
{
    return sqlite3_last_insert_rowid(database);
}
}

BoardStore::BoardStore(const std::string &databasePath)
{
    const std::filesystem::path path(databasePath);
    if (path.has_parent_path())
    {
        std::filesystem::create_directories(path.parent_path());
    }

    if (sqlite3_open(databasePath.c_str(), &database_) != SQLITE_OK)
    {
        const std::string error =
            database_ ? sqlite3_errmsg(database_) : "could not allocate database";
        if (database_)
        {
            sqlite3_close(database_);
            database_ = nullptr;
        }
        throw std::runtime_error("Could not open project board database: " + error);
    }

    try
    {
        sqlite3_busy_timeout(database_, 5000);
        execute(database_, "PRAGMA foreign_keys = ON;");
        execute(database_,
                "CREATE TABLE IF NOT EXISTS board_phases ("
                "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                "name TEXT NOT NULL COLLATE NOCASE UNIQUE,"
                "position INTEGER NOT NULL,"
                "created_at TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ', 'now'))"
                ");");
        execute(database_,
                "CREATE TABLE IF NOT EXISTS board_tasks ("
                "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                "phase_id INTEGER NOT NULL REFERENCES board_phases(id) ON DELETE CASCADE,"
                "title TEXT NOT NULL,"
                "description TEXT NOT NULL DEFAULT '',"
                "due_date TEXT NOT NULL DEFAULT '',"
                "created_at TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ', 'now'))"
                ");");

        Statement countStatement(database_, "SELECT COUNT(*) FROM board_phases;");
        if (sqlite3_step(countStatement.get()) != SQLITE_ROW)
        {
            throw std::runtime_error("Could not read project board phases.");
        }
        if (sqlite3_column_int(countStatement.get(), 0) == 0)
        {
            execute(database_,
                    "INSERT INTO board_phases (name, position) VALUES "
                    "('To do', 0), ('In progress', 1), ('For review', 2), ('Done', 3);");
        }
    }
    catch (...)
    {
        sqlite3_close(database_);
        database_ = nullptr;
        throw;
    }
}

BoardStore::~BoardStore()
{
    if (database_)
    {
        sqlite3_close(database_);
    }
}

std::vector<BoardPhase> BoardStore::listBoard()
{
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<BoardPhase> phases;
    std::unordered_map<std::int64_t, std::size_t> phaseIndexes;
    Statement phaseStatement(database_,
                             "SELECT id, name, position FROM board_phases "
                             "ORDER BY position, id;");

    int result = SQLITE_OK;
    while ((result = sqlite3_step(phaseStatement.get())) == SQLITE_ROW)
    {
        const auto id = sqlite3_column_int64(phaseStatement.get(), 0);
        phaseIndexes[id] = phases.size();
        phases.push_back({
            id,
            columnText(phaseStatement.get(), 1),
            sqlite3_column_int(phaseStatement.get(), 2),
            {},
        });
    }
    if (result != SQLITE_DONE)
    {
        throw std::runtime_error("Could not list project board phases: " +
                                 std::string(sqlite3_errmsg(database_)));
    }

    Statement taskStatement(database_,
                            "SELECT id, phase_id, title, description, due_date, created_at "
                            "FROM board_tasks ORDER BY id DESC;");
    while ((result = sqlite3_step(taskStatement.get())) == SQLITE_ROW)
    {
        const auto phaseId = sqlite3_column_int64(taskStatement.get(), 1);
        const auto phaseIndex = phaseIndexes.find(phaseId);
        if (phaseIndex == phaseIndexes.end())
        {
            continue;
        }
        phases[phaseIndex->second].tasks.push_back({
            sqlite3_column_int64(taskStatement.get(), 0),
            phaseId,
            columnText(taskStatement.get(), 2),
            columnText(taskStatement.get(), 3),
            columnText(taskStatement.get(), 4),
            columnText(taskStatement.get(), 5),
        });
    }
    if (result != SQLITE_DONE)
    {
        throw std::runtime_error("Could not list project board tasks: " +
                                 std::string(sqlite3_errmsg(database_)));
    }

    return phases;
}

std::optional<std::int64_t> BoardStore::createPhase(const std::string &name)
{
    std::lock_guard<std::mutex> lock(mutex_);
    Statement duplicateStatement(database_,
                                 "SELECT 1 FROM board_phases WHERE name = ? COLLATE NOCASE;");
    duplicateStatement.bindText(1, name);
    const auto duplicateResult = sqlite3_step(duplicateStatement.get());
    if (duplicateResult == SQLITE_ROW)
    {
        return std::nullopt;
    }
    if (duplicateResult != SQLITE_DONE)
    {
        throw std::runtime_error("Could not check project phase name: " +
                                 std::string(sqlite3_errmsg(database_)));
    }

    Statement insertStatement(database_,
                              "INSERT INTO board_phases (name, position) "
                              "SELECT ?, COALESCE(MAX(position), -1) + 1 FROM board_phases;");
    insertStatement.bindText(1, name);
    if (sqlite3_step(insertStatement.get()) != SQLITE_DONE)
    {
        throw std::runtime_error("Could not create project phase: " +
                                 std::string(sqlite3_errmsg(database_)));
    }
    return lastInsertedId(database_);
}

bool BoardStore::deletePhase(std::int64_t phaseId)
{
    std::lock_guard<std::mutex> lock(mutex_);
    Statement statement(database_,
                        "DELETE FROM board_phases WHERE id = ? "
                        "AND NOT EXISTS (SELECT 1 FROM board_tasks WHERE phase_id = ?);");
    statement.bindInt64(1, phaseId);
    statement.bindInt64(2, phaseId);
    if (sqlite3_step(statement.get()) != SQLITE_DONE)
    {
        throw std::runtime_error("Could not delete project phase: " +
                                 std::string(sqlite3_errmsg(database_)));
    }
    return sqlite3_changes(database_) > 0;
}

std::optional<std::int64_t> BoardStore::createTask(std::int64_t phaseId,
                                                   const std::string &title,
                                                   const std::string &description,
                                                   const std::string &dueDate)
{
    std::lock_guard<std::mutex> lock(mutex_);
    Statement statement(database_,
                        "INSERT INTO board_tasks (phase_id, title, description, due_date) "
                        "SELECT ?, ?, ?, ? WHERE EXISTS "
                        "(SELECT 1 FROM board_phases WHERE id = ?);");
    statement.bindInt64(1, phaseId);
    statement.bindText(2, title);
    statement.bindText(3, description);
    statement.bindText(4, dueDate);
    statement.bindInt64(5, phaseId);
    if (sqlite3_step(statement.get()) != SQLITE_DONE)
    {
        throw std::runtime_error("Could not create board task: " +
                                 std::string(sqlite3_errmsg(database_)));
    }
    if (sqlite3_changes(database_) == 0)
    {
        return std::nullopt;
    }
    return lastInsertedId(database_);
}

bool BoardStore::moveTask(std::int64_t taskId, std::int64_t phaseId)
{
    std::lock_guard<std::mutex> lock(mutex_);
    Statement statement(database_,
                        "UPDATE board_tasks SET phase_id = ? WHERE id = ? AND EXISTS "
                        "(SELECT 1 FROM board_phases WHERE id = ?);");
    statement.bindInt64(1, phaseId);
    statement.bindInt64(2, taskId);
    statement.bindInt64(3, phaseId);
    if (sqlite3_step(statement.get()) != SQLITE_DONE)
    {
        throw std::runtime_error("Could not move board task: " +
                                 std::string(sqlite3_errmsg(database_)));
    }
    return sqlite3_changes(database_) > 0;
}

bool BoardStore::deleteTask(std::int64_t taskId)
{
    std::lock_guard<std::mutex> lock(mutex_);
    Statement statement(database_, "DELETE FROM board_tasks WHERE id = ?;");
    statement.bindInt64(1, taskId);
    if (sqlite3_step(statement.get()) != SQLITE_DONE)
    {
        throw std::runtime_error("Could not delete board task: " +
                                 std::string(sqlite3_errmsg(database_)));
    }
    return sqlite3_changes(database_) > 0;
}
