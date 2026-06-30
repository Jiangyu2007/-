#include "graph.h"
#include "utils.h"
#include "station.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <set>
#include <unordered_set>

bool Graph::loadEdges(const std::filesystem::path &csvPath) {
    std::wstring text;
    if (!readTextFile(csvPath, text))
        return false;
    adjacency.clear();
    std::wistringstream file(text);
    std::wstring line;
    bool hasEdge = false;
    while (std::getline(file, line)) {
        auto fields = splitCsvLine(line);
        if (fields.size() < 5)
            continue;
        try {
            int src = std::stoi(trim(fields[0]));
            int dest = std::stoi(trim(fields[1]));
            std::wstring lineName = trim(fields[2]);
            std::wstring direction = trim(fields[3]);
            if (!direction.empty())
                lineName += L" " + direction;
            int time = std::stoi(trim(fields[4]));
            addEdge(src, dest, time, lineName);
            hasEdge = true;
        } catch (...) {
            continue;
        }
    }
    return hasEdge;
}

const std::unordered_map<int, std::vector<Edge>> &Graph::getAdjacency() const {
    return adjacency;
}

void Graph::addEdge(int src, int dest, int time, const std::wstring &line) {
    adjacency[src].push_back(Edge{dest, time, line});
}

bool Graph::addTransferEdges(const StationManager &stationManager,
                             int transferTime,
                             const std::unordered_map<std::wstring, int> *stationTransferTimes) {
    std::unordered_map<std::wstring, std::vector<int>> stationNameToIds;
    for (const auto &p : stationManager.getAllStations()) {
        if (!p.second.name.empty()) {
            stationNameToIds[p.second.name].push_back(p.first);
        }
    }
    for (const auto &pair : stationNameToIds) {
        int stationTransferTime = transferTime;
        if (stationTransferTimes) {
            auto tIt = stationTransferTimes->find(pair.first);
            if (tIt != stationTransferTimes->end() && tIt->second > 0)
                stationTransferTime = tIt->second;
        }
        const auto &ids = pair.second;
        if (ids.size() < 2)
            continue;
        for (size_t i = 0; i < ids.size(); ++i) {
            for (size_t j = i + 1; j < ids.size(); ++j) {
                int a = ids[i];
                int b = ids[j];
                if (a == b)
                    continue;
                adjacency[a].push_back(Edge{b, stationTransferTime, L"换乘"});
                adjacency[b].push_back(Edge{a, stationTransferTime, L"换乘"});
            }
        }
    }
    return true;
}

static std::wstring normalizeLineName(const std::wstring &line) {
    auto pos = line.find(L' ');
    if (pos != std::wstring::npos) {
        std::wstring base = line.substr(0, pos);
        std::wstring suffix = line.substr(pos + 1);
        if (suffix == L"内圈" || suffix == L"外圈")
            return base;
    }
    return line;
}

static bool isQueryableLine(const std::wstring &line) {
    return !line.empty() && line != L"换乘";
}

std::vector<std::wstring> Graph::getLineNames() const {
    std::set<std::wstring> lines;
    for (const auto &pair : adjacency) {
        for (const auto &edge : pair.second) {
            std::wstring normalized = normalizeLineName(edge.line);
            if (isQueryableLine(normalized))
                lines.insert(normalized);
        }
    }
    return std::vector<std::wstring>(lines.begin(), lines.end());
}

std::vector<int> Graph::getStationsOnLine(const std::wstring &lineName) const {
    std::wstring normalizedQuery = normalizeLineName(lineName);
    if (!isQueryableLine(normalizedQuery))
        return {};
    std::unordered_map<int, std::set<int>> lineAdj;
    std::vector<int> srcIds;
    srcIds.reserve(adjacency.size());
    for (const auto &pair : adjacency)
        srcIds.push_back(pair.first);
    std::sort(srcIds.begin(), srcIds.end());

    for (int src : srcIds) {
        const auto &edges = adjacency.at(src);
        for (const auto &edge : edges) {
            if (normalizeLineName(edge.line) == normalizedQuery) {
                lineAdj[src].insert(edge.dest);
                lineAdj[edge.dest].insert(src);
            }
        }
    }
    if (lineAdj.empty())
        return {};
    std::vector<int> endpoints;
    for (const auto &pair : lineAdj) {
        if (pair.second.size() == 1)
            endpoints.push_back(pair.first);
    }
    int start = -1;
    if (!endpoints.empty()) {
        std::sort(endpoints.begin(), endpoints.end());
        start = endpoints.front();
    } else {
        std::vector<int> nodes;
        nodes.reserve(lineAdj.size());
        for (const auto &pair : lineAdj)
            nodes.push_back(pair.first);
        std::sort(nodes.begin(), nodes.end());
        start = nodes.front();
    }
    std::vector<int> result;
    std::unordered_set<int> visited;
    int current = start;
    int previous = -1;
    while (true) {
        result.push_back(current);
        visited.insert(current);
        int nextNode = -1;
        for (int neighbor : lineAdj[current]) {
            if (neighbor == previous)
                continue;
            if (visited.count(neighbor) && lineAdj[current].size() > 1)
                continue;
            nextNode = neighbor;
            break;
        }
        if (nextNode == -1)
            break;
        previous = current;
        current = nextNode;
    }
    return result;
}
