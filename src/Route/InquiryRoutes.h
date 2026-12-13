#pragma once

#include "../Controller/InquiryController.h"

#include <drogon/drogon.h>

#include <memory>

void registerInquiryRoutes(drogon::HttpAppFramework &app,
                           const std::shared_ptr<InquiryController> &controller);
