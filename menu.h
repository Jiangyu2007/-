#pragma once

#include "graph.h"
#include "pathfinder.h"
#include "station.h"
#include <string>

class Menu {
public:
    Menu(StationManager &stationManager, Graph &graph, Pathfinder &pathfinder);
    void run();

private:
    StationManager &stationManager;
    Graph &graph;
    Pathfinder &pathfinder;

    void showMainMenu();
    void handlePathQueries();
    void handleStationQuery();
    void handleLineQuery();
    void handleStatusManagement();
    void analyzeClosureImpact();
    void displayPathInfo(const PathInfo &path) const;
    int selectStationByFuzzy(const std::wstring &prompt) const;
    int inputStationId(const std::wstring &prompt) const;
    std::wstring inputLineName(const std::wstring &prompt) const;
    std::wstring inputString(const std::wstring &prompt) const;
};
