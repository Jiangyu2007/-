#pragma once

#include "graph.h"
#include "station.h"
#include <vector>
#include <string>

struct PathInfo {
    std::vector<int> stations;
    std::vector<std::wstring> lineNames;
    std::vector<int> segmentTimes;
    int totalTime = 0;
    int transferCount = 0;
};

class Pathfinder {
public:
    Pathfinder(const Graph &graph, const StationManager &stationManager);
    PathInfo shortestPath(int startId, int endId) const;
    std::vector<PathInfo> kShortestTimePaths(int startId, int endId, int k) const;
    PathInfo minTransferPath(int startId, int endId) const;
    std::vector<PathInfo> kMinTransferPaths(int startId, int endId, int k) const;

private:
    const Graph &graph;
    const StationManager &stationManager;
    bool isStationAvailable(int stationId) const;
    PathInfo finalizePath(const std::vector<int> &stations,
                          const std::vector<std::wstring> &segmentLines,
                          const std::vector<int> &segmentTimes) const;
};
