#include "ServiceController.h"

#include <array>

namespace
{
struct Service
{
    const char *id;
    const char *title;
    const char *description;
    std::array<const char *, 2> details;
};

constexpr Service services[] = {
    {"electrical-design-analysis", "Electrical Design & Engineering Analysis",
     "Electrical planning, technical calculations, and drawing services for building projects.",
     {"Drafting proposed and as-built electrical plans, including revisions for permits and utility approvals; plans requiring professional sign-and-seal are signed and sealed by a Professional Electrical Engineer (PEE).",
      "Performing load computations, short-circuit analysis, and voltage-drop calculations to assess system safety and prevent overloading."}},
    {"construction-fit-out", "Construction & Fit-Out (Build Services)",
     "Electrical construction and fit-out services for commercial, industrial, and residential projects.",
     {"Installing wiring, lighting, and power distribution for offices, car showrooms, retail spaces, and industrial facilities such as cold storage warehouses.",
      "Installing main feeder lines, fabricating electrical panel boards, and upgrading single-phase residential systems to three-phase commercial or industrial power."}},
    {"testing-inspection-maintenance", "Testing, Inspection & Maintenance",
     "Site assessments, electrical testing, troubleshooting, and preventive maintenance.",
     {"Assessing existing buildings to diagnose electrical faults or determine whether wiring can support new equipment.",
      "Performing insulation-resistance testing and routine load assessments to support commercial facility maintenance and compliance with the Philippine Electrical Code (PEC)."}},
};
}

drogon::HttpResponsePtr ServiceController::list()
{
    Json::Value body(Json::arrayValue);
    for (const auto &service : services)
    {
        Json::Value item;
        item["id"] = service.id;
        item["title"] = service.title;
        item["description"] = service.description;
        Json::Value details(Json::arrayValue);
        for (const auto *detail : service.details)
        {
            details.append(detail);
        }
        item["details"] = details;
        body.append(item);
    }
    return drogon::HttpResponse::newHttpJsonResponse(body);
}
