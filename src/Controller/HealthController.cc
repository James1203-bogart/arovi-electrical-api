#include "HealthController.h"

drogon::HttpResponsePtr HealthController::get()
{
    Json::Value body;
    body["status"] = "ok";
    body["service"] = "arovi-electrical-api";
    return drogon::HttpResponse::newHttpJsonResponse(body);
}
