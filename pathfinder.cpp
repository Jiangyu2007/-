#include "pathfinder.h"
#include <queue>
#include <limits>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <memory>

struct State {
    int stationId;
    std::wstring currentLine;

    bool operator==(const State &other) const noexcept {
        return stationId == other.stationId && currentLine == other.currentLine;
    }
};

struct StateHash {
    size_t operator()(const State &s) const noexcept {
        size_t h1 = std::hash<int>{}(s.stationId);
        size_t h2 = std::hash<std::wstring>{}(s.currentLine);
        return h1 ^ (h2 << 1);
    }
};

struct DijkstraNode {
    State state;
    int totalTime;
    int transferCount;
};

struct PrevStep {
    State prevState;
    std::wstring edgeLine;
    int edgeTime;
};
static std::wstring transferLineKey(const std::wstring &line) {
    auto pos = line.find(L' ');
    if (pos != std::wstring::npos) {
        std::wstring base = line.substr(0, pos);
        std::wstring suffix = line.substr(pos + 1);
        if (suffix == L"内圈" || suffix == L"外圈")
            return base;
    }
    return line;
}

struct DijkstraCompare {
    bool operator()(const DijkstraNode &a, const DijkstraNode &b) const {
        if (a.totalTime != b.totalTime)
            return a.totalTime > b.totalTime;
        return a.transferCount > b.transferCount;
    }
};

struct TransferCompare {
    bool operator()(const DijkstraNode &a, const DijkstraNode &b) const {
        if (a.transferCount != b.transferCount)
            return a.transferCount > b.transferCount;
        return a.totalTime > b.totalTime;
    }
};

Pathfinder::Pathfinder(const Graph &graph, const StationManager &stationManager)
    : graph(graph), stationManager(stationManager) {}

bool Pathfinder::isStationAvailable(int stationId) const {
    return stationManager.stationExists(stationId) && stationManager.isStationOpen(stationId);
}

PathInfo Pathfinder::finalizePath(const std::vector<int> &stations,
                                  const std::vector<std::wstring> &segmentLines,
                                  const std::vector<int> &segmentTimes) const {
    PathInfo path;
    path.stations = stations;
    if (stations.empty())
        return path;
    if (segmentLines.size() + 1 != stations.size() || segmentTimes.size() != segmentLines.size())
        return PathInfo{};

    path.lineNames = segmentLines;
    path.segmentTimes = segmentTimes;
    path.totalTime = 0;
    path.transferCount = 0;
    std::wstring prevRideLine;
    for (size_t i = 0; i < segmentLines.size(); ++i) {
        const std::wstring &edgeLine = segmentLines[i];
        path.totalTime += segmentTimes[i];
        std::wstring edgeKey = transferLineKey(edgeLine);
        if (edgeLine != L"换乘" && !prevRideLine.empty() && edgeKey != prevRideLine)
            path.transferCount++;
        if (edgeLine != L"换乘")
            prevRideLine = edgeKey;
    }
    return path;
}

PathInfo Pathfinder::shortestPath(int startId, int endId) const {
    const auto &adj = graph.getAdjacency();
    std::unordered_map<State, int, StateHash> bestTime;
    std::unordered_map<State, int, StateHash> bestTransfers;
    std::unordered_map<State, PrevStep, StateHash> predecessor;
    std::priority_queue<DijkstraNode, std::vector<DijkstraNode>, DijkstraCompare> pq;

    State startState{startId, L""};
    bestTime[startState] = 0;
    bestTransfers[startState] = 0;
    pq.push({startState, 0, 0});

    bool found = false;
    State bestEndState;
    int bestEndTime = std::numeric_limits<int>::max();
    int bestEndTransfers = std::numeric_limits<int>::max();

    while (!pq.empty()) {
        auto node = pq.top();
        pq.pop();
        int stationId = node.state.stationId;
        if (!isStationAvailable(stationId))
            continue;
        if (stationId == endId) {
            if (node.totalTime < bestEndTime || (node.totalTime == bestEndTime && node.transferCount < bestEndTransfers)) {
                found = true;
                bestEndState = node.state;
                bestEndTime = node.totalTime;
                bestEndTransfers = node.transferCount;
            }
        }
        auto it = adj.find(stationId);
        if (it == adj.end())
            continue;
        for (const auto &edge : it->second) {
            if (!isStationAvailable(edge.dest))
                continue;
            State nextState{edge.dest, edge.line};
            int nextTime = node.totalTime + edge.time;
            int nextTransfers = node.transferCount;
                if (!node.state.currentLine.empty() && edge.line != L"换乘" && transferLineKey(edge.line) != transferLineKey(node.state.currentLine))
                nextTransfers++;
            if (edge.line == L"换乘")
                nextState.currentLine = node.state.currentLine;
            bool better = false;
            if (!bestTime.count(nextState) || nextTime < bestTime[nextState])
                better = true;
            else if (nextTime == bestTime[nextState] && nextTransfers < bestTransfers[nextState])
                better = true;
            if (better) {
                bestTime[nextState] = nextTime;
                bestTransfers[nextState] = nextTransfers;
                predecessor[nextState] = PrevStep{node.state, edge.line, edge.time};
                pq.push({nextState, nextTime, nextTransfers});
            }
        }
    }

    if (!found)
        return PathInfo{};

    std::vector<int> stations;
    std::vector<std::wstring> segmentLines;
    std::vector<int> segmentTimes;
    State current = bestEndState;
    bool reachedStart = (startId == endId);
    while (!(current.stationId == startId && current.currentLine.empty())) {
        stations.push_back(current.stationId);
        auto it = predecessor.find(current);
        if (it == predecessor.end()) {
            reachedStart = false;
            break;
        }
        segmentLines.push_back(it->second.edgeLine);
        segmentTimes.push_back(it->second.edgeTime);
        current = it->second.prevState;
        if (current.stationId == startId && current.currentLine.empty())
            reachedStart = true;
    }
    if (!reachedStart)
        return PathInfo{};
    stations.push_back(startId);
    std::reverse(stations.begin(), stations.end());
    std::reverse(segmentLines.begin(), segmentLines.end());
    std::reverse(segmentTimes.begin(), segmentTimes.end());
    return finalizePath(stations, segmentLines, segmentTimes);
}

std::vector<PathInfo> Pathfinder::kShortestTimePaths(int startId, int endId, int k) const {
    std::vector<PathInfo> results;
    if (k <= 0)
        return results;

    const auto &adj = graph.getAdjacency();

    if (!isStationAvailable(startId) || !isStationAvailable(endId))
        return results;

    // Reverse Dijkstra from end: optimistic lower bound for pruning partial paths.
    std::unordered_map<int, std::vector<std::pair<int, int>>> reverseAdj;
    for (const auto &pair : adj) {
        int src = pair.first;
        if (!isStationAvailable(src))
            continue;
        for (const auto &edge : pair.second) {
            if (!isStationAvailable(edge.dest))
                continue;
            reverseAdj[edge.dest].push_back({src, edge.time});
        }
    }

    std::unordered_map<int, int> minRemain;
    struct MinNode {
        int stationId;
        int totalTime;
    };
    struct MinNodeCompare {
        bool operator()(const MinNode &a, const MinNode &b) const {
            return a.totalTime > b.totalTime;
        }
    };
    std::priority_queue<MinNode, std::vector<MinNode>, MinNodeCompare> minQueue;
    minRemain[endId] = 0;
    minQueue.push({endId, 0});
    while (!minQueue.empty()) {
        MinNode current = minQueue.top();
        minQueue.pop();
        auto bestIt = minRemain.find(current.stationId);
        if (bestIt == minRemain.end() || current.totalTime != bestIt->second)
            continue;
        auto revIt = reverseAdj.find(current.stationId);
        if (revIt == reverseAdj.end())
            continue;
        for (const auto &prev : revIt->second) {
            int prevStation = prev.first;
            int edgeTime = prev.second;
            int nextTime = current.totalTime + edgeTime;
            auto prevBest = minRemain.find(prevStation);
            if (prevBest == minRemain.end() || nextTime < prevBest->second) {
                minRemain[prevStation] = nextTime;
                minQueue.push({prevStation, nextTime});
            }
        }
    }

    if (minRemain.find(startId) == minRemain.end())
        return results;

    struct PathNode {
        int stationId;
        int totalTime;
        int depth;
        std::wstring currentLine;
        std::wstring edgeLine;
        int edgeTime;
        std::shared_ptr<PathNode> prev;
    };

    auto appearsInPath = [](const std::shared_ptr<PathNode> &node, int stationId) {
        for (auto p = node; p; p = p->prev) {
            if (p->stationId == stationId)
                return true;
        }
        return false;
    };

    auto buildPathInfo = [this](const std::shared_ptr<PathNode> &tail) {
        std::vector<int> stationsRev;
        std::vector<std::wstring> linesRev;
        std::vector<int> timesRev;
        for (auto p = tail; p; p = p->prev) {
            stationsRev.push_back(p->stationId);
            if (p->prev) {
                linesRev.push_back(p->edgeLine);
                timesRev.push_back(p->edgeTime);
            }
        }
        std::reverse(stationsRev.begin(), stationsRev.end());
        std::reverse(linesRev.begin(), linesRev.end());
        std::reverse(timesRev.begin(), timesRev.end());
        return finalizePath(stationsRev, linesRev, timesRev);
    };

    auto buildStationKey = [](const std::vector<int> &stations) {
        std::wstring key;
        key.reserve(stations.size() * 6);
        for (int id : stations)
            key += std::to_wstring(id) + L",";
        return key;
    };

    struct PathCompare {
        bool operator()(const std::shared_ptr<PathNode> &a, const std::shared_ptr<PathNode> &b) const {
            return a->totalTime > b->totalTime;
        }
    };

    std::priority_queue<std::shared_ptr<PathNode>, std::vector<std::shared_ptr<PathNode>>, PathCompare> queue;
    std::unordered_set<std::wstring> seen;
    int bestKnownWorst = std::numeric_limits<int>::max();
    queue.push(std::make_shared<PathNode>(PathNode{startId, 0, 1, L"", L"", 0, nullptr}));

    while (!queue.empty() && static_cast<int>(results.size()) < k) {
        auto node = queue.top();
        queue.pop();
        int last = node->stationId;

        auto remainIt = minRemain.find(last);
        if (remainIt == minRemain.end())
            continue;
        if (bestKnownWorst != std::numeric_limits<int>::max() && node->totalTime + remainIt->second > bestKnownWorst)
            continue;

        if (last == endId) {
            PathInfo info = buildPathInfo(node);
            std::wstring key = buildStationKey(info.stations);
            if (!seen.count(key)) {
                seen.insert(key);
                results.push_back(info);
                if (static_cast<int>(results.size()) == k)
                    bestKnownWorst = results.back().totalTime;
            }
            continue;
        }

        if (node->depth > static_cast<int>(adj.size()))
            continue;

        auto it = adj.find(last);
        if (it == adj.end())
            continue;

        for (const auto &edge : it->second) {
            if (!isStationAvailable(edge.dest))
                continue;
            if (appearsInPath(node, edge.dest))
                continue;

            int nextTime = node->totalTime + edge.time;
            auto nextRemainIt = minRemain.find(edge.dest);
            if (nextRemainIt == minRemain.end())
                continue;
            if (bestKnownWorst != std::numeric_limits<int>::max() && nextTime + nextRemainIt->second > bestKnownWorst)
                continue;

            std::wstring nextLine = edge.line;
            if (edge.line == L"换乘")
                nextLine = node->currentLine;

            queue.push(std::make_shared<PathNode>(PathNode{edge.dest,
                                                            nextTime,
                                                            node->depth + 1,
                                                            std::move(nextLine),
                                                            edge.line,
                                                            edge.time,
                                                            node}));
        }
    }
    return results;
}

PathInfo Pathfinder::minTransferPath(int startId, int endId) const {
    const auto &adj = graph.getAdjacency();
    std::unordered_map<State, int, StateHash> bestTransfers;
    std::unordered_map<State, int, StateHash> bestTimes;
    std::unordered_map<State, PrevStep, StateHash> predecessor;
    std::priority_queue<DijkstraNode, std::vector<DijkstraNode>, TransferCompare> pq;

    State startState{startId, L""};
    bestTransfers[startState] = 0;
    bestTimes[startState] = 0;
    pq.push({startState, 0, 0});

    bool found = false;
    State bestEndState;
    int bestEndTransfers = std::numeric_limits<int>::max();
    int bestEndTime = std::numeric_limits<int>::max();

    while (!pq.empty()) {
        auto node = pq.top();
        pq.pop();
        int stationId = node.state.stationId;
        if (!isStationAvailable(stationId))
            continue;
        if (stationId == endId) {
            if (node.transferCount < bestEndTransfers || (node.transferCount == bestEndTransfers && node.totalTime < bestEndTime)) {
                found = true;
                bestEndState = node.state;
                bestEndTransfers = node.transferCount;
                bestEndTime = node.totalTime;
            }
        }
        auto it = adj.find(stationId);
        if (it == adj.end())
            continue;
        for (const auto &edge : it->second) {
            if (!isStationAvailable(edge.dest))
                continue;
            State nextState{edge.dest, edge.line};
            int nextTransfers = node.transferCount;
                if (!node.state.currentLine.empty() && edge.line != L"换乘" && transferLineKey(edge.line) != transferLineKey(node.state.currentLine))
                nextTransfers++;
            if (edge.line == L"换乘")
                nextState.currentLine = node.state.currentLine;
            int nextTime = node.totalTime + edge.time;
            bool better = false;
            if (!bestTransfers.count(nextState) || nextTransfers < bestTransfers[nextState])
                better = true;
            else if (nextTransfers == bestTransfers[nextState] && nextTime < bestTimes[nextState])
                better = true;
            if (better) {
                bestTransfers[nextState] = nextTransfers;
                bestTimes[nextState] = nextTime;
                predecessor[nextState] = PrevStep{node.state, edge.line, edge.time};
                pq.push({nextState, nextTime, nextTransfers});
            }
        }
    }

    if (!found)
        return PathInfo{};

    std::vector<int> stations;
    std::vector<std::wstring> segmentLines;
    std::vector<int> segmentTimes;
    State current = bestEndState;
    bool reachedStart = (startId == endId);
    while (!(current.stationId == startId && current.currentLine.empty())) {
        stations.push_back(current.stationId);
        auto it = predecessor.find(current);
        if (it == predecessor.end()) {
            reachedStart = false;
            break;
        }
        segmentLines.push_back(it->second.edgeLine);
        segmentTimes.push_back(it->second.edgeTime);
        current = it->second.prevState;
        if (current.stationId == startId && current.currentLine.empty())
            reachedStart = true;
    }
    if (!reachedStart)
        return PathInfo{};
    stations.push_back(startId);
    std::reverse(stations.begin(), stations.end());
    std::reverse(segmentLines.begin(), segmentLines.end());
    std::reverse(segmentTimes.begin(), segmentTimes.end());
    return finalizePath(stations, segmentLines, segmentTimes);
}

std::vector<PathInfo> Pathfinder::kMinTransferPaths(int startId, int endId, int k) const {
    std::vector<PathInfo> results;
    if (k <= 0)
        return results;

    const auto &adj = graph.getAdjacency();
    if (!isStationAvailable(startId) || !isStationAvailable(endId))
        return results;

    // Reverse Dijkstra for optimistic remaining time bound.
    std::unordered_map<int, std::vector<std::pair<int, int>>> reverseAdj;
    for (const auto &pair : adj) {
        int src = pair.first;
        if (!isStationAvailable(src))
            continue;
        for (const auto &edge : pair.second) {
            if (!isStationAvailable(edge.dest))
                continue;
            reverseAdj[edge.dest].push_back({src, edge.time});
        }
    }

    std::unordered_map<int, int> minRemain;
    struct MinNode {
        int stationId;
        int totalTime;
    };
    struct MinNodeCompare {
        bool operator()(const MinNode &a, const MinNode &b) const {
            return a.totalTime > b.totalTime;
        }
    };
    std::priority_queue<MinNode, std::vector<MinNode>, MinNodeCompare> minQueue;
    minRemain[endId] = 0;
    minQueue.push({endId, 0});
    while (!minQueue.empty()) {
        MinNode current = minQueue.top();
        minQueue.pop();
        auto bestIt = minRemain.find(current.stationId);
        if (bestIt == minRemain.end() || current.totalTime != bestIt->second)
            continue;
        auto revIt = reverseAdj.find(current.stationId);
        if (revIt == reverseAdj.end())
            continue;
        for (const auto &prev : revIt->second) {
            int prevStation = prev.first;
            int edgeTime = prev.second;
            int nextTime = current.totalTime + edgeTime;
            auto prevBest = minRemain.find(prevStation);
            if (prevBest == minRemain.end() || nextTime < prevBest->second) {
                minRemain[prevStation] = nextTime;
                minQueue.push({prevStation, nextTime});
            }
        }
    }

    if (minRemain.find(startId) == minRemain.end())
        return results;

    struct PathNode {
        int stationId;
        int transferCount;
        int totalTime;
        int depth;
        std::wstring currentLine;
        std::wstring edgeLine;
        int edgeTime;
        std::shared_ptr<PathNode> prev;
    };

    auto appearsInPath = [](const std::shared_ptr<PathNode> &node, int stationId) {
        for (auto p = node; p; p = p->prev) {
            if (p->stationId == stationId)
                return true;
        }
        return false;
    };

    auto buildPathInfo = [this](const std::shared_ptr<PathNode> &tail) {
        std::vector<int> stationsRev;
        std::vector<std::wstring> linesRev;
        std::vector<int> timesRev;
        for (auto p = tail; p; p = p->prev) {
            stationsRev.push_back(p->stationId);
            if (p->prev) {
                linesRev.push_back(p->edgeLine);
                timesRev.push_back(p->edgeTime);
            }
        }
        std::reverse(stationsRev.begin(), stationsRev.end());
        std::reverse(linesRev.begin(), linesRev.end());
        std::reverse(timesRev.begin(), timesRev.end());
        return finalizePath(stationsRev, linesRev, timesRev);
    };

    auto buildStationKey = [](const std::vector<int> &stations) {
        std::wstring key;
        key.reserve(stations.size() * 6);
        for (int id : stations)
            key += std::to_wstring(id) + L",";
        return key;
    };

    struct Compare {
        bool operator()(const std::shared_ptr<PathNode> &a, const std::shared_ptr<PathNode> &b) const {
            if (a->transferCount != b->transferCount)
                return a->transferCount > b->transferCount;
            return a->totalTime > b->totalTime;
        }
    };

    std::priority_queue<std::shared_ptr<PathNode>, std::vector<std::shared_ptr<PathNode>>, Compare> queue;
    std::unordered_set<std::wstring> seen;
    int bestKnownWorstTransfers = std::numeric_limits<int>::max();
    int bestKnownWorstTime = std::numeric_limits<int>::max();
    queue.push(std::make_shared<PathNode>(PathNode{startId, 0, 0, 1, L"", L"", 0, nullptr}));

    while (!queue.empty() && static_cast<int>(results.size()) < k) {
        auto state = queue.top();
        queue.pop();

        int last = state->stationId;

        if (bestKnownWorstTransfers != std::numeric_limits<int>::max()) {
            if (state->transferCount > bestKnownWorstTransfers)
                continue;
            auto remainIt = minRemain.find(last);
            if (remainIt == minRemain.end())
                continue;
            if (state->transferCount == bestKnownWorstTransfers && state->totalTime + remainIt->second > bestKnownWorstTime)
                continue;
        }

        if (last == endId) {
            PathInfo info = buildPathInfo(state);
            std::wstring key = buildStationKey(info.stations);
            if (!seen.count(key)) {
                seen.insert(key);
                results.push_back(info);
                if (static_cast<int>(results.size()) == k) {
                    bestKnownWorstTransfers = info.transferCount;
                    bestKnownWorstTime = info.totalTime;
                }
            }
            continue;
        }

        if (state->depth > static_cast<int>(adj.size()))
            continue;

        auto it = adj.find(last);
        if (it == adj.end())
            continue;

        for (const auto &edge : it->second) {
            if (!isStationAvailable(edge.dest))
                continue;
            if (appearsInPath(state, edge.dest))
                continue;

            int nextTransfers = state->transferCount;
            if (!state->currentLine.empty() && edge.line != L"换乘" && transferLineKey(edge.line) != transferLineKey(state->currentLine))
                nextTransfers++;

            auto nextRemainIt = minRemain.find(edge.dest);
            if (nextRemainIt == minRemain.end())
                continue;

            int nextTotalTime = state->totalTime + edge.time;
            if (bestKnownWorstTransfers != std::numeric_limits<int>::max()) {
                if (nextTransfers > bestKnownWorstTransfers)
                    continue;
                if (nextTransfers == bestKnownWorstTransfers && nextTotalTime + nextRemainIt->second > bestKnownWorstTime)
                    continue;
            }

            std::wstring nextLine = edge.line;
            if (edge.line == L"换乘")
                nextLine = state->currentLine;

            queue.push(std::make_shared<PathNode>(PathNode{edge.dest,
                                                            nextTransfers,
                                                            nextTotalTime,
                                                            state->depth + 1,
                                                            std::move(nextLine),
                                                            edge.line,
                                                            edge.time,
                                                            state}));
        }
    }

    return results;
}
