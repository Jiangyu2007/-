#pragma once

#include <filesystem>
#include <string>
#include <vector>
#include <unordered_map>

struct Station {
    int id = 0;
    std::wstring name;
    std::wstring line;
    bool open = false;
};

struct StatusUpdateReport {
    bool success = false;
    int totalRows = 0;
    int updatedRows = 0;
    int missingStationRows = 0;
    int invalidRows = 0;
};

class StationManager {
public:
    bool loadStations(const std::filesystem::path &csvPath);
    bool loadInitialStations(const std::filesystem::path &csvPath);
    StatusUpdateReport updateStatusFromCsv(const std::filesystem::path &csvPath);
    bool resetToInitialState();
    bool setStationStatus(int stationId, bool openState);
    bool setStationStatusByName(const std::wstring &stationName, bool openState);
    std::vector<Station> fuzzySearch(const std::wstring &keyword) const;
    std::vector<std::wstring> getLinesForStationName(const std::wstring &stationName) const;
    std::vector<Station> getClosedStations() const;
    std::vector<Station> getStationsByLine(const std::wstring &lineName) const;
    bool stationExists(int stationId) const;
    bool isStationOpen(int stationId) const;
    Station getStation(int stationId) const;
    int getStationIdByName(const std::wstring &stationName) const;
    int getStationIdByNameOnLine(const std::wstring &lineName, const std::wstring &stationName) const;
    std::vector<std::wstring> getAllLines() const;
    const std::unordered_map<int, Station> &getAllStations() const;

private:
    std::unordered_map<int, Station> stations;
    std::unordered_map<int, Station> initialStations;
};
