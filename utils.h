#pragma once

#include <filesystem>
#include <string>
#include <vector>

bool readTextFile(const std::filesystem::path &path, std::wstring &text);
std::vector<std::wstring> splitCsvLine(const std::wstring &line);
std::wstring trim(const std::wstring &str);
bool parseOpenStatus(const std::wstring &status);
