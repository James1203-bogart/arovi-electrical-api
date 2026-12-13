#include "ServiceRoutes.h"

void registerServiceRoutes(drogon::HttpAppFramework &app,
                           ServiceController &controller)
{
    app.registerHandler(
        "/api/services",
        [&controller](const drogon::HttpRequestPtr &,
                      drogon::HttpResponseCallback &&callback) {
            callback(controller.list());
        },
        {drogon::Get});
}
