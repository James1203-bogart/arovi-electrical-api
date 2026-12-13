#pragma once

#include "AdminAuth.h"

#include <drogon/drogon.h>

#include <memory>

drogon::HttpResponsePtr adminAccessError(
    const drogon::HttpRequestPtr &request,
    const std::shared_ptr<AdminAuth> &adminAuth);
void setAdminSessionCookie(const drogon::HttpResponsePtr &response,
                           const std::string &sessionToken,
                           bool secureCookie);
void clearAdminSessionCookie(const drogon::HttpResponsePtr &response, bool secureCookie);
