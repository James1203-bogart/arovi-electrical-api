#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

class PostgresConnection;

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

class InquiryStore
{
  public:
    explicit InquiryStore(const std::string &connectionString);
    ~InquiryStore();

    InquiryStore(const InquiryStore &) = delete;
    InquiryStore &operator=(const InquiryStore &) = delete;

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
