#include "HealthRoutes.h"

#include <functional>

namespace
{
using ResponseCallback = std::function<void(const drogon::HttpResponsePtr &)>;
}

void registerHealthRoutes(drogon::HttpAppFramework &app,
                          const std::shared_ptr<HealthController> &controller)
{
    app.registerHandler(
        "/api/health",
        [controller](const drogon::HttpRequestPtr &,
                     ResponseCallback &&callback) {
            callback(controller->get());
        },
        {drogon::Get});
}
