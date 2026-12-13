#include "HealthRoutes.h"

void registerHealthRoutes(drogon::HttpAppFramework &app,
                          HealthController &controller)
{
    app.registerHandler(
        "/api/health",
        [&controller](const drogon::HttpRequestPtr &,
                      drogon::HttpResponseCallback &&callback) {
            callback(controller.get());
        },
        {drogon::Get});
}
