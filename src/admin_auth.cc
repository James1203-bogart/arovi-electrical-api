#include "admin_auth.h"

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace
{
constexpr int kPasswordIterations = 600000;
constexpr std::size_t kMaxPasswordLength = 256;
constexpr auto kSessionLifetime = std::chrono::hours(8);
constexpr auto kAttemptWindow = std::chrono::minutes(15);
constexpr std::size_t kMaxFailedAttempts = 5;

std::array<unsigned char, 32> derivePasswordHash(
    const std::string &password,
    const std::array<unsigned char, 16> &salt)
{
    std::array<unsigned char, 32> hash{};
    if (PKCS5_PBKDF2_HMAC(password.data(),
                          static_cast<int>(password.size()),
                          salt.data(),
                          static_cast<int>(salt.size()),
                          kPasswordIterations,
                          EVP_sha256(),
                          static_cast<int>(hash.size()),
                          hash.data()) != 1)
    {
        throw std::runtime_error("Could not derive the admin password hash.");
    }
    return hash;
}

std::string randomSessionToken()
{
    std::array<unsigned char, 32> bytes{};
    if (RAND_bytes(bytes.data(), static_cast<int>(bytes.size())) != 1)
    {
        throw std::runtime_error("Could not generate an admin session token.");
    }

    constexpr char digits[] = "0123456789abcdef";
    std::string token;
    token.reserve(bytes.size() * 2);
    for (const auto byte : bytes)
    {
        token.push_back(digits[byte >> 4]);
        token.push_back(digits[byte & 0x0f]);
    }
    return token;
}
}

AdminAuth::AdminAuth(std::string username, std::string password)
{
    if (username.empty() && password.empty())
    {
        return;
    }
    if (username.empty())
    {
        throw std::invalid_argument("AROVI_ADMIN_USERNAME must not be empty.");
    }
    if (password.empty())
    {
        throw std::invalid_argument("AROVI_ADMIN_PASSWORD must not be empty.");
    }
    if (username.size() > 64)
    {
        throw std::invalid_argument("AROVI_ADMIN_USERNAME must be at most 64 characters.");
    }
    if (password.size() < 15)
    {
        throw std::invalid_argument(
            "AROVI_ADMIN_PASSWORD must be at least 15 characters. Password input is hidden; type it and press Enter.");
    }
    if (password.size() > kMaxPasswordLength)
    {
        throw std::invalid_argument("AROVI_ADMIN_PASSWORD must be at most 256 characters.");
    }
    if (RAND_bytes(salt_.data(), static_cast<int>(salt_.size())) != 1)
    {
        throw std::runtime_error("Could not generate the admin password salt.");
    }

    username_ = std::move(username);
    passwordHash_ = derivePasswordHash(password, salt_);
    OPENSSL_cleanse(password.data(), password.size());
    configured_ = true;
}

bool AdminAuth::configured() const
{
    return configured_;
}

const std::string &AdminAuth::username() const
{
    return username_;
}

AdminAuth::LoginResult AdminAuth::login(const std::string &username,
                                        const std::string &password,
                                        const std::string &clientAddress,
                                        std::string &sessionToken)
{
    if (!configured_)
    {
        return LoginResult::notConfigured;
    }

    const auto now = Clock::now();
    std::lock_guard<std::mutex> lock(mutex_);

    for (auto it = failedAttempts_.begin(); it != failedAttempts_.end();)
    {
        auto &attempts = it->second;
        attempts.erase(std::remove_if(attempts.begin(),
                                      attempts.end(),
                                      [now](const TimePoint &attempt) {
                                          return now - attempt >= kAttemptWindow;
                                      }),
                       attempts.end());
        if (attempts.empty())
        {
            it = failedAttempts_.erase(it);
        }
        else
        {
            ++it;
        }
    }

    auto &attempts = failedAttempts_[clientAddress];
    if (attempts.size() >= kMaxFailedAttempts)
    {
        return LoginResult::rateLimited;
    }

    auto candidateHash = derivePasswordHash(password, salt_);
    const bool passwordMatches =
        CRYPTO_memcmp(candidateHash.data(), passwordHash_.data(), passwordHash_.size()) == 0;
    OPENSSL_cleanse(candidateHash.data(), candidateHash.size());

    if (username != username_ || !passwordMatches)
    {
        attempts.push_back(now);
        return LoginResult::invalidCredentials;
    }

    failedAttempts_.erase(clientAddress);
    for (auto it = sessions_.begin(); it != sessions_.end();)
    {
        if (it->second <= now)
        {
            it = sessions_.erase(it);
        }
        else
        {
            ++it;
        }
    }

    sessionToken = randomSessionToken();
    sessions_[sessionToken] = now + kSessionLifetime;
    return LoginResult::success;
}

bool AdminAuth::isValidSession(const std::string &sessionToken)
{
    if (!configured_ || sessionToken.empty())
    {
        return false;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    const auto session = sessions_.find(sessionToken);
    if (session == sessions_.end())
    {
        return false;
    }

    if (session->second <= Clock::now())
    {
        sessions_.erase(session);
        return false;
    }
    return true;
}

void AdminAuth::logout(const std::string &sessionToken)
{
    std::lock_guard<std::mutex> lock(mutex_);
    sessions_.erase(sessionToken);
}
