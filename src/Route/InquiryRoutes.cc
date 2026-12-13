#include "InquiryRoutes.h"

void registerInquiryRoutes(drogon::HttpAppFramework &app,
                           const std::shared_ptr<InquiryController> &controller)
{
    app.registerHandler(
        "/api/inquiries",
        [controller](const drogon::HttpRequestPtr &request,
                     drogon::HttpResponseCallback &&callback) {
            callback(controller->create(request));
        },
        {drogon::Post});
    app.registerHandler(
        "/api/admin/inquiries",
        [controller](const drogon::HttpRequestPtr &request,
                     drogon::HttpResponseCallback &&callback) {
            callback(controller->list(request));
        },
        {drogon::Get});
}
