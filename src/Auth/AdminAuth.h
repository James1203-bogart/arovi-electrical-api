#pragma once

#include <array>
#include <chrono>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

class AdminAuth
{
  public:
    enum class LoginResult
    {
        success,
        notConfigured,
        invalidCredentials,
        rateLimited
    };

    AdminAuth(std::string username, std::string password);

    bool configured() const;
    const std::string &username() const;
    LoginResult login(const std::string &username,
                      const std::string &password,
                      const std::string &clientAddress,
                      std::string &sessionToken);
    bool isValidSession(const std::string &sessionToken);
    void logout(const std::string &sessionToken);

  private:
    using Clock = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;

    std::string username_;
    std::array<unsigned char, 16> salt_{};
    std::array<unsigned char, 32> passwordHash_{};
    bool configured_{false};
    std::mutex mutex_;
    std::unordered_map<std::string, TimePoint> sessions_;
    std::unordered_map<std::string, std::vector<TimePoint>> failedAttempts_;
};
