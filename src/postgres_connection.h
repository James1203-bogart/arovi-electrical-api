#pragma once

#include <libpq-fe.h>

#include <memory>
#include <string>
#include <vector>

using PostgresResult = std::unique_ptr<PGresult, decltype(&PQclear)>;

class PostgresConnection
{
  public:
    explicit PostgresConnection(const std::string &connectionString);
    ~PostgresConnection();

    PostgresConnection(const PostgresConnection &) = delete;
    PostgresConnection &operator=(const PostgresConnection &) = delete;

    PostgresResult execute(const std::string &sql,
                           const std::vector<std::string> &parameters = {});

  private:
    PGconn *connection_{nullptr};
};

void initializePostgresSchema(PostgresConnection &connection);
