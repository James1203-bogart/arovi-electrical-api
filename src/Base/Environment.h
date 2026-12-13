#pragma once

#include <string>

void loadDotEnv(const std::string &path = ".env");
std::string environmentValue(const char *name, const std::string &fallback = {});
