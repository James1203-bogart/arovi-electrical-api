#pragma once

#include "../Auth/AdminAuth.h"

#include <drogon/drogon.h>

#include <memory>

class AuthController
{
  public:
    AuthController(std::shared_ptr<AdminAuth> adminAuth, bool secureCookie);

    drogon::HttpResponsePtr login(const drogon::HttpRequestPtr &request);
    drogon::HttpResponsePtr session(const drogon::HttpRequestPtr &request);
    drogon::HttpResponsePtr logout(const drogon::HttpRequestPtr &request);

  private:
    std::shared_ptr<AdminAuth> adminAuth_;
    bool secureCookie_;
};
