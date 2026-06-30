#include "station.h"
#include "utils.h"

#include <sstream>
#include <algorithm>
#include <cwctype>
#include <set>

bool StationManager::loadStations(const std::filesystem::path &csvPath) {
    std::wstring text;
    if (!readTextFile(csvPath, text))
        return false;

    stations.clear();
    std::wistringstream file(text);
    std::wstring line;
    if (!std::getline(file, line))
        return false; // header
    while (std::getline(file, line)) {
        auto fields = splitCsvLine(line);
        if (fields.size() < 4)
            continue;
        Station s;
        try {
            s.id = std::stoi(trim(fields[0]));
        } catch (...) { continue; }
        s.name = trim(fields[1]);
        s.line = trim(fields[2]);
        s.open = parseOpenStatus(fields[3]);
        stations[s.id] = s;
    }
    return !stations.empty();
}

bool StationManager::loadInitialStations(const std::filesystem::path &csvPath) {
    std::wstring text;
    if (!readTextFile(csvPath, text))
        return false;

    initialStations.clear();
    std::wistringstream file(text);
    std::wstring line;
    if (!std::getline(file, line))
        return false; // header
    while (std::getline(file, line)) {
        auto fields = splitCsvLine(line);
        if (fields.size() < 4)
            continue;
        Station s;
        try {
            s.id = std::stoi(trim(fields[0]));
        } catch (...) { continue; }
        s.name = trim(fields[1]);
        s.line = trim(fields[2]);
        s.open = parseOpenStatus(fields[3]);
        initialStations[s.id] = s;
    }
    // if stations already loaded, sync
    if (!initialStations.empty() && stations.empty())
        stations = initialStations;
    return !initialStations.empty();
}

StatusUpdateReport StationManager::updateStatusFromCsv(const std::filesystem::path &csvPath) {
    StatusUpdateReport report;
    std::wstring text;
    if (!readTextFile(csvPath, text))
        return report;
    std::wistringstream file(text);
    std::wstring line;
    if (!std::getline(file, line))
        return report; // header
    auto headerFields = splitCsvLine(line);
    for (auto &field : headerFields)
        field = trim(field);

    auto findHeaderIndex = [&](const std::vector<std::wstring> &candidates) {
        for (size_t i = 0; i < headerFields.size(); ++i) {
            for (const auto &candidate : candidates) {
                if (headerFields[i] == candidate)
                    return static_cast<int>(i);
            }
        }
        return -1;
    };

    int idCol = findHeaderIndex({L"站点ID", L"站点Id", L"ID", L"id"});
    int nameCol = findHeaderIndex({L"站点名", L"站点名称", L"名称", L"name"});
    int lineCol = findHeaderIndex({L"所属线路", L"线路", L"line"});
    int statusCol = findHeaderIndex({L"运营状态", L"状态", L"open", L"status"});

    // Fallback for old two-column format without strict header names.
    if (idCol == -1 && nameCol == -1 && !headerFields.empty())
        idCol = 0;
    if (statusCol == -1 && headerFields.size() >= 2)
        statusCol = 1;

    auto parseOpenStatusStrict = [](const std::wstring &raw, bool &ok) {
        std::wstring normalized = trim(raw);
        std::transform(normalized.begin(), normalized.end(), normalized.begin(), [](wchar_t c) { return std::towlower(c); });
        if (normalized == L"开启" || normalized == L"开" || normalized == L"open" || normalized == L"true" || normalized == L"1") {
            ok = true;
            return true;
        }
        if (normalized == L"关闭" || normalized == L"关" || normalized == L"close" || normalized == L"closed" || normalized == L"false" || normalized == L"0") {
            ok = true;
            return false;
        }
        ok = false;
        return false;
    };

    while (std::getline(file, line)) {
        report.totalRows++;
        auto fields = splitCsvLine(line);
        for (auto &field : fields)
            field = trim(field);

        if (statusCol < 0 || statusCol >= static_cast<int>(fields.size())) {
            report.invalidRows++;
            continue;
        }

        bool statusOk = false;
        bool openState = parseOpenStatusStrict(fields[statusCol], statusOk);
        if (!statusOk) {
            report.invalidRows++;
            continue;
        }

        bool updated = false;

        if (idCol >= 0 && idCol < static_cast<int>(fields.size())) {
            int id = 0;
            try {
                id = std::stoi(fields[idCol]);
            } catch (...) {
                id = 0;
            }
            if (id != 0) {
                auto it = stations.find(id);
                if (it != stations.end()) {
                    it->second.open = openState;
                    updated = true;
                }
            }
        }

        if (!updated && nameCol >= 0 && nameCol < static_cast<int>(fields.size())) {
            const std::wstring &stationName = fields[nameCol];
            if (!stationName.empty()) {
                if (lineCol >= 0 && lineCol < static_cast<int>(fields.size()) && !fields[lineCol].empty()) {
                    int stationId = getStationIdByNameOnLine(fields[lineCol], stationName);
                    if (stationId != -1) {
                        stations[stationId].open = openState;
                        updated = true;
                    }
                } else {
                    for (auto &p : stations) {
                        if (p.second.name == stationName) {
                            p.second.open = openState;
                            updated = true;
                        }
                    }
                }
            }
        }

        if (updated) {
            report.updatedRows++;
        } else {
            report.missingStationRows++;
        }
    }
    report.success = true;
    return report;
}

bool StationManager::resetToInitialState() {
    if (initialStations.empty())
        return false;
    stations = initialStations;
    return true;
}

bool StationManager::setStationStatus(int stationId, bool openState) {
    auto it = stations.find(stationId);
    if (it == stations.end()) return false;
    it->second.open = openState;
    return true;
}

bool StationManager::setStationStatusByName(const std::wstring &stationName, bool openState) {
    bool updated = false;
    for (auto &p : stations) {
        if (p.second.name == stationName) {
            p.second.open = openState;
            updated = true;
        }
    }
    return updated;
}

std::vector<Station> StationManager::fuzzySearch(const std::wstring &keyword) const {
    std::vector<Station> result;
    if (keyword.empty()) return result;
    std::wstring lowerKeyword = keyword;
    std::transform(lowerKeyword.begin(), lowerKeyword.end(), lowerKeyword.begin(), [](wchar_t c){ return std::towlower(c); });
    for (const auto &p : stations) {
        std::wstring name = p.second.name;
        std::transform(name.begin(), name.end(), name.begin(), [](wchar_t c){ return std::towlower(c); });
        if (name.find(lowerKeyword) != std::wstring::npos)
            result.push_back(p.second);
    }
    return result;
}

std::vector<std::wstring> StationManager::getLinesForStationName(const std::wstring &stationName) const {
    std::set<std::wstring> lines;
    for (const auto &p : stations) {
        if (p.second.name == stationName)
            lines.insert(p.second.line);
    }
    return std::vector<std::wstring>(lines.begin(), lines.end());
}

std::vector<Station> StationManager::getClosedStations() const {
    std::vector<Station> result;
    for (const auto &p : stations) {
        if (!p.second.open)
            result.push_back(p.second);
    }
    return result;
}

std::vector<Station> StationManager::getStationsByLine(const std::wstring &lineName) const {
    std::vector<Station> result;
    for (const auto &p : stations) {
        if (p.second.line == lineName)
            result.push_back(p.second);
    }
    // Optional: sort by id
    std::sort(result.begin(), result.end(), [](const Station &a, const Station &b){ return a.id < b.id; });
    return result;
}

bool StationManager::stationExists(int stationId) const {
    return stations.find(stationId) != stations.end();
}

bool StationManager::isStationOpen(int stationId) const {
    auto it = stations.find(stationId);
    return it == stations.end() ? false : it->second.open;
}

Station StationManager::getStation(int stationId) const {
    auto it = stations.find(stationId);
    if (it == stations.end()) return Station();
    return it->second;
}

int StationManager::getStationIdByName(const std::wstring &stationName) const {
    for (const auto &p : stations) {
        if (p.second.name == stationName)
            return p.first;
    }
    return -1;
}

int StationManager::getStationIdByNameOnLine(const std::wstring &lineName, const std::wstring &stationName) const {
    for (const auto &p : stations) {
        if (p.second.line == lineName && p.second.name == stationName)
            return p.first;
    }
    return -1;
}

std::vector<std::wstring> StationManager::getAllLines() const {
    std::set<std::wstring> lines;
    for (const auto &p : stations) {
        if (!p.second.line.empty())
            lines.insert(p.second.line);
    }
    return std::vector<std::wstring>(lines.begin(), lines.end());
}

const std::unordered_map<int, Station> &StationManager::getAllStations() const {
    return stations;
}
