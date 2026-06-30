#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

class StationManager;

struct Edge {
    int dest;
    int time;
    std::wstring line;
};

class Graph {
public:
    bool loadEdges(const std::filesystem::path &csvPath);
    bool addTransferEdges(const StationManager &stationManager,
                          int transferTime = 5,
                          const std::unordered_map<std::wstring, int> *stationTransferTimes = nullptr);
    const std::unordered_map<int, std::vector<Edge>> &getAdjacency() const;
    void addEdge(int src, int dest, int time, const std::wstring &line);
    std::vector<std::wstring> getLineNames() const;
    std::vector<int> getStationsOnLine(const std::wstring &lineName) const;

private:
    std::unordered_map<int, std::vector<Edge>> adjacency;
};
