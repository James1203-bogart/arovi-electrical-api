#pragma once

#include "../Controller/HealthController.h"

#include <drogon/drogon.h>

void registerHealthRoutes(drogon::HttpAppFramework &app,
                          HealthController &controller);
