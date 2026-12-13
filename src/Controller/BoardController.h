#pragma once

#include "../Auth/AdminAuth.h"
#include "../Repository/BoardRepository.h"

#include <drogon/drogon.h>

#include <memory>

class BoardController
{
  public:
    BoardController(std::shared_ptr<AdminAuth> adminAuth,
                    std::shared_ptr<BoardRepository> board);

    drogon::HttpResponsePtr list(const drogon::HttpRequestPtr &request);
    drogon::HttpResponsePtr createPhase(const drogon::HttpRequestPtr &request);
    drogon::HttpResponsePtr deletePhase(const drogon::HttpRequestPtr &request);
    drogon::HttpResponsePtr createTask(const drogon::HttpRequestPtr &request);
    drogon::HttpResponsePtr moveTask(const drogon::HttpRequestPtr &request);
    drogon::HttpResponsePtr deleteTask(const drogon::HttpRequestPtr &request);

  private:
    std::shared_ptr<AdminAuth> adminAuth_;
    std::shared_ptr<BoardRepository> board_;
};
