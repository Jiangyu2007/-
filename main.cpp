#include "graph.h"
#include "menu.h"
#include "pathfinder.h"
#include "station.h"
#include "utils.h"
#include <filesystem>
#include <iostream>
#include <exception>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

int main() {
    try {
#ifdef _WIN32
        _setmode(_fileno(stdout), _O_U16TEXT);
        _setmode(_fileno(stdin), _O_U16TEXT);
#endif
        std::locale::global(std::locale(""));
        std::wcout << L"铁路规划系统 版本 2026.06.29.01\n";
        std::wcout << L"程序启动，准备加载数据...\n";
        std::wcout.flush();

        StationManager stationManager;
        Graph graph;

        const auto stationCsv = std::filesystem::u8path("data/Station.csv");
        const auto initialCsv = std::filesystem::u8path("data/Station_init.CSV");
        const auto edgeCsv = std::filesystem::u8path("data/Edge.csv");

        std::wcout << L"加载 Station.csv...\n";
        std::wcout.flush();
        if (!stationManager.loadStations(stationCsv)) {
            std::wcerr << L"无法加载站点数据：" << stationCsv.c_str() << L"\n";
            return 1;
        }

        std::wcout << L"加载 Station_init.CSV...\n";
        std::wcout.flush();
        if (!stationManager.loadInitialStations(initialCsv)) {
            std::wcerr << L"无法加载初始站点状态数据：" << initialCsv.c_str() << L"\n";
        }

        std::wcout << L"加载 Edge.csv...\n";
        std::wcout.flush();
        if (!graph.loadEdges(edgeCsv)) {
            std::wcerr << L"无法加载线路数据：" << edgeCsv.c_str() << L"\n";
            return 1;
        }
        if (!graph.addTransferEdges(stationManager, 5, nullptr)) {
            std::wcerr << L"无法构建换乘边。\n";
            return 1;
        }

        std::wcout << L"数据加载完成，进入菜单。\n";
        std::wcout.flush();

        Pathfinder pathfinder(graph, stationManager);
        Menu menu(stationManager, graph, pathfinder);
        menu.run();
        return 0;
    } catch (const std::exception &ex) {
        std::cerr << "Exception: " << ex.what() << "\n";
        return 1;
    } catch (...) {
        std::cerr << "Unknown exception\n";
        return 1;
    }
}
