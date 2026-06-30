#include "menu.h"
#include <algorithm>
#include <iostream>
#include <limits>
#include <set>
#include <unordered_map>
#include <unordered_set>

static void printDivider(wchar_t ch = L'=') {
    std::wcout << std::wstring(56, ch) << L"\n";
}

static void printPanelTitle(const std::wstring &title) {
    std::wcout << L"\n";
    printDivider(L'=');
    std::wcout << L"  " << title << L"\n";
    printDivider(L'=');
}

static void printSectionTitle(const std::wstring &title) {
    std::wcout << L"\n";
    printDivider(L'-');
    std::wcout << L"  " << title << L"\n";
    printDivider(L'-');
}

static void printMenuItem(int index, const std::wstring &text) {
    std::wcout << L"  [" << index << L"] " << text << L"\n";
}

Menu::Menu(StationManager &stationManager, Graph &graph, Pathfinder &pathfinder)
    : stationManager(stationManager), graph(graph), pathfinder(pathfinder) {}

void Menu::run() {
    while (true) {
        showMainMenu();
        int choice;
        std::wcin >> choice;
        std::wcin.ignore(std::numeric_limits<std::streamsize>::max(), L'\n');
        switch (choice) {
        case 1:
            handlePathQueries();
            std::wcout << L"\n";
            break;
        case 2:
            handleStationQuery();
            std::wcout << L"\n";
            break;
        case 3:
            handleLineQuery();
            std::wcout << L"\n";
            break;
        case 4:
            handleStatusManagement();
            std::wcout << L"\n";
            break;
        case 0:
            std::wcout << L"退出系统。\n";
            return;
        default:
            std::wcout << L"无效选择，请重新输入。\n";
            break;
        }
    }
}

void Menu::showMainMenu() {
    printPanelTitle(L"地铁规划系统主菜单  |  版本 2026.06.29.01");
    printMenuItem(1, L"路径规划");
    printMenuItem(2, L"站点查询");
    printMenuItem(3, L"线路查询");
    printMenuItem(4, L"站点状态管理");
    printMenuItem(0, L"退出系统");
    printDivider(L'-');
    std::wcout << L"请输入菜单编号：";
}

int Menu::inputStationId(const std::wstring &prompt) const {
    std::wcout << prompt;
    int id;
    std::wcin >> id;
    std::wcin.ignore(std::numeric_limits<std::streamsize>::max(), L'\n');
    return id;
}

std::wstring Menu::inputLineName(const std::wstring &prompt) const {
    std::wcout << prompt;
    std::wstring line;
    std::getline(std::wcin, line);
    return line;
}

std::wstring Menu::inputString(const std::wstring &prompt) const {
    std::wcout << prompt;
    std::wstring text;
    std::getline(std::wcin, text);
    return text;
}

int Menu::selectStationByFuzzy(const std::wstring &prompt) const {
    std::wstring keyword = inputString(prompt);
    auto candidates = stationManager.fuzzySearch(keyword);
    if (candidates.empty()) {
        std::wcout << L"未找到匹配站点，请重试。\n";
        return -1;
    }

    std::sort(candidates.begin(), candidates.end(), [](const Station &a, const Station &b) {
        if (a.name != b.name)
            return a.name < b.name;
        if (a.line != b.line)
            return a.line < b.line;
        return a.id < b.id;
    });

    std::wcout << L"匹配到以下站点：\n";
    for (size_t i = 0; i < candidates.size(); ++i) {
        const auto &s = candidates[i];
        std::wcout << (i + 1) << L". " << s.name << L" (ID: " << s.id << L", 线路: " << s.line << L", 状态: "
                   << (s.open ? L"开放" : L"关闭") << L")\n";
    }

    std::wcout << L"请输入候选编号(输入 0 取消)：";
    int choice = 0;
    std::wcin >> choice;
    std::wcin.ignore(std::numeric_limits<std::streamsize>::max(), L'\n');
    if (choice <= 0 || choice > static_cast<int>(candidates.size())) {
        std::wcout << L"已取消或输入无效。\n";
        return -1;
    }
    return candidates[choice - 1].id;
}

void Menu::handlePathQueries() {
    printPanelTitle(L"路径规划");
    printMenuItem(1, L"单条最短时间路径");
    printMenuItem(2, L"三条最短时间路径");
    printMenuItem(3, L"单条最少换乘路径");
    printMenuItem(4, L"三条最少换乘路径");
    printMenuItem(5, L"返回上级菜单");
    printDivider(L'-');
    std::wcout << L"请选择路径策略：";
    int choice;
    std::wcin >> choice;
    std::wcin.ignore(std::numeric_limits<std::streamsize>::max(), L'\n');
    if (choice == 5)
        return;

    int startId = selectStationByFuzzy(L"请输入起点站名称或前缀：");
    if (startId == -1)
        return;
    int endId = selectStationByFuzzy(L"请输入终点站名称或前缀：");
    if (endId == -1)
        return;

    switch (choice) {
    case 1: {
        auto path = pathfinder.shortestPath(startId, endId);
        displayPathInfo(path);
        break;
    }
    case 2: {
        auto paths = pathfinder.kShortestTimePaths(startId, endId, 3);
        for (size_t i = 0; i < paths.size(); ++i) {
            std::wcout << L"\n第 " << (i + 1) << L" 条路径：\n";
            displayPathInfo(paths[i]);
        }
        break;
    }
    case 3: {
        auto path = pathfinder.minTransferPath(startId, endId);
        displayPathInfo(path);
        break;
    }
    case 4: {
        auto paths = pathfinder.kMinTransferPaths(startId, endId, 3);
        for (size_t i = 0; i < paths.size(); ++i) {
            std::wcout << L"\n第 " << (i + 1) << L" 条路径：\n";
            displayPathInfo(paths[i]);
        }
        break;
    }
    default:
        std::wcout << L"无效选择。\n";
        break;
    }
}

void Menu::handleStationQuery() {
    printPanelTitle(L"站点查询");
    std::wstring keyword = inputString(L"请输入站点名称或前缀：");
    auto stations = stationManager.fuzzySearch(keyword);
    if (stations.empty()) {
        std::wcout << L"未找到匹配的站点。\n";
        return;
    }
    printSectionTitle(L"匹配站点");
    for (const auto &station : stations) {
        auto lines = stationManager.getLinesForStationName(station.name);
        std::wcout << station.id << L" - " << station.name << L" (" << station.line << L") - "
                  << (station.open ? L"开放" : L"关闭");
        if (lines.size() > 1) {
            std::wcout << L" - 换乘站 [";
            for (size_t i = 0; i < lines.size(); ++i) {
                std::wcout << lines[i];
                if (i + 1 < lines.size())
                    std::wcout << L"/";
            }
            std::wcout << L"]";
        }
        std::wcout << L"\n";
    }
    std::wcout << L"\n";
}

static std::vector<int> reorderStartingAt(const std::vector<int> &stationIds, int startId) {
    std::vector<int> ordered = stationIds;
    auto it = std::find(ordered.begin(), ordered.end(), startId);
    if (it == ordered.end())
        return ordered;
    std::rotate(ordered.begin(), it, ordered.end());
    return ordered;
}

static std::wstring resolveStartStationAlias(const std::wstring &stationName) {
    if (stationName == L"沈社公路")
        return L"沈杜公路";
    return stationName;
}

static const std::unordered_map<std::wstring, std::wstring> &preferredLineStarts() {
    static const std::unordered_map<std::wstring, std::wstring> starts = {
        {L"1号线", L"莘庄"},
        {L"2号线", L"蟠祥路·国家会计学院"},
        {L"3号线", L"上海南站"},
        {L"4号线", L"上海体育馆"},
        {L"5号线", L"莘庄"},
        {L"6号线", L"东方体育中心"},
        {L"7号线", L"美兰湖"},
        {L"8号线", L"沈社公路"},
        {L"9号线", L"上海松江站"},
        {L"10号线", L"航中路"},
        {L"11号线", L"花桥"},
        {L"12号线", L"七莘路"},
        {L"13号线", L"金运路"},
        {L"14号线", L"封浜"},
        {L"15号线", L"紫竹高新区"},
        {L"16号线", L"龙阳路"},
        {L"17号线", L"虹桥火车站"},
        {L"18号线", L"航头"},
        {L"浦江线", L"沈社公路"},
        {L"市域机场线", L"虹桥2号航站楼"},
    };
    return starts;
}

static const std::vector<std::wstring> &preferredLineOrder() {
    static const std::vector<std::wstring> order = {
        L"1号线", L"2号线", L"3号线", L"4号线", L"5号线", L"6号线", L"7号线", L"8号线", L"9号线",
        L"10号线", L"11号线", L"12号线", L"13号线", L"14号线", L"15号线", L"16号线", L"17号线", L"18号线",
        L"浦江线", L"市域机场线",
    };
    return order;
}

static size_t lineOrderRank(const std::wstring &lineName) {
    const auto &order = preferredLineOrder();
    auto it = std::find(order.begin(), order.end(), lineName);
    if (it == order.end())
        return order.size();
    return static_cast<size_t>(std::distance(order.begin(), it));
}

static std::wstring formatStationWithTransferLines(const Station &station, const StationManager &stationManager, const std::wstring &currentLine) {
    std::wstring text = std::to_wstring(station.id) + L" - " + station.name;
    auto lines = stationManager.getLinesForStationName(station.name);
    std::vector<std::wstring> transferLines;
    for (const auto &line : lines) {
        if (line.empty() || line == currentLine)
            continue;
        transferLines.push_back(line);
    }
    if (transferLines.empty())
        return text;

    std::sort(transferLines.begin(), transferLines.end(), [](const std::wstring &a, const std::wstring &b) {
        size_t rankA = lineOrderRank(a);
        size_t rankB = lineOrderRank(b);
        if (rankA != rankB)
            return rankA < rankB;
        return a < b;
    });

    text += L" (可换乘: ";
    for (size_t i = 0; i < transferLines.size(); ++i) {
        text += transferLines[i];
        if (i + 1 < transferLines.size())
            text += L"/";
    }
    text += L")";
    return text;
}

static void displayLineRoute(const std::vector<int> &stationIds, const StationManager &stationManager, const std::wstring &lineName, bool isLoop) {
    if (stationIds.empty()) {
        std::wcout << L"无站点数据。\n";
        return;
    }
    auto firstStation = stationManager.getStation(stationIds.front());
    auto lastStation = stationManager.getStation(stationIds.back());
    printSectionTitle(L"线路详情");
    std::wcout << L"线路：" << lineName << L"\n";
    std::wcout << L"起点：" << firstStation.name << L"    终点：" << lastStation.name;
    if (isLoop)
        std::wcout << L" (环线)";
    std::wcout << L"\n";
    printDivider(L'.');
    std::wcout << L"路线：\n";
    for (size_t i = 0; i < stationIds.size(); ++i) {
        auto station = stationManager.getStation(stationIds[i]);
        std::wcout << formatStationWithTransferLines(station, stationManager, lineName);
        if (i + 1 < stationIds.size())
            std::wcout << L" -> ";
    }
    if (isLoop && !stationIds.empty()) {
        std::wcout << L" -> " << formatStationWithTransferLines(firstStation, stationManager, lineName);
    }
    std::wcout << L"\n";
}

void Menu::handleLineQuery() {
    printPanelTitle(L"线路查询");
    std::vector<std::wstring> lines = stationManager.getAllLines();
    lines.erase(std::remove_if(lines.begin(), lines.end(), [](const std::wstring &line) {
                    return line.empty() || line == L"换乘";
                }),
                lines.end());
    for (const auto &line : graph.getLineNames()) {
        if (line.empty() || line == L"换乘")
            continue;
        if (std::find(lines.begin(), lines.end(), line) == lines.end())
            lines.push_back(line);
    }
    std::sort(lines.begin(), lines.end(), [](const std::wstring &a, const std::wstring &b) {
        size_t rankA = lineOrderRank(a);
        size_t rankB = lineOrderRank(b);
        if (rankA != rankB)
            return rankA < rankB;
        return a < b;
    });
    if (lines.empty()) {
        std::wcout << L"当前没有线路数据。\n";
        return;
    }
    std::wcout << L"共识别线路：" << lines.size() << L" 条\n";
    printDivider(L'-');
    std::wcout << L"线路列表：\n";
    for (size_t i = 0; i < lines.size(); ++i) {
        std::wcout << L"  [" << (i + 1) << L"] " << lines[i] << L"\n";
    }
    printDivider(L'-');
    int choice = inputStationId(L"请输入线路编号：");
    if (choice < 1 || choice > static_cast<int>(lines.size())) {
        std::wcout << L"无效编号。\n";
        return;
    }
    std::wstring selectedLine = lines[choice - 1];
    auto stationIds = graph.getStationsOnLine(selectedLine);
    bool isLoop = (selectedLine == L"4号线");
    if (stationIds.empty()) {
        auto stations = stationManager.getStationsByLine(selectedLine);
        if (stations.empty()) {
            std::wcout << L"未找到该线路的站点。\n";
            return;
        }
        std::wcout << L"线路 " << selectedLine << L" 的站点：\n";
        for (const auto &station : stations) {
            std::wcout << station.id << L" - " << station.name << L" (" << (station.open ? L"开放" : L"关闭") << L")\n";
        }
        std::wcout << L"\n";
        return;
    }
    std::wstring preferredStartName;
    if (isLoop && selectedLine == L"4号线") {
        preferredStartName = L"上海体育馆";
    } else {
        const auto &starts = preferredLineStarts();
        auto startIt = starts.find(selectedLine);
        if (startIt != starts.end())
            preferredStartName = startIt->second;
    }
    if (!preferredStartName.empty()) {
        int startId = stationManager.getStationIdByNameOnLine(selectedLine, preferredStartName);
        if (startId == -1) {
            std::wstring alias = resolveStartStationAlias(preferredStartName);
            startId = stationManager.getStationIdByNameOnLine(selectedLine, alias);
        }
        if (startId != -1)
            stationIds = reorderStartingAt(stationIds, startId);
    }
    std::wcout << L"线路 " << selectedLine << L" 的站点：\n";
    displayLineRoute(stationIds, stationManager, selectedLine, isLoop);
    std::wcout << L"\n";
}

void Menu::handleStatusManagement() {
    printPanelTitle(L"站点状态管理");
    printMenuItem(1, L"批量更新站点状态");
    printMenuItem(2, L"手动设置站点状态");
    printMenuItem(3, L"恢复初始状态");
    printMenuItem(4, L"显示当前关闭站点");
    printMenuItem(5, L"受关闭站点影响站点分析");
    printMenuItem(6, L"返回上级菜单");
    printDivider(L'-');
    std::wcout << L"请选择状态管理操作：";
    int choice;
    std::wcin >> choice;
    std::wcin.ignore(std::numeric_limits<std::streamsize>::max(), L'\n');
    if (choice == 6)
        return;
    switch (choice) {
    case 1: {
        std::wstring filePath = inputString(L"请输入批量更新 CSV 文件路径：");
        StatusUpdateReport report = stationManager.updateStatusFromCsv(filePath);
        if (!report.success) {
            std::wcout << L"批量更新失败。请检查文件路径。\n";
        } else {
            std::wcout << L"批量更新完成。总行数: " << report.totalRows
                       << L"，成功更新: " << report.updatedRows
                       << L"，站点不存在: " << report.missingStationRows
                       << L"，格式错误: " << report.invalidRows << L"。\n";
        }
        break;
    }
    case 2: {
        int id = inputStationId(L"请输入站点 ID：");
        std::wcout << L"输入 1 开启，0 关闭：";
        int status;
        std::wcin >> status;
        std::wcin.ignore(std::numeric_limits<std::streamsize>::max(), L'\n');
        if (stationManager.setStationStatus(id, status == 1))
            std::wcout << L"站点状态更新成功。\n";
        else
            std::wcout << L"站点 ID 不存在。\n";
        break;
    }
    case 3:
        if (stationManager.resetToInitialState())
            std::wcout << L"已恢复初始状态。\n";
        else
            std::wcout << L"恢复失败。请先加载初始数据。\n";
        break;
    case 4: {
        auto closed = stationManager.getClosedStations();
        if (closed.empty()) {
            std::wcout << L"当前没有关闭站点。\n";
        } else {
            std::wcout << L"关闭站点名单：\n";
            for (const auto &station : closed) {
                std::wcout << station.id << L" - " << station.name << L" (" << station.line << L")\n";
            }
        }
        break;
    }
    case 5:
        analyzeClosureImpact();
        break;
    default:
        std::wcout << L"无效选择。\n";
        break;
    }
}

void Menu::analyzeClosureImpact() {
    printPanelTitle(L"受关闭站点影响站点分析");
    int stationId = selectStationByFuzzy(L"请输入要分析的站点名称或前缀：");
    if (stationId == -1)
        return;

    Station target = stationManager.getStation(stationId);
    if (target.id == 0) {
        std::wcout << L"未找到该站点。\n";
        return;
    }

    std::set<std::wstring> affectedLines;
    if (!target.line.empty())
        affectedLines.insert(target.line);

    auto sameNameLines = stationManager.getLinesForStationName(target.name);
    for (const auto &line : sameNameLines) {
        if (!line.empty())
            affectedLines.insert(line);
    }

    std::vector<std::pair<int, std::wstring>> directlyAffected;
    std::unordered_set<int> seen;
    auto adjIt = graph.getAdjacency().find(stationId);
    if (adjIt != graph.getAdjacency().end()) {
        for (const auto &edge : adjIt->second) {
            if (edge.line == L"换乘")
                continue;
            if (seen.insert(edge.dest).second)
                directlyAffected.push_back({edge.dest, edge.line});
            if (!edge.line.empty())
                affectedLines.insert(edge.line);
        }

        if (directlyAffected.empty()) {
            for (const auto &edge : adjIt->second) {
                if (seen.insert(edge.dest).second)
                    directlyAffected.push_back({edge.dest, edge.line});
            }
        }
    }

    std::sort(directlyAffected.begin(), directlyAffected.end(), [](const auto &a, const auto &b) {
        return a.first < b.first;
    });

    std::wstring impactLevel;
    std::wstring impactReason;
    if (sameNameLines.size() >= 2 || affectedLines.size() >= 2 || directlyAffected.size() >= 3) {
        impactLevel = L"高";
        impactReason = L"涉及多线路或影响相邻站点较多。";
    } else if (directlyAffected.size() == 2) {
        impactLevel = L"中";
        impactReason = L"主要影响同线路双向相邻站点。";
    } else {
        impactLevel = L"低";
        impactReason = L"影响范围局限于单侧或末端连接。";
    }

    std::wcout << L"分析站点：" << target.id << L" - " << target.name << L" (" << target.line << L")\n";
    std::wcout << L"假设状态：关闭\n";

    std::wcout << L"受影响线路：";
    if (affectedLines.empty()) {
        std::wcout << L"无\n";
    } else {
        bool first = true;
        for (const auto &line : affectedLines) {
            if (!first)
                std::wcout << L" / ";
            std::wcout << line;
            first = false;
        }
        std::wcout << L"\n";
    }

    std::wcout << L"直接影响站点（相邻站点）：\n";
    if (directlyAffected.empty()) {
        std::wcout << L"- 无相邻站点记录\n";
    } else {
        for (const auto &item : directlyAffected) {
            Station s = stationManager.getStation(item.first);
            if (s.id == 0) {
                std::wcout << L"- " << item.first << L" (线路: " << item.second << L")\n";
            } else {
                std::wcout << L"- " << s.id << L" - " << s.name << L" (" << s.line << L")";
                if (!item.second.empty())
                    std::wcout << L" [连接线路: " << item.second << L"]";
                std::wcout << L"\n";
            }
        }
    }

    std::wcout << L"影响等级：" << impactLevel << L"\n";
    std::wcout << L"判定依据：" << impactReason << L"\n";
    std::wcout << L"\n";
}

void Menu::displayPathInfo(const PathInfo &path) const {
    if (path.stations.empty()) {
        std::wcout << L"未找到可用路径。\n\n";
        return;
    }

    printSectionTitle(L"路径结果");

    std::vector<std::wstring> transferNotes;
    std::wstring currentLine;
    for (size_t i = 0; i < path.lineNames.size(); ++i) {
        const std::wstring &segmentLine = path.lineNames[i];
        if (segmentLine.empty())
            continue;

        if (segmentLine.find(L"换乘") != std::wstring::npos) {
            std::wstring nextLine;
            for (size_t j = i + 1; j < path.lineNames.size(); ++j) {
                if (!path.lineNames[j].empty() && path.lineNames[j].find(L"换乘") == std::wstring::npos) {
                    nextLine = path.lineNames[j];
                    break;
                }
            }

            Station transferStation = stationManager.getStation(path.stations[i + 1]);
            std::wstring transferName = transferStation.id == 0 ? std::to_wstring(path.stations[i + 1]) : transferStation.name;
            if (!currentLine.empty() && !nextLine.empty())
                transferNotes.push_back(L"在 " + transferName + L" 从 " + currentLine + L" 换乘至 " + nextLine);
            else if (!nextLine.empty())
                transferNotes.push_back(L"在 " + transferName + L" 换乘至 " + nextLine);
            else
                transferNotes.push_back(L"在 " + transferName + L" 换乘");
            continue;
        }

        currentLine = segmentLine;
    }

    std::wcout << L"总时间   : " << path.totalTime << L" 分钟\n";
    std::wcout << L"换乘次数 : " << path.transferCount << L"\n";
    if (!path.lineNames.empty()) {
        std::wstring startLine;
        for (const auto &lineName : path.lineNames) {
            if (!lineName.empty() && lineName.find(L"换乘") == std::wstring::npos) {
                startLine = lineName;
                break;
            }
        }
        if (!startLine.empty())
            std::wcout << L"起始乘坐 : " << startLine << L"\n";
    }
    if (!transferNotes.empty()) {
        printDivider(L'.');
        std::wcout << L"换乘说明：\n";
        for (const auto &note : transferNotes)
            std::wcout << L"- " << note << L"\n";
    }
    printDivider(L'.');
    std::wcout << L"站点路径：\n";
    bool lineStarted = false;
    for (size_t i = 0; i < path.stations.size(); ++i) {
        if (!lineStarted) {
            std::wcout << L"  ";
            lineStarted = true;
        }
        auto station = stationManager.getStation(path.stations[i]);
        if (station.id == 0)
            std::wcout << path.stations[i] << L" - 未知站点";
        else
            std::wcout << station.id << L" - " << station.name;
        if (i + 1 < path.stations.size()) {
            std::wstring lineName = (i < path.lineNames.size() ? path.lineNames[i] : L"");
            if (lineName == L"换乘") {
                std::wcout << L" => 换乘\n";
                lineStarted = false;
            }
            else if (!lineName.empty())
                std::wcout << L" --[" << lineName << L"]-> ";
            else
                std::wcout << L" -> ";
        }
    }
    std::wcout << L"\n\n";
}
