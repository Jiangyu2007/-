/**
 * Data Layer — loads metro data from CSV files and exposes query/update APIs.
 */
const DataLayer = (() => {
    const STATUS_STORAGE_KEY = 'sh-metro-station-status-overrides-v1';
    const LINE_COLORS = {
        '1号线': '#e60012', '2号线': '#68be5a', '3号线': '#f5d23d',
        '4号线': '#893487', '5号线': '#94489a', '6号线': '#d5007f',
        '7号线': '#f096c8', '8号线': '#007ac1', '9号线': '#b0b0b0',
        '10号线': '#a7d475', '11号线': '#6a1b6d', '12号线': '#a6d95b',
        '13号线': '#f0b052', '14号线': '#a3844c', '15号线': '#c2a985',
        '16号线': '#0a9b91', '17号线': '#f2938c', '18号线': '#b7d05f',
        '浦江线': '#c04a9b', '市域机场线': '#0096a6'
    };

    const PREFERRED_LINE_ORDER = [
        '1号线', '2号线', '3号线', '4号线', '5号线', '6号线', '7号线', '8号线', '9号线',
        '10号线', '11号线', '12号线', '13号线', '14号线', '15号线', '16号线', '17号线', '18号线',
        '浦江线', '市域机场线'
    ];

    const STATION_ALIASES = {
        '沈社公路': '沈杜公路'
    };

    const state = {
        stations: [],
        stationMap: {},
        adjacency: {},
        initialStationStates: new Map(),
        transferTimes: new Map(),
        lineStations: {},
        loaded: false,
        sourceSummary: {
            stationFile: './data/Station.csv',
            initialFile: './data/Station_init.CSV',
            edgeFile: './data/Edge.csv',
            transferFile: './data/TransferTime.csv'
        },
        sourceCandidates: {
            stationFile: ['./data/Station.csv', '../data/Station.csv'],
            initialFile: ['./data/Station_init.CSV', '../data/Station_init.CSV'],
            edgeFile: ['./data/Edge.csv', '../data/Edge.csv'],
            transferFile: ['./data/TransferTime.csv', '../data/TransferTime.csv']
        }
    };

    function trim(value) {
        return String(value ?? '').replace(/^\uFEFF/, '').trim();
    }

    function normalizeStationName(name) {
        const trimmed = trim(name);
        return STATION_ALIASES[trimmed] || trimmed;
    }

    function normalizeLineName(line) {
        const trimmed = trim(line);
        const pos = trimmed.indexOf(' ');
        if (pos !== -1) {
            const base = trimmed.slice(0, pos);
            const suffix = trimmed.slice(pos + 1);
            if (suffix === '内圈' || suffix === '外圈') return base;
        }
        return trimmed;
    }

    function transferLineKey(line) {
        return normalizeLineName(line);
    }

    function lineOrderRank(lineName) {
        const idx = PREFERRED_LINE_ORDER.indexOf(lineName);
        return idx === -1 ? PREFERRED_LINE_ORDER.length : idx;
    }

    function compareLines(a, b) {
        const rankA = lineOrderRank(a);
        const rankB = lineOrderRank(b);
        if (rankA !== rankB) return rankA - rankB;
        return a.localeCompare(b, 'zh-CN');
    }

    function parseOpenStatus(raw) {
        const value = trim(raw).toLowerCase();
        return value === '开启' || value === '开' || value === 'open' || value === 'true' || value === '1';
    }

    function parseOpenStatusStrict(raw) {
        const value = trim(raw).toLowerCase();
        if (['开启', '开', 'open', 'true', '1'].includes(value)) return { ok: true, open: true };
        if (['关闭', '关', 'close', 'closed', 'false', '0'].includes(value)) return { ok: true, open: false };
        return { ok: false, open: false };
    }

    function parseCsv(text) {
        const rows = [];
        let row = [];
        let field = '';
        let inQuotes = false;
        const normalized = String(text ?? '').replace(/^\uFEFF/, '').replace(/\r\n/g, '\n').replace(/\r/g, '\n');

        for (let index = 0; index < normalized.length; index += 1) {
            const ch = normalized[index];
            if (ch === '"') {
                if (inQuotes && normalized[index + 1] === '"') {
                    field += '"';
                    index += 1;
                } else {
                    inQuotes = !inQuotes;
                }
            } else if ((ch === ',' || ch === '\t') && !inQuotes) {
                row.push(field);
                field = '';
            } else if (ch === '\n' && !inQuotes) {
                row.push(field);
                rows.push(row.map(trim));
                row = [];
                field = '';
            } else {
                field += ch;
            }
        }

        if (field.length || row.length) {
            row.push(field);
            rows.push(row.map(trim));
        }

        return rows.filter(cols => cols.some(Boolean));
    }

    async function fetchText(path) {
        const response = await fetch(path, { cache: 'no-store' });
        if (!response.ok) throw new Error(`加载失败: ${path}`);
        return response.text();
    }

    async function fetchFirstAvailablePath(sourceKey) {
        const candidates = state.sourceCandidates[sourceKey] || [];
        const errors = [];
        for (const candidate of candidates) {
            try {
                const text = await fetchText(candidate);
                state.sourceSummary[sourceKey] = candidate;
                return text;
            } catch (error) {
                errors.push(candidate);
            }
        }
        throw new Error(`无法加载数据文件: ${errors.join(' / ')}`);
    }

    function addEdge(src, dest, time, line) {
        if (!state.adjacency[src]) state.adjacency[src] = [];
        state.adjacency[src].push({ dest, time, line });
    }

    function canUseStorage() {
        try {
            return typeof window !== 'undefined' && !!window.localStorage;
        } catch {
            return false;
        }
    }

    function buildStatusOverrides() {
        const overrides = {};
        state.stations.forEach(station => {
            const initial = state.initialStationStates.get(station.id);
            const baseOpen = initial ? initial.open : station.open;
            if (station.open !== baseOpen) overrides[String(station.id)] = station.open;
        });
        return overrides;
    }

    function persistStatusOverrides() {
        if (!canUseStorage()) return;
        const overrides = buildStatusOverrides();
        try {
            if (Object.keys(overrides).length) {
                window.localStorage.setItem(STATUS_STORAGE_KEY, JSON.stringify(overrides));
            } else {
                window.localStorage.removeItem(STATUS_STORAGE_KEY);
            }
        } catch {
            // Ignore persistence failures and keep in-memory behavior.
        }
    }

    function applyPersistedStatusOverrides() {
        if (!canUseStorage()) return;
        try {
            const raw = window.localStorage.getItem(STATUS_STORAGE_KEY);
            if (!raw) return;
            const overrides = JSON.parse(raw);
            if (!overrides || typeof overrides !== 'object') return;
            Object.entries(overrides).forEach(([idText, open]) => {
                const id = Number.parseInt(idText, 10);
                if (!Number.isFinite(id)) return;
                const station = state.stationMap[id];
                if (!station) return;
                station.open = !!open;
            });
        } catch {
            // Ignore malformed local storage data.
        }
    }

    function rebuildIndexes() {
        state.stationMap = {};
        state.lineStations = {};
        state.stations.forEach(station => {
            state.stationMap[station.id] = station;
            if (!state.lineStations[station.line]) state.lineStations[station.line] = [];
            state.lineStations[station.line].push(station.id);
        });
    }

    async function loadStations() {
        const rows = parseCsv(await fetchFirstAvailablePath('stationFile'));
        if (rows.length < 2) throw new Error('Station.csv 缺少有效数据');
        const stations = [];
        for (let i = 1; i < rows.length; i += 1) {
            const fields = rows[i];
            if (fields.length < 4) continue;
            const id = Number.parseInt(fields[0], 10);
            if (!Number.isFinite(id)) continue;
            stations.push({
                id,
                name: normalizeStationName(fields[1]),
                line: trim(fields[2]),
                open: parseOpenStatus(fields[3])
            });
        }
        state.stations = stations;
        rebuildIndexes();
    }

    async function loadInitialStations() {
        const rows = parseCsv(await fetchFirstAvailablePath('initialFile'));
        if (rows.length < 2) return;
        const initialStates = new Map();
        for (let i = 1; i < rows.length; i += 1) {
            const fields = rows[i];
            if (fields.length < 4) continue;
            const id = Number.parseInt(fields[0], 10);
            if (!Number.isFinite(id)) continue;
            initialStates.set(id, {
                id,
                name: normalizeStationName(fields[1]),
                line: trim(fields[2]),
                open: parseOpenStatus(fields[3])
            });
        }
        state.initialStationStates = initialStates;
        state.stations.forEach(station => {
            const initial = initialStates.get(station.id);
            if (initial) station.open = initial.open;
        });
        applyPersistedStatusOverrides();
    }

    async function loadTransferTimes() {
        try {
            const rows = parseCsv(await fetchFirstAvailablePath('transferFile'));
            const transferTimes = new Map();
            for (let i = 1; i < rows.length; i += 1) {
                const fields = rows[i];
                if (fields.length < 2) continue;
                const name = normalizeStationName(fields[0]);
                const minutes = Number.parseInt(fields[1], 10);
                if (!name || !Number.isFinite(minutes) || minutes <= 0) continue;
                transferTimes.set(name, minutes);
            }
            state.transferTimes = transferTimes;
        } catch {
            state.transferTimes = new Map();
        }
    }

    async function loadEdges() {
        const rows = parseCsv(await fetchFirstAvailablePath('edgeFile'));
        state.adjacency = {};
        for (const fields of rows) {
            if (fields.length < 5) continue;
            const src = Number.parseInt(fields[0], 10);
            const dest = Number.parseInt(fields[1], 10);
            const baseLine = trim(fields[2]);
            const direction = trim(fields[3]);
            const time = Number.parseInt(fields[4], 10);
            if (!Number.isFinite(src) || !Number.isFinite(dest) || !Number.isFinite(time)) continue;
            let line = baseLine;
            if (direction) line += ` ${direction}`;
            addEdge(src, dest, time, line);
        }
        addTransferEdges();
    }

    function addTransferEdges() {
        const stationNameToIds = new Map();
        state.stations.forEach(station => {
            if (!station.name) return;
            if (!stationNameToIds.has(station.name)) stationNameToIds.set(station.name, []);
            stationNameToIds.get(station.name).push(station.id);
        });

        for (const [name, ids] of stationNameToIds.entries()) {
            if (ids.length < 2) continue;
            const transferTime = state.transferTimes.get(name) || 5;
            for (let i = 0; i < ids.length; i += 1) {
                for (let j = i + 1; j < ids.length; j += 1) {
                    addEdge(ids[i], ids[j], transferTime, '换乘');
                    addEdge(ids[j], ids[i], transferTime, '换乘');
                }
            }
        }
    }

    function getStation(id) {
        return state.stationMap[id] || null;
    }

    function stationExists(id) {
        return !!state.stationMap[id];
    }

    function isStationOpen(id) {
        return !!state.stationMap[id]?.open;
    }

    function getAllLines() {
        const lines = new Set();
        state.stations.forEach(station => {
            if (station.line) lines.add(station.line);
        });
        Object.values(state.adjacency).forEach(edges => {
            edges.forEach(edge => {
                const normalized = normalizeLineName(edge.line);
                if (normalized && normalized !== '换乘') lines.add(normalized);
            });
        });
        return [...lines].sort(compareLines);
    }

    function getLineNames() {
        return getAllLines();
    }

    function getStationsByName(name) {
        const target = normalizeStationName(name);
        return state.stations.filter(station => station.name === target);
    }

    function fuzzySearch(keyword) {
        const target = normalizeStationName(keyword).toLowerCase();
        if (!target) return [];
        return state.stations.filter(station => station.name.toLowerCase().includes(target));
    }

    function getLinesForStation(name) {
        const target = normalizeStationName(name);
        return [...new Set(state.stations.filter(station => station.name === target).map(station => station.line))].sort(compareLines);
    }

    function getClosedStations() {
        return state.stations.filter(station => !station.open).sort((a, b) => a.id - b.id);
    }

    function getStationsByLine(line) {
        return state.stations
            .filter(station => station.line === line)
            .sort((a, b) => a.id - b.id);
    }

    function getAdjacency() {
        return JSON.parse(JSON.stringify(state.adjacency));
    }

    function getTransferTime(name) {
        return state.transferTimes.get(normalizeStationName(name)) || 5;
    }

    function getStationsOnLine(lineName) {
        const normalizedQuery = normalizeLineName(lineName);
        if (!normalizedQuery || normalizedQuery === '换乘') return [];

        const lineAdj = new Map();
        const sourceIds = Object.keys(state.adjacency).map(Number).sort((a, b) => a - b);
        sourceIds.forEach(src => {
            (state.adjacency[src] || []).forEach(edge => {
                if (normalizeLineName(edge.line) !== normalizedQuery) return;
                if (!lineAdj.has(src)) lineAdj.set(src, new Set());
                if (!lineAdj.has(edge.dest)) lineAdj.set(edge.dest, new Set());
                lineAdj.get(src).add(edge.dest);
                lineAdj.get(edge.dest).add(src);
            });
        });

        if (!lineAdj.size) return [];

        const endpoints = [...lineAdj.entries()]
            .filter(([, neighbors]) => neighbors.size === 1)
            .map(([id]) => id)
            .sort((a, b) => a - b);
        const nodes = [...lineAdj.keys()].sort((a, b) => a - b);
        let current = endpoints.length ? endpoints[0] : nodes[0];
        let previous = -1;
        const result = [];
        const visited = new Set();

        while (current !== -1) {
            result.push(current);
            visited.add(current);
            let nextNode = -1;
            const neighbors = [...(lineAdj.get(current) || [])].sort((a, b) => a - b);
            for (const neighbor of neighbors) {
                if (neighbor === previous) continue;
                if (visited.has(neighbor) && neighbors.length > 1) continue;
                nextNode = neighbor;
                break;
            }
            if (nextNode === -1) break;
            previous = current;
            current = nextNode;
        }
        return result;
    }

    function setStationStatus(id, open) {
        const station = state.stationMap[id];
        if (!station) return false;
        station.open = !!open;
        persistStatusOverrides();
        return true;
    }

    function setStationStatusByName(name, open) {
        const target = normalizeStationName(name);
        let updated = false;
        state.stations.forEach(station => {
            if (station.name === target) {
                station.open = !!open;
                updated = true;
            }
        });
        if (updated) persistStatusOverrides();
        return updated;
    }

    function resetToInitialState() {
        if (!state.initialStationStates.size) return false;
        state.stations.forEach(station => {
            const initial = state.initialStationStates.get(station.id);
            if (initial) station.open = initial.open;
        });
        persistStatusOverrides();
        return true;
    }

    function updateStatusFromRows(rows) {
        const report = {
            success: false,
            totalRows: 0,
            updatedRows: 0,
            missingStationRows: 0,
            invalidRows: 0
        };
        if (!rows.length) return report;

        const header = rows[0].map(trim);
        const findHeaderIndex = candidates => {
            for (let i = 0; i < header.length; i += 1) {
                if (candidates.includes(header[i])) return i;
            }
            return -1;
        };

        let idCol = findHeaderIndex(['站点ID', '站点Id', 'ID', 'id']);
        let nameCol = findHeaderIndex(['站点名', '站点名称', '名称', 'name']);
        let lineCol = findHeaderIndex(['所属线路', '线路', 'line']);
        let statusCol = findHeaderIndex(['运营状态', '状态', 'open', 'status']);

        if (idCol === -1 && nameCol === -1 && header.length) idCol = 0;
        if (statusCol === -1 && header.length >= 2) statusCol = 1;

        for (let i = 1; i < rows.length; i += 1) {
            const fields = rows[i].map(trim);
            report.totalRows += 1;
            if (statusCol < 0 || statusCol >= fields.length) {
                report.invalidRows += 1;
                continue;
            }

            const status = parseOpenStatusStrict(fields[statusCol]);
            if (!status.ok) {
                report.invalidRows += 1;
                continue;
            }

            let updated = false;
            if (idCol >= 0 && idCol < fields.length) {
                const id = Number.parseInt(fields[idCol], 10);
                if (Number.isFinite(id) && stationExists(id)) {
                    state.stationMap[id].open = status.open;
                    updated = true;
                }
            }

            if (!updated && nameCol >= 0 && nameCol < fields.length) {
                const stationName = normalizeStationName(fields[nameCol]);
                if (stationName) {
                    if (lineCol >= 0 && lineCol < fields.length && fields[lineCol]) {
                        const targetLine = trim(fields[lineCol]);
                        const target = state.stations.find(station => station.name === stationName && station.line === targetLine);
                        if (target) {
                            target.open = status.open;
                            updated = true;
                        }
                    } else {
                        updated = setStationStatusByName(stationName, status.open);
                    }
                }
            }

            if (updated) report.updatedRows += 1;
            else report.missingStationRows += 1;
        }

        report.success = true;
        return report;
    }

    function updateStatusFromCsvText(text) {
        const report = updateStatusFromRows(parseCsv(text));
        if (report.success) persistStatusOverrides();
        return report;
    }

    async function updateStatusFromCsvPath(path) {
        const text = await fetchText(path);
        return updateStatusFromCsvText(text);
    }

    async function init() {
        await loadStations();
        await loadInitialStations();
        await loadTransferTimes();
        await loadEdges();
        state.loaded = true;
        return {
            stationCount: state.stations.length,
            lineCount: getAllLines().length
        };
    }

    return {
        init,
        isLoaded: () => state.loaded,
        getStations: () => [...state.stations],
        getStation,
        getStationsByName,
        fuzzySearch,
        getAllLines,
        getLineNames,
        getStationsByLine,
        getLinesForStation,
        getClosedStations,
        getAdjacency,
        getStationsOnLine,
        getLineColor: line => LINE_COLORS[normalizeLineName(line)] || '#64748b',
        getLineColors: () => ({ ...LINE_COLORS }),
        getTransferTime,
        stationCount: () => [...new Set(state.stations.map(station => station.name))].length,
        stationInstanceCount: () => state.stations.length,
        lineCount: () => getAllLines().length,
        stationExists,
        isStationOpen,
        setStationStatus,
        setStationStatusByName,
        resetToInitialState,
        normalizeLineName,
        normalizeStationName,
        transferLineKey,
        lineOrderRank,
        compareLines,
        updateStatusFromCsvText,
        updateStatusFromCsvPath,
        getSourceSummary: () => ({ ...state.sourceSummary })
    };
})();
