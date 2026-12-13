#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "PostgresConnection.h"

struct Inquiry
{
    std::int64_t id;
    std::string name;
    std::string email;
    std::string phone;
    std::string service;
    std::string message;
    std::string createdAt;
};

class InquiryRepository
{
  public:
    explicit InquiryRepository(const std::string &connectionString);
    ~InquiryRepository();

    InquiryRepository(const InquiryRepository &) = delete;
    InquiryRepository &operator=(const InquiryRepository &) = delete;

    void save(const std::string &name,
              const std::string &email,
              const std::string &phone,
              const std::string &service,
              const std::string &message);
    std::vector<Inquiry> listRecent();

  private:
    std::unique_ptr<PostgresConnection> database_;
    std::mutex mutex_;
};
