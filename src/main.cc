#include "admin_auth.h"
#include "board_store.h"
#include "inquiry_store.h"

#include <drogon/drogon.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace
{
using drogon::HttpRequestPtr;
using drogon::HttpResponsePtr;
using ResponseCallback = std::function<void(const HttpResponsePtr &)>;
constexpr const char *kAdminSessionCookie = "arovi_admin_session";

struct Service
{
    const char *id;
    const char *title;
    const char *description;
    std::array<const char *, 2> details;
};

constexpr Service services[] = {
    {"electrical-design-analysis", "Electrical Design & Engineering Analysis",
     "Electrical planning, technical calculations, and drawing services for building projects.",
     {"Drafting proposed and as-built electrical plans, including revisions for permits and utility approvals; plans requiring professional sign-and-seal are signed and sealed by a Professional Electrical Engineer (PEE).",
      "Performing load computations, short-circuit analysis, and voltage-drop calculations to assess system safety and prevent overloading."}},
    {"construction-fit-out", "Construction & Fit-Out (Build Services)",
     "Electrical construction and fit-out services for commercial, industrial, and residential projects.",
     {"Installing wiring, lighting, and power distribution for offices, car showrooms, retail spaces, and industrial facilities such as cold storage warehouses.",
      "Installing main feeder lines, fabricating electrical panel boards, and upgrading single-phase residential systems to three-phase commercial or industrial power."}},
    {"testing-inspection-maintenance", "Testing, Inspection & Maintenance",
     "Site assessments, electrical testing, troubleshooting, and preventive maintenance.",
     {"Assessing existing buildings to diagnose electrical faults or determine whether wiring can support new equipment.",
      "Performing insulation-resistance testing and routine load assessments to support commercial facility maintenance and compliance with the Philippine Electrical Code (PEC)."}},
};

Json::Value errorBody(const std::string &message)
{
    Json::Value body;
    body["error"] = message;
    return body;
}

HttpResponsePtr jsonResponse(const Json::Value &body, drogon::HttpStatusCode status)
{
    auto response = drogon::HttpResponse::newHttpJsonResponse(body);
    response->setStatusCode(status);
    return response;
}

std::string valueFrom(const Json::Value &body, const char *key)
{
    const auto &value = body[key];
    return value.isString() ? value.asString() : std::string{};
}

bool positiveInt64From(const Json::Value &body, const char *key, std::int64_t &result)
{
    const auto &value = body[key];
    if (value.isInt64())
    {
        result = value.asInt64();
    }
    else if (value.isUInt64() &&
             value.asUInt64() <= static_cast<Json::UInt64>(INT64_MAX))
    {
        result = static_cast<std::int64_t>(value.asUInt64());
    }
    else
    {
        return false;
    }
    return result > 0;
}

bool validDueDate(const std::string &value)
{
    if (value.empty())
    {
        return true;
    }
    if (value.size() != 10 || value[4] != '-' || value[7] != '-')
    {
        return false;
    }
    for (std::size_t index = 0; index < value.size(); ++index)
    {
        if (index != 4 && index != 7 &&
            !std::isdigit(static_cast<unsigned char>(value[index])))
        {
            return false;
        }
    }
    const auto year = std::stoi(value.substr(0, 4));
    const auto month = std::stoi(value.substr(5, 2));
    const auto day = std::stoi(value.substr(8, 2));
    if (year < 1 || month < 1 || month > 12 || day < 1)
    {
        return false;
    }

    constexpr int daysPerMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leapYear = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    const auto maximumDay = month == 2 && leapYear ? 29 : daysPerMonth[month - 1];
    return day <= maximumDay;
}

bool validEmail(const std::string &email)
{
    const auto at = email.find('@');
    return at != std::string::npos && at > 0 && at + 1 < email.size() &&
           email.find('.', at) != std::string::npos;
}

bool validService(const std::string &requestedService)
{
    for (const auto &service : services)
    {
        if (requestedService == service.title)
        {
            return true;
        }
    }
    return false;
}

std::string trim(std::string value)
{
    const auto first = std::find_if_not(value.begin(), value.end(), [](unsigned char character) {
        return std::isspace(character) != 0;
    });
    const auto last = std::find_if_not(value.rbegin(), value.rend(), [](unsigned char character) {
        return std::isspace(character) != 0;
    }).base();
    return first < last ? std::string(first, last) : std::string{};
}

void loadDotEnv()
{
    std::ifstream file(".env");
    if (!file.is_open())
    {
        std::error_code error;
        const bool exists = std::filesystem::exists(".env", error);
        if (error)
        {
            throw std::runtime_error("Could not check whether the .env file exists.");
        }
        if (exists)
        {
            throw std::runtime_error("Could not read the .env file.");
        }
        return;
    }

    std::string line;
    std::size_t lineNumber = 0;
    while (std::getline(file, line))
    {
        ++lineNumber;
        auto entry = trim(line);
        if (entry.empty() || entry.front() == '#')
        {
            continue;
        }
        if (entry.rfind("export ", 0) == 0)
        {
            entry = trim(entry.substr(7));
        }

        const auto separator = entry.find('=');
        if (separator == std::string::npos)
        {
            throw std::runtime_error(".env line " + std::to_string(lineNumber) +
                                     " must use KEY=VALUE format.");
        }

        const auto key = trim(entry.substr(0, separator));
        auto value = trim(entry.substr(separator + 1));
        const bool validKey = !key.empty() &&
                              (std::isalpha(static_cast<unsigned char>(key.front())) ||
                               key.front() == '_') &&
                              std::all_of(key.begin() + 1, key.end(), [](unsigned char character) {
                                  return std::isalnum(character) || character == '_';
                              });
        if (!validKey)
        {
            throw std::runtime_error(".env line " + std::to_string(lineNumber) +
                                     " has an invalid variable name.");
        }

        if (!value.empty() && (value.front() == '"' || value.front() == '\''))
        {
            if (value.size() < 2 || value.back() != value.front())
            {
                throw std::runtime_error(".env line " + std::to_string(lineNumber) +
                                         " has an unmatched quote.");
            }
            value = value.substr(1, value.size() - 2);
        }

        if (setenv(key.c_str(), value.c_str(), 0) != 0)
        {
            throw std::runtime_error("Could not load a variable from the .env file.");
        }
    }

    if (file.bad())
    {
        throw std::runtime_error("Could not read the .env file completely.");
    }
}

void setAdminSessionCookie(const HttpResponsePtr &response,
                           const std::string &sessionToken,
                           bool secureCookie)
{
    auto cookie = std::string(kAdminSessionCookie) + "=" + sessionToken +
                  "; Path=/api/admin; HttpOnly; SameSite=Strict; Max-Age=28800";
    if (secureCookie)
    {
        cookie += "; Secure";
    }
    response->addHeader("Set-Cookie", cookie);
}

void clearAdminSessionCookie(const HttpResponsePtr &response, bool secureCookie)
{
    auto cookie = std::string(kAdminSessionCookie) +
                  "=; Path=/api/admin; HttpOnly; SameSite=Strict; Max-Age=0";
    if (secureCookie)
    {
        cookie += "; Secure";
    }
    response->addHeader("Set-Cookie", cookie);
}

std::string environmentValue(const char *name, const std::string &fallback)
{
    const char *value = std::getenv(name);
    return value && *value ? std::string(value) : fallback;
}

HttpResponsePtr adminAccessError(const HttpRequestPtr &request,
                                 const std::shared_ptr<AdminAuth> &adminAuth)
{
    if (!adminAuth->configured())
    {
        return jsonResponse(errorBody("Admin login is not configured."),
                            drogon::k503ServiceUnavailable);
    }
    if (!adminAuth->isValidSession(request->getCookie(kAdminSessionCookie)))
    {
        return jsonResponse(errorBody("Authentication required."),
                            drogon::k401Unauthorized);
    }
    return nullptr;
}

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

int main()
{
    try
    {
        loadDotEnv();
    }
    catch (const std::exception &error)
    {
        std::cerr << "Could not load .env: " << error.what() << '\n';
        return 1;
    }

    const auto databasePath = environmentValue("AROVI_DATABASE_PATH", "data/inquiries.sqlite3");
    const auto port = std::stoi(environmentValue("PORT", "8080"));
    std::shared_ptr<AdminAuth> adminAuth;
    try
    {
        adminAuth = std::make_shared<AdminAuth>(
            environmentValue("AROVI_ADMIN_USERNAME",
                             environmentValue("AROVI_ADMIN_EMAIL", "")),
            environmentValue("AROVI_ADMIN_PASSWORD", ""));
    }
    catch (const std::exception &error)
    {
        std::cerr << "Could not configure admin authentication: " << error.what() << '\n';
        return 1;
    }

    auto inquiryStore = std::make_shared<InquiryStore>(databasePath);
    auto boardStore = std::make_shared<BoardStore>(databasePath);
    const bool secureCookie = environmentValue("AROVI_COOKIE_SECURE", "0") == "1";
    if (!adminAuth->configured())
    {
        LOG_WARN << "Admin authentication is disabled. Set AROVI_ADMIN_USERNAME and "
                    "AROVI_ADMIN_PASSWORD (15-256 characters) to enable it.";
    }

    auto &app = drogon::app();

    app.registerHandler(
        "/api/health",
        [](const HttpRequestPtr &, ResponseCallback &&callback) {
            Json::Value body;
            body["status"] = "ok";
            body["service"] = "arovi-electrical-api";
            callback(jsonResponse(body, drogon::k200OK));
        },
        {drogon::Get});

    app.registerHandler(
        "/api/admin/login",
        [adminAuth, secureCookie](const HttpRequestPtr &request, ResponseCallback &&callback) {
            if (!adminAuth->configured())
            {
                callback(jsonResponse(errorBody("Admin login is not configured."),
                                      drogon::k503ServiceUnavailable));
                return;
            }

            const auto body = request->getJsonObject();
            if (!body || !body->isObject())
            {
                callback(jsonResponse(errorBody("A JSON request body is required."),
                                      drogon::k400BadRequest));
                return;
            }

            auto username = valueFrom(*body, "username");
            if (username.empty())
            {
                username = valueFrom(*body, "email");
            }
            const auto password = valueFrom(*body, "password");
            if (username.empty() || username.size() > 64 ||
                password.empty() || password.size() > 256)
            {
                callback(jsonResponse(errorBody("Username and password are required."),
                                      drogon::k400BadRequest));
                return;
            }

            std::string sessionToken;
            const auto result =
                adminAuth->login(username, password, request->peerAddr().toIp(), sessionToken);
            if (result == AdminAuth::LoginResult::rateLimited)
            {
                const auto response = jsonResponse(
                    errorBody("Too many failed sign-in attempts. Try again in 15 minutes."),
                    drogon::k429TooManyRequests);
                response->addHeader("Retry-After", "900");
                callback(response);
                return;
            }
            if (result != AdminAuth::LoginResult::success)
            {
                callback(jsonResponse(errorBody("Invalid username or password."),
                                      drogon::k401Unauthorized));
                return;
            }

            Json::Value responseBody;
            responseBody["authenticated"] = true;
            responseBody["username"] = username;
            const auto response = drogon::HttpResponse::newHttpJsonResponse(responseBody);
            setAdminSessionCookie(response, sessionToken, secureCookie);
            callback(response);
        },
        {drogon::Post});

    app.registerHandler(
        "/api/admin/session",
        [adminAuth](const HttpRequestPtr &request, ResponseCallback &&callback) {
            if (!adminAuth->configured())
            {
                callback(jsonResponse(errorBody("Admin login is not configured."),
                                      drogon::k503ServiceUnavailable));
                return;
            }

            if (!adminAuth->isValidSession(request->getCookie(kAdminSessionCookie)))
            {
                callback(jsonResponse(errorBody("Authentication required."),
                                      drogon::k401Unauthorized));
                return;
            }

            Json::Value body;
            body["authenticated"] = true;
            body["username"] = adminAuth->username();
            callback(drogon::HttpResponse::newHttpJsonResponse(body));
        },
        {drogon::Get});

    app.registerHandler(
        "/api/admin/logout",
        [adminAuth, secureCookie](const HttpRequestPtr &request, ResponseCallback &&callback) {
            adminAuth->logout(request->getCookie(kAdminSessionCookie));
            Json::Value body;
            body["message"] = "Signed out.";
            const auto response = drogon::HttpResponse::newHttpJsonResponse(body);
            clearAdminSessionCookie(response, secureCookie);
            callback(response);
        },
        {drogon::Post});

    app.registerHandler(
        "/api/admin/inquiries",
        [adminAuth, inquiryStore](const HttpRequestPtr &request, ResponseCallback &&callback) {
            if (!adminAuth->configured())
            {
                callback(jsonResponse(errorBody("Admin login is not configured."),
                                      drogon::k503ServiceUnavailable));
                return;
            }

            if (!adminAuth->isValidSession(request->getCookie(kAdminSessionCookie)))
            {
                callback(jsonResponse(errorBody("Authentication required."),
                                      drogon::k401Unauthorized));
                return;
            }

            try
            {
                Json::Value body(Json::arrayValue);
                for (const auto &inquiry : inquiryStore->listRecent())
                {
                    Json::Value item;
                    item["id"] = Json::Int64(inquiry.id);
                    item["name"] = inquiry.name;
                    item["email"] = inquiry.email;
                    item["phone"] = inquiry.phone;
                    item["service"] = inquiry.service;
                    item["message"] = inquiry.message;
                    item["createdAt"] = inquiry.createdAt;
                    body.append(item);
                }
                callback(drogon::HttpResponse::newHttpJsonResponse(body));
            }
            catch (const std::exception &error)
            {
                LOG_ERROR << "Could not list inquiries: " << error.what();
                callback(jsonResponse(errorBody("Inquiries could not be loaded right now."),
                                      drogon::k500InternalServerError));
            }
        },
        {drogon::Get});

    app.registerHandler(
        "/api/admin/board",
        [adminAuth, boardStore](const HttpRequestPtr &request, ResponseCallback &&callback) {
            if (const auto error = adminAccessError(request, adminAuth))
            {
                callback(error);
                return;
            }

            try
            {
                callback(drogon::HttpResponse::newHttpJsonResponse(
                    boardResponse(boardStore->listBoard())));
            }
            catch (const std::exception &error)
            {
                LOG_ERROR << "Could not load project board: " << error.what();
                callback(jsonResponse(errorBody("The project board could not be loaded."),
                                      drogon::k500InternalServerError));
            }
        },
        {drogon::Get});

    app.registerHandler(
        "/api/admin/board/phases",
        [adminAuth, boardStore](const HttpRequestPtr &request, ResponseCallback &&callback) {
            if (const auto error = adminAccessError(request, adminAuth))
            {
                callback(error);
                return;
            }

            const auto body = request->getJsonObject();
            if (!body || !body->isObject())
            {
                callback(jsonResponse(errorBody("A JSON request body is required."),
                                      drogon::k400BadRequest));
                return;
            }

            const auto name = trim(valueFrom(*body, "name"));
            if (name.empty() || name.size() > 60)
            {
                callback(jsonResponse(errorBody("Phase names must be between 1 and 60 characters."),
                                      drogon::k400BadRequest));
                return;
            }

            try
            {
                const auto phaseId = boardStore->createPhase(name);
                if (!phaseId)
                {
                    callback(jsonResponse(errorBody("A phase with that name already exists."),
                                          drogon::k409Conflict));
                    return;
                }

                Json::Value responseBody;
                responseBody["id"] = Json::Int64(*phaseId);
                responseBody["name"] = name;
                const auto response =
                    drogon::HttpResponse::newHttpJsonResponse(responseBody);
                response->setStatusCode(drogon::k201Created);
                callback(response);
            }
            catch (const std::exception &error)
            {
                LOG_ERROR << "Could not create project phase: " << error.what();
                callback(jsonResponse(errorBody("The project phase could not be created."),
                                      drogon::k500InternalServerError));
            }
        },
        {drogon::Post});

    app.registerHandler(
        "/api/admin/board/phases/delete",
        [adminAuth, boardStore](const HttpRequestPtr &request, ResponseCallback &&callback) {
            if (const auto error = adminAccessError(request, adminAuth))
            {
                callback(error);
                return;
            }

            const auto body = request->getJsonObject();
            std::int64_t phaseId = 0;
            if (!body || !body->isObject() ||
                !positiveInt64From(*body, "phaseId", phaseId))
            {
                callback(jsonResponse(errorBody("A valid phase ID is required."),
                                      drogon::k400BadRequest));
                return;
            }

            try
            {
                if (!boardStore->deletePhase(phaseId))
                {
                    callback(jsonResponse(
                        errorBody("The phase was not found or still contains tasks."),
                        drogon::k409Conflict));
                    return;
                }
                Json::Value responseBody;
                responseBody["message"] = "Project phase deleted.";
                callback(drogon::HttpResponse::newHttpJsonResponse(responseBody));
            }
            catch (const std::exception &error)
            {
                LOG_ERROR << "Could not delete project phase: " << error.what();
                callback(jsonResponse(errorBody("The project phase could not be deleted."),
                                      drogon::k500InternalServerError));
            }
        },
        {drogon::Post});

    app.registerHandler(
        "/api/admin/board/tasks",
        [adminAuth, boardStore](const HttpRequestPtr &request, ResponseCallback &&callback) {
            if (const auto error = adminAccessError(request, adminAuth))
            {
                callback(error);
                return;
            }

            const auto body = request->getJsonObject();
            std::int64_t phaseId = 0;
            if (!body || !body->isObject() ||
                !positiveInt64From(*body, "phaseId", phaseId))
            {
                callback(jsonResponse(errorBody("A valid phase ID is required."),
                                      drogon::k400BadRequest));
                return;
            }

            const auto title = trim(valueFrom(*body, "title"));
            const auto description = valueFrom(*body, "description");
            const auto dueDate = valueFrom(*body, "dueDate");
            if (title.empty() || title.size() > 160 || description.size() > 2000 ||
                !validDueDate(dueDate))
            {
                callback(jsonResponse(
                    errorBody("Provide a task title (up to 160 characters), description "
                              "(up to 2000 characters), and valid due date."),
                    drogon::k400BadRequest));
                return;
            }

            try
            {
                const auto taskId =
                    boardStore->createTask(phaseId, title, description, dueDate);
                if (!taskId)
                {
                    callback(jsonResponse(errorBody("The selected phase was not found."),
                                          drogon::k404NotFound));
                    return;
                }

                Json::Value responseBody;
                responseBody["id"] = Json::Int64(*taskId);
                const auto response =
                    drogon::HttpResponse::newHttpJsonResponse(responseBody);
                response->setStatusCode(drogon::k201Created);
                callback(response);
            }
            catch (const std::exception &error)
            {
                LOG_ERROR << "Could not create board task: " << error.what();
                callback(jsonResponse(errorBody("The task could not be created."),
                                      drogon::k500InternalServerError));
            }
        },
        {drogon::Post});

    app.registerHandler(
        "/api/admin/board/tasks/move",
        [adminAuth, boardStore](const HttpRequestPtr &request, ResponseCallback &&callback) {
            if (const auto error = adminAccessError(request, adminAuth))
            {
                callback(error);
                return;
            }

            const auto body = request->getJsonObject();
            std::int64_t taskId = 0;
            std::int64_t phaseId = 0;
            if (!body || !body->isObject() ||
                !positiveInt64From(*body, "taskId", taskId) ||
                !positiveInt64From(*body, "phaseId", phaseId))
            {
                callback(jsonResponse(errorBody("Valid task and phase IDs are required."),
                                      drogon::k400BadRequest));
                return;
            }

            try
            {
                if (!boardStore->moveTask(taskId, phaseId))
                {
                    callback(jsonResponse(errorBody("The task or phase was not found."),
                                          drogon::k404NotFound));
                    return;
                }
                Json::Value responseBody;
                responseBody["message"] = "Task moved.";
                callback(drogon::HttpResponse::newHttpJsonResponse(responseBody));
            }
            catch (const std::exception &error)
            {
                LOG_ERROR << "Could not move board task: " << error.what();
                callback(jsonResponse(errorBody("The task could not be moved."),
                                      drogon::k500InternalServerError));
            }
        },
        {drogon::Post});

    app.registerHandler(
        "/api/admin/board/tasks/delete",
        [adminAuth, boardStore](const HttpRequestPtr &request, ResponseCallback &&callback) {
            if (const auto error = adminAccessError(request, adminAuth))
            {
                callback(error);
                return;
            }

            const auto body = request->getJsonObject();
            std::int64_t taskId = 0;
            if (!body || !body->isObject() ||
                !positiveInt64From(*body, "taskId", taskId))
            {
                callback(jsonResponse(errorBody("A valid task ID is required."),
                                      drogon::k400BadRequest));
                return;
            }

            try
            {
                if (!boardStore->deleteTask(taskId))
                {
                    callback(jsonResponse(errorBody("The task was not found."),
                                          drogon::k404NotFound));
                    return;
                }
                Json::Value responseBody;
                responseBody["message"] = "Task deleted.";
                callback(drogon::HttpResponse::newHttpJsonResponse(responseBody));
            }
            catch (const std::exception &error)
            {
                LOG_ERROR << "Could not delete board task: " << error.what();
                callback(jsonResponse(errorBody("The task could not be deleted."),
                                      drogon::k500InternalServerError));
            }
        },
        {drogon::Post});

    app.registerHandler(
        "/api/services",
        [](const HttpRequestPtr &, ResponseCallback &&callback) {
            Json::Value body(Json::arrayValue);
            for (const auto &service : services)
            {
                Json::Value item;
                item["id"] = service.id;
                item["title"] = service.title;
                item["description"] = service.description;
                Json::Value details(Json::arrayValue);
                for (const auto *detail : service.details)
                {
                    details.append(detail);
                }
                item["details"] = details;
                body.append(item);
            }
            callback(drogon::HttpResponse::newHttpJsonResponse(body));
        },
        {drogon::Get});

    app.registerHandler(
        "/api/inquiries",
        [inquiryStore](const HttpRequestPtr &request, ResponseCallback &&callback) {
            const auto body = request->getJsonObject();
            if (!body || !body->isObject())
            {
                callback(jsonResponse(errorBody("A JSON request body is required."),
                                      drogon::k400BadRequest));
                return;
            }

            const auto name = valueFrom(*body, "name");
            const auto email = valueFrom(*body, "email");
            const auto phone = valueFrom(*body, "phone");
            const auto service = valueFrom(*body, "service");
            const auto message = valueFrom(*body, "message");

            if (name.empty() || email.empty() || service.empty() || message.empty())
            {
                callback(jsonResponse(
                    errorBody("Name, email, service, and message are required."),
                    drogon::k400BadRequest));
                return;
            }

            if (name.size() > 120 || email.size() > 254 || phone.size() > 40 ||
                service.size() > 120 || message.size() > 4000)
            {
                callback(jsonResponse(errorBody("One or more fields exceed the allowed length."),
                                      drogon::k400BadRequest));
                return;
            }

            if (!validEmail(email))
            {
                callback(jsonResponse(errorBody("Please provide a valid email address."),
                                      drogon::k400BadRequest));
                return;
            }

            if (!validService(service))
            {
                callback(jsonResponse(errorBody("Please select a service from the service catalog."),
                                      drogon::k400BadRequest));
                return;
            }

            try
            {
                inquiryStore->save(name, email, phone, service, message);
                Json::Value response;
                response["message"] = "Thank you. Your inquiry has been received.";
                callback(jsonResponse(response, drogon::k201Created));
            }
            catch (const std::exception &error)
            {
                LOG_ERROR << "Could not save inquiry: " << error.what();
                callback(jsonResponse(errorBody("The inquiry could not be saved right now."),
                                      drogon::k500InternalServerError));
            }
        },
        {drogon::Post});

    app.addListener("127.0.0.1", static_cast<uint16_t>(port));
    app.run();
}
