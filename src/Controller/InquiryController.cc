#include "InquiryController.h"

#include "../Auth/AdminSession.h"
#include "../Base/HttpUtils.h"

InquiryController::InquiryController(std::shared_ptr<AdminAuth> adminAuth,
                                     std::shared_ptr<InquiryRepository> inquiries)
    : adminAuth_(std::move(adminAuth)), inquiries_(std::move(inquiries))
{
}

drogon::HttpResponsePtr InquiryController::list(const drogon::HttpRequestPtr &request)
{
    if (const auto error = adminAccessError(request, adminAuth_))
    {
        return error;
    }

    try
    {
        Json::Value body(Json::arrayValue);
        for (const auto &inquiry : inquiries_->listRecent())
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
        return drogon::HttpResponse::newHttpJsonResponse(body);
    }
    catch (const std::exception &error)
    {
        LOG_ERROR << "Could not list inquiries: " << error.what();
        return jsonResponse(errorBody("Inquiries could not be loaded right now."),
                            drogon::k500InternalServerError);
    }
}

drogon::HttpResponsePtr InquiryController::create(const drogon::HttpRequestPtr &request)
{
    const auto body = request->getJsonObject();
    if (!body || !body->isObject())
    {
        return jsonResponse(errorBody("A JSON request body is required."),
                            drogon::k400BadRequest);
    }

    const auto name = valueFrom(*body, "name");
    const auto email = valueFrom(*body, "email");
    const auto phone = valueFrom(*body, "phone");
    const auto service = valueFrom(*body, "service");
    const auto message = valueFrom(*body, "message");
    if (name.empty() || email.empty() || service.empty() || message.empty())
    {
        return jsonResponse(
            errorBody("Name, email, service, and message are required."),
            drogon::k400BadRequest);
    }
    if (name.size() > 120 || email.size() > 254 || phone.size() > 40 ||
        service.size() > 120 || message.size() > 4000)
    {
        return jsonResponse(errorBody("One or more fields exceed the allowed length."),
                            drogon::k400BadRequest);
    }
    if (!validEmail(email))
    {
        return jsonResponse(errorBody("Please provide a valid email address."),
                            drogon::k400BadRequest);
    }

    try
    {
        inquiries_->save(name, email, phone, service, message);
        Json::Value response;
        response["message"] = "Thank you. Your inquiry has been received.";
        return jsonResponse(response, drogon::k201Created);
    }
    catch (const std::exception &error)
    {
        LOG_ERROR << "Could not save inquiry: " << error.what();
        return jsonResponse(errorBody("The inquiry could not be saved right now."),
                            drogon::k500InternalServerError);
    }
}
