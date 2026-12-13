#pragma once

#include "../Controller/BoardController.h"

#include <drogon/drogon.h>

#include <memory>

void registerBoardRoutes(drogon::HttpAppFramework &app,
                         const std::shared_ptr<BoardController> &controller);
