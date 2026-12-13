#pragma once

#include <drogon/drogon.h>

#include <cstdint>
#include <string>

Json::Value errorBody(const std::string &message);
drogon::HttpResponsePtr jsonResponse(const Json::Value &body, drogon::HttpStatusCode status);
std::string valueFrom(const Json::Value &body, const char *key);
bool positiveInt64From(const Json::Value &body, const char *key, std::int64_t &result);
std::string trim(std::string value);
bool validDueDate(const std::string &value);
bool validEmail(const std::string &email);
