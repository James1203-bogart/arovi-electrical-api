#pragma once

#include "../Controller/HealthController.h"

#include <drogon/drogon.h>

#include <memory>

void registerHealthRoutes(drogon::HttpAppFramework &app,
                          const std::shared_ptr<HealthController> &controller);
