#include "HttpUtils.h"

#include <algorithm>
#include <cctype>
#include <climits>

Json::Value errorBody(const std::string &message)
{
    Json::Value body;
    body["error"] = message;
    return body;
}

drogon::HttpResponsePtr jsonResponse(const Json::Value &body, drogon::HttpStatusCode status)
{
    auto response = drogon::HttpResponse::newHttpJsonResponse(body);
    response->setStatusCode(status);
    return response;
}

std::string valueFrom(const Json::Value &body, const char *key)
{
    const auto &value = body[key];
    return value.isString() ? value.asString() : std::string{};
}

bool positiveInt64From(const Json::Value &body, const char *key, std::int64_t &result)
{
    const auto &value = body[key];
    if (value.isInt64())
    {
        result = value.asInt64();
    }
    else if (value.isUInt64() &&
             value.asUInt64() <= static_cast<Json::UInt64>(INT64_MAX))
    {
        result = static_cast<std::int64_t>(value.asUInt64());
    }
    else
    {
        return false;
    }
    return result > 0;
}

std::string trim(std::string value)
{
    const auto first = std::find_if_not(value.begin(), value.end(), [](unsigned char character) {
        return std::isspace(character) != 0;
    });
    const auto last = std::find_if_not(value.rbegin(), value.rend(), [](unsigned char character) {
        return std::isspace(character) != 0;
    }).base();
    return first < last ? std::string(first, last) : std::string{};
}

bool validDueDate(const std::string &value)
{
    if (value.empty())
    {
        return true;
    }
    if (value.size() != 10 || value[4] != '-' || value[7] != '-')
    {
        return false;
    }
    for (std::size_t index = 0; index < value.size(); ++index)
    {
        if (index != 4 && index != 7 &&
            !std::isdigit(static_cast<unsigned char>(value[index])))
        {
            return false;
        }
    }

    const auto year = std::stoi(value.substr(0, 4));
    const auto month = std::stoi(value.substr(5, 2));
    const auto day = std::stoi(value.substr(8, 2));
    if (year < 1 || month < 1 || month > 12 || day < 1)
    {
        return false;
    }

    constexpr int daysPerMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leapYear = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    const auto maximumDay = month == 2 && leapYear ? 29 : daysPerMonth[month - 1];
    return day <= maximumDay;
}

bool validEmail(const std::string &email)
{
    const auto at = email.find('@');
    return at != std::string::npos && at > 0 && at + 1 < email.size() &&
           email.find('.', at) != std::string::npos;
}
