#include "AuthRoutes.h"

void registerAuthRoutes(drogon::HttpAppFramework &app,
                        const std::shared_ptr<AuthController> &controller)
{
    app.registerHandler(
        "/api/admin/login",
        [controller](const drogon::HttpRequestPtr &request,
                     drogon::HttpResponseCallback &&callback) {
            callback(controller->login(request));
        },
        {drogon::Post});
    app.registerHandler(
        "/api/admin/session",
        [controller](const drogon::HttpRequestPtr &request,
                     drogon::HttpResponseCallback &&callback) {
            callback(controller->session(request));
        },
        {drogon::Get});
    app.registerHandler(
        "/api/admin/logout",
        [controller](const drogon::HttpRequestPtr &request,
                     drogon::HttpResponseCallback &&callback) {
            callback(controller->logout(request));
        },
        {drogon::Post});
}
