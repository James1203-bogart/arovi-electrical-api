#include "BoardController.h"

#include "../Auth/AdminSession.h"
#include "../Base/HttpUtils.h"

namespace
{
Json::Value boardResponse(const std::vector<BoardPhase> &phases)
{
    Json::Value body(Json::objectValue);
    Json::Value phaseList(Json::arrayValue);
    for (const auto &phase : phases)
    {
        Json::Value phaseItem;
        phaseItem["id"] = Json::Int64(phase.id);
        phaseItem["name"] = phase.name;
        phaseItem["position"] = phase.position;

        Json::Value taskList(Json::arrayValue);
        for (const auto &task : phase.tasks)
        {
            Json::Value taskItem;
            taskItem["id"] = Json::Int64(task.id);
            taskItem["phaseId"] = Json::Int64(task.phaseId);
            taskItem["title"] = task.title;
            taskItem["description"] = task.description;
            taskItem["dueDate"] = task.dueDate;
            taskItem["createdAt"] = task.createdAt;
            taskList.append(taskItem);
        }
        phaseItem["tasks"] = taskList;
        phaseList.append(phaseItem);
    }
    body["phases"] = phaseList;
    return body;
}
}

BoardController::BoardController(std::shared_ptr<AdminAuth> adminAuth,
                                 std::shared_ptr<BoardRepository> board)
    : adminAuth_(std::move(adminAuth)), board_(std::move(board))
{
}

drogon::HttpResponsePtr BoardController::list(const drogon::HttpRequestPtr &request)
{
    if (const auto error = adminAccessError(request, adminAuth_))
    {
        return error;
    }
    try
    {
        return drogon::HttpResponse::newHttpJsonResponse(boardResponse(board_->listBoard()));
    }
    catch (const std::exception &error)
    {
        LOG_ERROR << "Could not load project board: " << error.what();
        return jsonResponse(errorBody("The project board could not be loaded."),
                            drogon::k500InternalServerError);
    }
}

drogon::HttpResponsePtr BoardController::createPhase(const drogon::HttpRequestPtr &request)
{
    if (const auto error = adminAccessError(request, adminAuth_))
    {
        return error;
    }
    const auto body = request->getJsonObject();
    if (!body || !body->isObject())
    {
        return jsonResponse(errorBody("A JSON request body is required."),
                            drogon::k400BadRequest);
    }

    const auto name = trim(valueFrom(*body, "name"));
    if (name.empty() || name.size() > 60)
    {
        return jsonResponse(errorBody("Phase names must be between 1 and 60 characters."),
                            drogon::k400BadRequest);
    }
    try
    {
        const auto phaseId = board_->createPhase(name);
        if (!phaseId)
        {
            return jsonResponse(errorBody("A phase with that name already exists."),
                                drogon::k409Conflict);
        }
        Json::Value responseBody;
        responseBody["id"] = Json::Int64(*phaseId);
        responseBody["name"] = name;
        const auto response = drogon::HttpResponse::newHttpJsonResponse(responseBody);
        response->setStatusCode(drogon::k201Created);
        return response;
    }
    catch (const std::exception &error)
    {
        LOG_ERROR << "Could not create project phase: " << error.what();
        return jsonResponse(errorBody("The project phase could not be created."),
                            drogon::k500InternalServerError);
    }
}

drogon::HttpResponsePtr BoardController::deletePhase(const drogon::HttpRequestPtr &request)
{
    if (const auto error = adminAccessError(request, adminAuth_))
    {
        return error;
    }
    const auto body = request->getJsonObject();
    std::int64_t phaseId = 0;
    if (!body || !body->isObject() ||
        !positiveInt64From(*body, "phaseId", phaseId))
    {
        return jsonResponse(errorBody("A valid phase ID is required."),
                            drogon::k400BadRequest);
    }
    try
    {
        if (!board_->deletePhase(phaseId))
        {
            return jsonResponse(
                errorBody("The phase was not found or still contains tasks."),
                drogon::k409Conflict);
        }
        Json::Value responseBody;
        responseBody["message"] = "Project phase deleted.";
        return drogon::HttpResponse::newHttpJsonResponse(responseBody);
    }
    catch (const std::exception &error)
    {
        LOG_ERROR << "Could not delete project phase: " << error.what();
        return jsonResponse(errorBody("The project phase could not be deleted."),
                            drogon::k500InternalServerError);
    }
}

drogon::HttpResponsePtr BoardController::createTask(const drogon::HttpRequestPtr &request)
{
    if (const auto error = adminAccessError(request, adminAuth_))
    {
        return error;
    }
    const auto body = request->getJsonObject();
    std::int64_t phaseId = 0;
    if (!body || !body->isObject() ||
        !positiveInt64From(*body, "phaseId", phaseId))
    {
        return jsonResponse(errorBody("A valid phase ID is required."),
                            drogon::k400BadRequest);
    }

    const auto title = trim(valueFrom(*body, "title"));
    const auto description = valueFrom(*body, "description");
    const auto dueDate = valueFrom(*body, "dueDate");
    if (title.empty() || title.size() > 160 || description.size() > 2000 ||
        !validDueDate(dueDate))
    {
        return jsonResponse(
            errorBody("Provide a task title (up to 160 characters), description "
                      "(up to 2000 characters), and valid due date."),
            drogon::k400BadRequest);
    }
    try
    {
        const auto taskId = board_->createTask(phaseId, title, description, dueDate);
        if (!taskId)
        {
            return jsonResponse(errorBody("The selected phase was not found."),
                                drogon::k404NotFound);
        }
        Json::Value responseBody;
        responseBody["id"] = Json::Int64(*taskId);
        const auto response = drogon::HttpResponse::newHttpJsonResponse(responseBody);
        response->setStatusCode(drogon::k201Created);
        return response;
    }
    catch (const std::exception &error)
    {
        LOG_ERROR << "Could not create board task: " << error.what();
        return jsonResponse(errorBody("The task could not be created."),
                            drogon::k500InternalServerError);
    }
}

drogon::HttpResponsePtr BoardController::moveTask(const drogon::HttpRequestPtr &request)
{
    if (const auto error = adminAccessError(request, adminAuth_))
    {
        return error;
    }
    const auto body = request->getJsonObject();
    std::int64_t taskId = 0;
    std::int64_t phaseId = 0;
    if (!body || !body->isObject() ||
        !positiveInt64From(*body, "taskId", taskId) ||
        !positiveInt64From(*body, "phaseId", phaseId))
    {
        return jsonResponse(errorBody("Valid task and phase IDs are required."),
                            drogon::k400BadRequest);
    }
    try
    {
        if (!board_->moveTask(taskId, phaseId))
        {
            return jsonResponse(errorBody("The task or phase was not found."),
                                drogon::k404NotFound);
        }
        Json::Value responseBody;
        responseBody["message"] = "Task moved.";
        return drogon::HttpResponse::newHttpJsonResponse(responseBody);
    }
    catch (const std::exception &error)
    {
        LOG_ERROR << "Could not move board task: " << error.what();
        return jsonResponse(errorBody("The task could not be moved."),
                            drogon::k500InternalServerError);
    }
}

drogon::HttpResponsePtr BoardController::deleteTask(const drogon::HttpRequestPtr &request)
{
    if (const auto error = adminAccessError(request, adminAuth_))
    {
        return error;
    }
    const auto body = request->getJsonObject();
    std::int64_t taskId = 0;
    if (!body || !body->isObject() ||
        !positiveInt64From(*body, "taskId", taskId))
    {
        return jsonResponse(errorBody("A valid task ID is required."),
                            drogon::k400BadRequest);
    }
    try
    {
        if (!board_->deleteTask(taskId))
        {
            return jsonResponse(errorBody("The task was not found."),
                                drogon::k404NotFound);
        }
        Json::Value responseBody;
        responseBody["message"] = "Task deleted.";
        return drogon::HttpResponse::newHttpJsonResponse(responseBody);
    }
    catch (const std::exception &error)
    {
        LOG_ERROR << "Could not delete board task: " << error.what();
        return jsonResponse(errorBody("The task could not be deleted."),
                            drogon::k500InternalServerError);
    }
}
