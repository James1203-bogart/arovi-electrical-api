#include "ServiceRoutes.h"

#include <functional>

namespace
{
using ResponseCallback = std::function<void(const drogon::HttpResponsePtr &)>;
}

void registerServiceRoutes(drogon::HttpAppFramework &app,
                           const std::shared_ptr<ServiceController> &controller)
{
    app.registerHandler(
        "/api/services",
        [controller](const drogon::HttpRequestPtr &,
                     ResponseCallback &&callback) {
            callback(controller->list());
        },
        {drogon::Get});
}
