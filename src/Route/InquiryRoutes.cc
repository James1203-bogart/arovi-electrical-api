#include "InquiryRoutes.h"

#include <functional>

namespace
{
using ResponseCallback = std::function<void(const drogon::HttpResponsePtr &)>;
}

void registerInquiryRoutes(drogon::HttpAppFramework &app,
                           const std::shared_ptr<InquiryController> &controller)
{
    app.registerHandler(
        "/api/inquiries",
        [controller](const drogon::HttpRequestPtr &request,
                     ResponseCallback &&callback) {
            callback(controller->create(request));
        },
        {drogon::Post});
    app.registerHandler(
        "/api/admin/inquiries",
        [controller](const drogon::HttpRequestPtr &request,
                     ResponseCallback &&callback) {
            callback(controller->list(request));
        },
        {drogon::Get});
}
