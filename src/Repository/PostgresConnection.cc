#include "PostgresConnection.h"

#include <stdexcept>
#include <vector>

namespace
{
void checkResult(PGresult *result)
{
    const auto status = PQresultStatus(result);
    if (status == PGRES_COMMAND_OK || status == PGRES_TUPLES_OK)
    {
        return;
    }

    const auto *state = PQresultErrorField(result, PG_DIAG_SQLSTATE);
    throw std::runtime_error(std::string("Supabase PostgreSQL request failed") +
                             (state ? " (SQLSTATE " + std::string(state) + ")." : "."));
}
}

PostgresConnection::PostgresConnection(const std::string &connectionString)
{
    connection_ = PQconnectdb(connectionString.c_str());
    if (!connection_ || PQstatus(connection_) != CONNECTION_OK)
    {
        if (connection_)
        {
            PQfinish(connection_);
            connection_ = nullptr;
        }
        throw std::runtime_error(
            "Could not connect to Supabase PostgreSQL. Verify AROVI_DATABASE_URL and network access.");
    }

    if (PQsetClientEncoding(connection_, "UTF8") != 0)
    {
        PQfinish(connection_);
        connection_ = nullptr;
        throw std::runtime_error("Could not configure PostgreSQL client encoding.");
    }
}

PostgresConnection::~PostgresConnection()
{
    if (connection_)
    {
        PQfinish(connection_);
    }
}

PostgresResult PostgresConnection::execute(const std::string &sql,
                                           const std::vector<std::string> &parameters)
{
    std::vector<const char *> values;
    values.reserve(parameters.size());
    for (const auto &parameter : parameters)
    {
        values.push_back(parameter.c_str());
    }

    auto result = PostgresResult(
        PQexecParams(connection_,
                     sql.c_str(),
                     static_cast<int>(values.size()),
                     nullptr,
                     values.empty() ? nullptr : values.data(),
                     nullptr,
                     nullptr,
                     0),
        &PQclear);
    if (!result)
    {
        throw std::runtime_error("Supabase PostgreSQL returned no response.");
    }
    checkResult(result.get());
    return result;
}

void initializePostgresSchema(PostgresConnection &connection)
{
    connection.execute(
        "CREATE TABLE IF NOT EXISTS public.inquiries ("
        "id BIGSERIAL PRIMARY KEY,"
        "name TEXT NOT NULL,"
        "email TEXT NOT NULL,"
        "phone TEXT NOT NULL DEFAULT '',"
        "service TEXT NOT NULL,"
        "message TEXT NOT NULL,"
        "created_at TIMESTAMPTZ NOT NULL DEFAULT NOW()"
        ");");
    connection.execute(
        "CREATE TABLE IF NOT EXISTS public.board_phases ("
        "id BIGSERIAL PRIMARY KEY,"
        "name TEXT NOT NULL,"
        "position INTEGER NOT NULL,"
        "created_at TIMESTAMPTZ NOT NULL DEFAULT NOW()"
        ");");
    connection.execute(
        "CREATE UNIQUE INDEX IF NOT EXISTS board_phases_name_lower_idx "
        "ON public.board_phases (LOWER(name));");
    connection.execute(
        "CREATE TABLE IF NOT EXISTS public.board_tasks ("
        "id BIGSERIAL PRIMARY KEY,"
        "phase_id BIGINT NOT NULL REFERENCES public.board_phases(id) ON DELETE CASCADE,"
        "title TEXT NOT NULL,"
        "description TEXT NOT NULL DEFAULT '',"
        "due_date TEXT NOT NULL DEFAULT '',"
        "created_at TIMESTAMPTZ NOT NULL DEFAULT NOW()"
        ");");
    connection.execute("ALTER TABLE public.inquiries ENABLE ROW LEVEL SECURITY;");
    connection.execute("ALTER TABLE public.board_phases ENABLE ROW LEVEL SECURITY;");
    connection.execute("ALTER TABLE public.board_tasks ENABLE ROW LEVEL SECURITY;");
}
