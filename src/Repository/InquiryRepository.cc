#include "InquiryRepository.h"

#include "PostgresConnection.h"

#include <mutex>
#include <stdexcept>

namespace
{
std::string columnText(PGresult *result, int row, int column)
{
    const auto *value = PQgetvalue(result, row, column);
    return value ? std::string(value) : std::string{};
}
}

InquiryRepository::InquiryRepository(const std::string &connectionString)
    : database_(std::make_unique<PostgresConnection>(connectionString))
{
    initializePostgresSchema(*database_);
}

InquiryRepository::~InquiryRepository() = default;

void InquiryRepository::save(const std::string &name,
                        const std::string &email,
                        const std::string &phone,
                        const std::string &service,
                        const std::string &message)
{
    std::lock_guard<std::mutex> lock(mutex_);
    database_->execute(
        "INSERT INTO public.inquiries (name, email, phone, service, message) "
        "VALUES ($1, $2, $3, $4, $5);",
        {name, email, phone, service, message});
}

std::vector<Inquiry> InquiryRepository::listRecent()
{
    std::lock_guard<std::mutex> lock(mutex_);
    const auto result = database_->execute(
        "SELECT id, name, email, phone, service, message, "
        "to_char(created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS.US\"Z\"') "
        "FROM public.inquiries ORDER BY id DESC LIMIT 100;");

    std::vector<Inquiry> inquiries;
    inquiries.reserve(static_cast<std::size_t>(PQntuples(result.get())));
    for (int row = 0; row < PQntuples(result.get()); ++row)
    {
        inquiries.push_back({
            std::stoll(columnText(result.get(), row, 0)),
            columnText(result.get(), row, 1),
            columnText(result.get(), row, 2),
            columnText(result.get(), row, 3),
            columnText(result.get(), row, 4),
            columnText(result.get(), row, 5),
            columnText(result.get(), row, 6),
        });
    }

    return inquiries;
}
