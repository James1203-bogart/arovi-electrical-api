#pragma once

#include "../Auth/AdminAuth.h"
#include "../Repository/InquiryRepository.h"

#include <drogon/drogon.h>

#include <memory>

class InquiryController
{
  public:
    InquiryController(std::shared_ptr<AdminAuth> adminAuth,
                      std::shared_ptr<InquiryRepository> inquiries);

    drogon::HttpResponsePtr list(const drogon::HttpRequestPtr &request);
    drogon::HttpResponsePtr create(const drogon::HttpRequestPtr &request);

  private:
    std::shared_ptr<AdminAuth> adminAuth_;
    std::shared_ptr<InquiryRepository> inquiries_;
};
