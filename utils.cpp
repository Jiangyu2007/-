#include "utils.h"
#include <fstream>
#include <sstream>
#include <codecvt>
#include <locale>
#include <algorithm>
#include <cwctype>

bool readTextFile(const std::filesystem::path &path, std::wstring &text) {
    std::ifstream file(path, std::ios::binary);
    if (!file)
        return false;
    std::string raw((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (raw.size() >= 3 && static_cast<unsigned char>(raw[0]) == 0xEF && static_cast<unsigned char>(raw[1]) == 0xBB && static_cast<unsigned char>(raw[2]) == 0xBF)
        raw.erase(0, 3);
    std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>> converter;
    try {
        text = converter.from_bytes(raw);
    } catch (...) {
        return false;
    }
    return true;
}

std::vector<std::wstring> splitCsvLine(const std::wstring &line) {
    std::vector<std::wstring> result;
    std::wstring current;
    bool inQuotes = false;
    for (wchar_t ch : line) {
        if (ch == L'"') {
            inQuotes = !inQuotes;
        } else if (!inQuotes && (ch == L',' || ch == L'\t')) {
            result.push_back(current);
            current.clear();
        } else {
            current.push_back(ch);
        }
    }
    result.push_back(current);
    return result;
}

std::wstring trim(const std::wstring &str) {
    const std::wstring whitespace = L" \t\r\n";
    size_t start = str.find_first_not_of(whitespace);
    if (start == std::wstring::npos)
        return L"";
    size_t end = str.find_last_not_of(whitespace);
    return str.substr(start, end - start + 1);
}

bool parseOpenStatus(const std::wstring &status) {
    std::wstring trimmed = trim(status);
    std::wstring lower = trimmed;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](wchar_t c){ return std::towlower(c); });
    if (lower.empty())
        return false;
    return lower == L"开启" || lower == L"开" || lower == L"open" || lower == L"true" || lower == L"1";
}
