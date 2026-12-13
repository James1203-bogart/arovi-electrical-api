#include "BoardRepository.h"

#include "PostgresConnection.h"

#include <mutex>
#include <stdexcept>
#include <unordered_map>

namespace
{
std::string columnText(PGresult *result, int row, int column)
{
    const auto *value = PQgetvalue(result, row, column);
    return value ? std::string(value) : std::string{};
}

bool changedRows(PGresult *result)
{
    return std::string(PQcmdTuples(result)).size() > 0 &&
           std::stoll(PQcmdTuples(result)) > 0;
}
}

BoardRepository::BoardRepository(const std::string &connectionString)
    : database_(std::make_unique<PostgresConnection>(connectionString))
{
    initializePostgresSchema(*database_);
    database_->execute(
        "INSERT INTO public.board_phases (name, position) VALUES "
        "('To do', 0), ('In progress', 1), ('For review', 2), ('Done', 3) "
        "ON CONFLICT DO NOTHING;");
}

BoardRepository::~BoardRepository() = default;

std::vector<BoardPhase> BoardRepository::listBoard()
{
    std::lock_guard<std::mutex> lock(mutex_);
    const auto phaseResult = database_->execute(
        "SELECT id, name, position FROM public.board_phases ORDER BY position, id;");

    std::vector<BoardPhase> phases;
    std::unordered_map<std::int64_t, std::size_t> phaseIndexes;
    phases.reserve(static_cast<std::size_t>(PQntuples(phaseResult.get())));
    for (int row = 0; row < PQntuples(phaseResult.get()); ++row)
    {
        const auto id = std::stoll(columnText(phaseResult.get(), row, 0));
        phaseIndexes[id] = phases.size();
        phases.push_back({
            id,
            columnText(phaseResult.get(), row, 1),
            std::stoi(columnText(phaseResult.get(), row, 2)),
            {},
        });
    }

    const auto taskResult = database_->execute(
        "SELECT id, phase_id, title, description, due_date, "
        "to_char(created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS.US\"Z\"') "
        "FROM public.board_tasks ORDER BY id DESC;");
    for (int row = 0; row < PQntuples(taskResult.get()); ++row)
    {
        const auto phaseId = std::stoll(columnText(taskResult.get(), row, 1));
        const auto phaseIndex = phaseIndexes.find(phaseId);
        if (phaseIndex == phaseIndexes.end())
        {
            continue;
        }
        phases[phaseIndex->second].tasks.push_back({
            std::stoll(columnText(taskResult.get(), row, 0)),
            phaseId,
            columnText(taskResult.get(), row, 2),
            columnText(taskResult.get(), row, 3),
            columnText(taskResult.get(), row, 4),
            columnText(taskResult.get(), row, 5),
        });
    }

    return phases;
}

std::optional<std::int64_t> BoardRepository::createPhase(const std::string &name)
{
    std::lock_guard<std::mutex> lock(mutex_);
    const auto result = database_->execute(
        "INSERT INTO public.board_phases (name, position) "
        "SELECT $1, COALESCE(MAX(position), -1) + 1 "
        "FROM public.board_phases ON CONFLICT DO NOTHING RETURNING id;",
        {name});
    if (PQntuples(result.get()) == 0)
    {
        return std::nullopt;
    }
    return std::stoll(columnText(result.get(), 0, 0));
}

bool BoardRepository::deletePhase(std::int64_t phaseId)
{
    std::lock_guard<std::mutex> lock(mutex_);
    const auto result = database_->execute(
        "DELETE FROM public.board_phases WHERE id = $1 "
        "AND NOT EXISTS (SELECT 1 FROM public.board_tasks WHERE phase_id = $1);",
        {std::to_string(phaseId)});
    return changedRows(result.get());
}

std::optional<std::int64_t> BoardRepository::createTask(std::int64_t phaseId,
                                                   const std::string &title,
                                                   const std::string &description,
                                                   const std::string &dueDate)
{
    std::lock_guard<std::mutex> lock(mutex_);
    const auto result = database_->execute(
        "INSERT INTO public.board_tasks (phase_id, title, description, due_date) "
        "SELECT $1, $2, $3, $4 WHERE EXISTS "
        "(SELECT 1 FROM public.board_phases WHERE id = $1) RETURNING id;",
        {std::to_string(phaseId), title, description, dueDate});
    if (PQntuples(result.get()) == 0)
    {
        return std::nullopt;
    }
    return std::stoll(columnText(result.get(), 0, 0));
}

bool BoardRepository::moveTask(std::int64_t taskId, std::int64_t phaseId)
{
    std::lock_guard<std::mutex> lock(mutex_);
    const auto result = database_->execute(
        "UPDATE public.board_tasks SET phase_id = $2 WHERE id = $1 AND EXISTS "
        "(SELECT 1 FROM public.board_phases WHERE id = $2);",
        {std::to_string(taskId), std::to_string(phaseId)});
    return changedRows(result.get());
}

bool BoardRepository::deleteTask(std::int64_t taskId)
{
    std::lock_guard<std::mutex> lock(mutex_);
    const auto result = database_->execute(
        "DELETE FROM public.board_tasks WHERE id = $1;",
        {std::to_string(taskId)});
    return changedRows(result.get());
}
