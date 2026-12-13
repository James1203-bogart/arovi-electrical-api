#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

class PostgresConnection;

struct BoardTask
{
    std::int64_t id;
    std::int64_t phaseId;
    std::string title;
    std::string description;
    std::string dueDate;
    std::string createdAt;
};

struct BoardPhase
{
    std::int64_t id;
    std::string name;
    int position;
    std::vector<BoardTask> tasks;
};

class BoardRepository
{
  public:
    explicit BoardRepository(const std::string &connectionString);
    ~BoardRepository();

    BoardRepository(const BoardRepository &) = delete;
    BoardRepository &operator=(const BoardRepository &) = delete;

    std::vector<BoardPhase> listBoard();
    std::optional<std::int64_t> createPhase(const std::string &name);
    bool deletePhase(std::int64_t phaseId);
    std::optional<std::int64_t> createTask(std::int64_t phaseId,
                                          const std::string &title,
                                          const std::string &description,
                                          const std::string &dueDate);
    bool moveTask(std::int64_t taskId, std::int64_t phaseId);
    bool deleteTask(std::int64_t taskId);

  private:
    std::unique_ptr<PostgresConnection> database_;
    std::mutex mutex_;
};
