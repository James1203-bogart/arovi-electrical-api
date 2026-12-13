#include "BoardRoutes.h"

#include <functional>

namespace
{
using ResponseCallback = std::function<void(const drogon::HttpResponsePtr &)>;
}

void registerBoardRoutes(drogon::HttpAppFramework &app,
                         const std::shared_ptr<BoardController> &controller)
{
    app.registerHandler(
        "/api/admin/board",
        [controller](const drogon::HttpRequestPtr &request,
                     ResponseCallback &&callback) {
            callback(controller->list(request));
        },
        {drogon::Get});
    app.registerHandler(
        "/api/admin/board/phases",
        [controller](const drogon::HttpRequestPtr &request,
                     ResponseCallback &&callback) {
            callback(controller->createPhase(request));
        },
        {drogon::Post});
    app.registerHandler(
        "/api/admin/board/phases/delete",
        [controller](const drogon::HttpRequestPtr &request,
                     ResponseCallback &&callback) {
            callback(controller->deletePhase(request));
        },
        {drogon::Post});
    app.registerHandler(
        "/api/admin/board/tasks",
        [controller](const drogon::HttpRequestPtr &request,
                     ResponseCallback &&callback) {
            callback(controller->createTask(request));
        },
        {drogon::Post});
    app.registerHandler(
        "/api/admin/board/tasks/move",
        [controller](const drogon::HttpRequestPtr &request,
                     ResponseCallback &&callback) {
            callback(controller->moveTask(request));
        },
        {drogon::Post});
    app.registerHandler(
        "/api/admin/board/tasks/delete",
        [controller](const drogon::HttpRequestPtr &request,
                     ResponseCallback &&callback) {
            callback(controller->deleteTask(request));
        },
        {drogon::Post});
}
