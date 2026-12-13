#pragma once

#include "../Controller/ServiceController.h"

#include <drogon/drogon.h>

#include <memory>

void registerServiceRoutes(drogon::HttpAppFramework &app,
                           const std::shared_ptr<ServiceController> &controller);
