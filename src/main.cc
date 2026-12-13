#include "Base/Environment.h"
#include "Controller/AuthController.h"
#include "Controller/BoardController.h"
#include "Controller/HealthController.h"
#include "Controller/InquiryController.h"
#include "Controller/ServiceController.h"
#include "Repository/BoardRepository.h"
#include "Repository/InquiryRepository.h"
#include "Route/AuthRoutes.h"
#include "Route/BoardRoutes.h"
#include "Route/HealthRoutes.h"
#include "Route/InquiryRoutes.h"
#include "Route/ServiceRoutes.h"

#include <drogon/drogon.h>

#include <cstdint>
#include <iostream>
#include <memory>
#include <stdexcept>

int main()
{
    try
    {
        loadDotEnv();
    }
    catch (const std::exception &error)
    {
        std::cerr << "Could not load .env: " << error.what() << '\n';
        return 1;
    }

    const auto databaseUrl = environmentValue("AROVI_DATABASE_URL");
    if (databaseUrl.empty())
    {
        std::cerr << "AROVI_DATABASE_URL is required. Set it in the private API .env file.\n";
        return 1;
    }

    int port = 8080;
    try
    {
        port = std::stoi(environmentValue("PORT", "8080"));
        if (port < 1 || port > 65535)
        {
            throw std::invalid_argument("port out of range");
        }
    }
    catch (const std::exception &error)
    {
        std::cerr << "Could not configure API port: " << error.what() << '\n';
        return 1;
    }

    std::shared_ptr<AdminAuth> adminAuth;
    try
    {
        adminAuth = std::make_shared<AdminAuth>(
            environmentValue("AROVI_ADMIN_USERNAME",
                             environmentValue("AROVI_ADMIN_EMAIL", "")),
            environmentValue("AROVI_ADMIN_PASSWORD", ""));
    }
    catch (const std::exception &error)
    {
        std::cerr << "Could not configure admin authentication: " << error.what() << '\n';
        return 1;
    }

    std::shared_ptr<InquiryRepository> inquiries;
    std::shared_ptr<BoardRepository> board;
    try
    {
        inquiries = std::make_shared<InquiryRepository>(databaseUrl);
        board = std::make_shared<BoardRepository>(databaseUrl);
    }
    catch (const std::exception &error)
    {
        std::cerr << "Could not initialize Supabase database: " << error.what() << '\n';
        return 1;
    }

    if (!adminAuth->configured())
    {
        LOG_WARN << "Admin authentication is disabled. Set AROVI_ADMIN_USERNAME and "
                    "AROVI_ADMIN_PASSWORD (15-256 characters) to enable it.";
    }

    const bool secureCookie = environmentValue("AROVI_COOKIE_SECURE", "0") == "1";
    const auto listenAddress = environmentValue("AROVI_LISTEN_ADDRESS", "127.0.0.1");
    auto authController = std::make_shared<AuthController>(adminAuth, secureCookie);
    auto inquiryController = std::make_shared<InquiryController>(adminAuth, inquiries);
    auto boardController = std::make_shared<BoardController>(adminAuth, board);
    auto serviceController = std::make_shared<ServiceController>();
    auto healthController = std::make_shared<HealthController>();

    auto &app = drogon::app();
    registerAuthRoutes(app, authController);
    registerInquiryRoutes(app, inquiryController);
    registerBoardRoutes(app, boardController);
    registerServiceRoutes(app, serviceController);
    registerHealthRoutes(app, healthController);

    app.addListener(listenAddress, static_cast<uint16_t>(port));
    app.run();
}
