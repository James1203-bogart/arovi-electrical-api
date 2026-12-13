#include "Environment.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace
{
std::string trim(std::string value)
{
    const auto first = std::find_if_not(value.begin(), value.end(), [](unsigned char character) {
        return std::isspace(character) != 0;
    });
    const auto last = std::find_if_not(value.rbegin(), value.rend(), [](unsigned char character) {
        return std::isspace(character) != 0;
    }).base();
    return first < last ? std::string(first, last) : std::string{};
}
}

void loadDotEnv(const std::string &path)
{
    std::ifstream file(path);
    if (!file.is_open())
    {
        std::error_code error;
        const bool exists = std::filesystem::exists(path, error);
        if (error)
        {
            throw std::runtime_error("Could not check whether the .env file exists.");
        }
        if (exists)
        {
            throw std::runtime_error("Could not read the .env file.");
        }
        return;
    }

    std::string line;
    std::size_t lineNumber = 0;
    while (std::getline(file, line))
    {
        ++lineNumber;
        auto entry = trim(line);
        if (entry.empty() || entry.front() == '#')
        {
            continue;
        }
        if (entry.rfind("export ", 0) == 0)
        {
            entry = trim(entry.substr(7));
        }

        const auto separator = entry.find('=');
        if (separator == std::string::npos)
        {
            throw std::runtime_error(".env line " + std::to_string(lineNumber) +
                                     " must use KEY=VALUE format.");
        }

        const auto key = trim(entry.substr(0, separator));
        auto value = trim(entry.substr(separator + 1));
        const bool validKey = !key.empty() &&
                              (std::isalpha(static_cast<unsigned char>(key.front())) ||
                               key.front() == '_') &&
                              std::all_of(key.begin() + 1, key.end(), [](unsigned char character) {
                                  return std::isalnum(character) || character == '_';
                              });
        if (!validKey)
        {
            throw std::runtime_error(".env line " + std::to_string(lineNumber) +
                                     " has an invalid variable name.");
        }

        if (!value.empty() && (value.front() == '"' || value.front() == '\''))
        {
            if (value.size() < 2 || value.back() != value.front())
            {
                throw std::runtime_error(".env line " + std::to_string(lineNumber) +
                                         " has an unmatched quote.");
            }
            value = value.substr(1, value.size() - 2);
        }

        if (setenv(key.c_str(), value.c_str(), 0) != 0)
        {
            throw std::runtime_error("Could not load a variable from the .env file.");
        }
    }

    if (file.bad())
    {
        throw std::runtime_error("Could not read the .env file completely.");
    }
}

std::string environmentValue(const char *name, const std::string &fallback)
{
    const char *value = std::getenv(name);
    return value && *value ? std::string(value) : fallback;
}
