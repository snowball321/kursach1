#pragma once

#include <filesystem>
#include <string>

void createAccount(const std::filesystem::path& file, const std::string& login,
                   const std::string& password);
bool authenticate(const std::filesystem::path& file, const std::string& login,
                  const std::string& password);

std::filesystem::path profileDirectory(const std::filesystem::path& root, const std::string& login);
