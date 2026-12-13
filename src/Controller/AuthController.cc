#include "AuthController.h"

#include "../Auth/AdminSession.h"
#include "../Base/HttpUtils.h"

AuthController::AuthController(std::shared_ptr<AdminAuth> adminAuth, bool secureCookie)
    : adminAuth_(std::move(adminAuth)), secureCookie_(secureCookie)
{
}

drogon::HttpResponsePtr AuthController::login(const drogon::HttpRequestPtr &request)
{
    if (!adminAuth_->configured())
    {
        return jsonResponse(errorBody("Admin login is not configured."),
                            drogon::k503ServiceUnavailable);
    }

    const auto body = request->getJsonObject();
    if (!body || !body->isObject())
    {
        return jsonResponse(errorBody("A JSON request body is required."),
                            drogon::k400BadRequest);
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
        return jsonResponse(errorBody("Username and password are required."),
                            drogon::k400BadRequest);
    }

    std::string sessionToken;
    const auto result =
        adminAuth_->login(username, password, request->peerAddr().toIp(), sessionToken);
    if (result == AdminAuth::LoginResult::rateLimited)
    {
        const auto response = jsonResponse(
            errorBody("Too many failed sign-in attempts. Try again in 15 minutes."),
            drogon::k429TooManyRequests);
        response->addHeader("Retry-After", "900");
        return response;
    }
    if (result != AdminAuth::LoginResult::success)
    {
        return jsonResponse(errorBody("Invalid username or password."),
                            drogon::k401Unauthorized);
    }

    Json::Value responseBody;
    responseBody["authenticated"] = true;
    responseBody["username"] = username;
    const auto response = drogon::HttpResponse::newHttpJsonResponse(responseBody);
    setAdminSessionCookie(response, sessionToken, secureCookie_);
    return response;
}

drogon::HttpResponsePtr AuthController::session(const drogon::HttpRequestPtr &request)
{
    if (!adminAuth_->configured())
    {
        return jsonResponse(errorBody("Admin login is not configured."),
                            drogon::k503ServiceUnavailable);
    }
    if (!adminAuth_->isValidSession(request->getCookie("arovi_admin_session")))
    {
        return jsonResponse(errorBody("Authentication required."),
                            drogon::k401Unauthorized);
    }

    Json::Value body;
    body["authenticated"] = true;
    body["username"] = adminAuth_->username();
    return drogon::HttpResponse::newHttpJsonResponse(body);
}

drogon::HttpResponsePtr AuthController::logout(const drogon::HttpRequestPtr &request)
{
    adminAuth_->logout(request->getCookie("arovi_admin_session"));
    Json::Value body;
    body["message"] = "Signed out.";
    const auto response = drogon::HttpResponse::newHttpJsonResponse(body);
    clearAdminSessionCookie(response, secureCookie_);
    return response;
}
