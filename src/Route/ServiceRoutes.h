#pragma once

#include "../Controller/ServiceController.h"

#include <drogon/drogon.h>

void registerServiceRoutes(drogon::HttpAppFramework &app,
                           ServiceController &controller);
