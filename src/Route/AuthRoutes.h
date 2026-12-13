#pragma once

#include "../Controller/AuthController.h"

#include <drogon/drogon.h>

#include <memory>

void registerAuthRoutes(drogon::HttpAppFramework &app,
                        const std::shared_ptr<AuthController> &controller);
