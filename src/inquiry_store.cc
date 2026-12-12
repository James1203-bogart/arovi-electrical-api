#include "inquiry_store.h"

#include <sqlite3.h>

#include <filesystem>
#include <stdexcept>
#include <string>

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
    {
        if (sqlite3_prepare_v2(database, sql, -1, &statement_, nullptr) != SQLITE_OK)
        {
            throw std::runtime_error("Could not prepare inquiry statement: " +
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

  private:
    sqlite3_stmt *statement_{nullptr};
};

void bindText(sqlite3 *database, sqlite3_stmt *statement, int index, const std::string &value)
{
    if (sqlite3_bind_text(statement, index, value.c_str(), -1, SQLITE_TRANSIENT) != SQLITE_OK)
    {
        throw std::runtime_error("Could not bind inquiry value: " +
                                 std::string(sqlite3_errmsg(database)));
    }
}

std::string columnText(sqlite3_stmt *statement, int index)
{
    const auto *value = sqlite3_column_text(statement, index);
    return value ? std::string(reinterpret_cast<const char *>(value)) : std::string{};
}
}

InquiryStore::InquiryStore(const std::string &databasePath)
{
    const std::filesystem::path path(databasePath);
    if (path.has_parent_path())
    {
        std::filesystem::create_directories(path.parent_path());
    }

    if (sqlite3_open(databasePath.c_str(), &database_) != SQLITE_OK)
    {
        const std::string error = database_ ? sqlite3_errmsg(database_) : "could not allocate database";
        if (database_)
        {
            sqlite3_close(database_);
            database_ = nullptr;
        }
        throw std::runtime_error("Could not open inquiry database: " + error);
    }

    try
    {
        execute(database_,
                "CREATE TABLE IF NOT EXISTS inquiries ("
                "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                "name TEXT NOT NULL,"
                "email TEXT NOT NULL,"
                "phone TEXT NOT NULL DEFAULT '',"
                "service TEXT NOT NULL,"
                "message TEXT NOT NULL,"
                "created_at TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ', 'now'))"
                ");");
    }
    catch (...)
    {
        sqlite3_close(database_);
        database_ = nullptr;
        throw;
    }
}

InquiryStore::~InquiryStore()
{
    if (database_)
    {
        sqlite3_close(database_);
    }
}

void InquiryStore::save(const std::string &name,
                        const std::string &email,
                        const std::string &phone,
                        const std::string &service,
                        const std::string &message)
{
    std::lock_guard<std::mutex> lock(mutex_);
    Statement statement(database_,
                        "INSERT INTO inquiries (name, email, phone, service, message) "
                        "VALUES (?, ?, ?, ?, ?);");

    bindText(database_, statement.get(), 1, name);
    bindText(database_, statement.get(), 2, email);
    bindText(database_, statement.get(), 3, phone);
    bindText(database_, statement.get(), 4, service);
    bindText(database_, statement.get(), 5, message);

    if (sqlite3_step(statement.get()) != SQLITE_DONE)
    {
        throw std::runtime_error("Could not save inquiry: " +
                                 std::string(sqlite3_errmsg(database_)));
    }
}

std::vector<Inquiry> InquiryStore::listRecent()
{
    std::lock_guard<std::mutex> lock(mutex_);
    Statement statement(database_,
                        "SELECT id, name, email, phone, service, message, created_at "
                        "FROM inquiries ORDER BY id DESC LIMIT 100;");

    std::vector<Inquiry> inquiries;
    int result = SQLITE_OK;
    while ((result = sqlite3_step(statement.get())) == SQLITE_ROW)
    {
        inquiries.push_back({
            sqlite3_column_int64(statement.get(), 0),
            columnText(statement.get(), 1),
            columnText(statement.get(), 2),
            columnText(statement.get(), 3),
            columnText(statement.get(), 4),
            columnText(statement.get(), 5),
            columnText(statement.get(), 6),
        });
    }

    if (result != SQLITE_DONE)
    {
        throw std::runtime_error("Could not list inquiries: " +
                                 std::string(sqlite3_errmsg(database_)));
    }

    return inquiries;
}
