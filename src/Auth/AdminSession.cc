#include "AdminSession.h"

#include "../Base/HttpUtils.h"

namespace
{
constexpr const char *kAdminSessionCookie = "arovi_admin_session";
}

drogon::HttpResponsePtr adminAccessError(
    const drogon::HttpRequestPtr &request,
    const std::shared_ptr<AdminAuth> &adminAuth)
{
    if (!adminAuth->configured())
    {
        return jsonResponse(errorBody("Admin login is not configured."),
                            drogon::k503ServiceUnavailable);
    }
    if (!adminAuth->isValidSession(request->getCookie(kAdminSessionCookie)))
    {
        return jsonResponse(errorBody("Authentication required."),
                            drogon::k401Unauthorized);
    }
    return nullptr;
}

void setAdminSessionCookie(const drogon::HttpResponsePtr &response,
                           const std::string &sessionToken,
                           bool secureCookie)
{
    auto cookie = std::string(kAdminSessionCookie) + "=" + sessionToken +
                  "; Path=/api/admin; HttpOnly; SameSite=Strict; Max-Age=28800";
    if (secureCookie)
    {
        cookie += "; Secure";
    }
    response->addHeader("Set-Cookie", cookie);
}

void clearAdminSessionCookie(const drogon::HttpResponsePtr &response, bool secureCookie)
{
    auto cookie = std::string(kAdminSessionCookie) +
                  "=; Path=/api/admin; HttpOnly; SameSite=Strict; Max-Age=0";
    if (secureCookie)
    {
        cookie += "; Secure";
    }
    response->addHeader("Set-Cookie", cookie);
}
