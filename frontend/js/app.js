/**
 * App — UI logic, route search, rendering.
 */

let currentPathMode = 'time';
let allLines = [];
const LC = {};
const LINE_STARTS = {
    '1号线': '莘庄',
    '2号线': '蟠祥路·国家会计学院',
    '3号线': '上海南站',
    '4号线': '上海体育馆',
    '5号线': '莘庄',
    '6号线': '东方体育中心',
    '7号线': '美兰湖',
    '8号线': '沈社公路',
    '9号线': '上海松江站',
    '10号线': '航中路',
    '11号线': '花桥',
    '12号线': '七莘路',
    '13号线': '金运路',
    '14号线': '封浜',
    '15号线': '紫竹高新区',
    '16号线': '龙阳路',
    '17号线': '虹桥火车站',
    '18号线': '航头',
    '浦江线': '沈社公路',
    '市域机场线': '虹桥2号航站楼'
};

function switchTab(tab) {
    document.querySelectorAll('.tab-content').forEach(node => node.classList.remove('active'));
    document.querySelectorAll('.nav-link').forEach(node => node.classList.remove('active'));
    document.getElementById(`tab-${tab}`)?.classList.add('active');
    document.querySelector(`.nav-link[data-tab="${tab}"]`)?.classList.add('active');
    if (tab === 'dashboard') renderDashboard();
    if (tab === 'map') renderLineFilter();
    if (tab === 'status') {
        renderStatusOverview();
        renderClosedStations();
    }
}

function updateTime() {
    const el = document.getElementById('time-display');
    if (!el) return;
    el.textContent = new Date().toLocaleString('zh-CN', { hour12: false });
}
setInterval(updateTime, 1000);

function escapeHtml(value) {
    return String(value ?? '')
        .replace(/&/g, '&amp;')
        .replace(/</g, '&lt;')
        .replace(/>/g, '&gt;')
        .replace(/"/g, '&quot;')
        .replace(/'/g, '&#39;');
}

function showToast(message, tone = 'info') {
    let host = document.getElementById('toast-host');
    if (!host) {
        host = document.createElement('div');
        host.id = 'toast-host';
        host.className = 'toast-host';
        document.body.appendChild(host);
    }
    const toast = document.createElement('div');
    toast.className = `toast ${tone}`;
    toast.textContent = message;
    host.appendChild(toast);
    requestAnimationFrame(() => toast.classList.add('show'));
    setTimeout(() => {
        toast.classList.remove('show');
        setTimeout(() => toast.remove(), 220);
    }, 2600);
}

function setupAutocomplete(inputId, dropdownId) {
    const input = document.getElementById(inputId);
    const dropdown = document.getElementById(dropdownId);
    if (!input || !dropdown) return;
    let timer;

    input.addEventListener('input', () => {
        clearTimeout(timer);
        const keyword = input.value.trim();
        if (!keyword) {
            dropdown.classList.remove('show');
            delete input.dataset.stationId;
            return;
        }
        timer = setTimeout(() => {
            const results = dedupeStations(DataLayer.fuzzySearch(keyword)).slice(0, 8);
            if (!results.length) {
                dropdown.classList.remove('show');
                return;
            }
            dropdown.innerHTML = results.map(station => {
                const color = LC[station.line] || DataLayer.getLineColor(station.line);
                return `<div class="autocomplete-item" data-id="${station.id}">
                    <span>${highlightMatch(escapeHtml(station.name), escapeHtml(keyword))}</span>
                    <span class="line-badge" style="background:${color}">${escapeHtml(station.line)}</span>
                </div>`;
            }).join('');
            dropdown.querySelectorAll('.autocomplete-item').forEach(item => {
                item.addEventListener('click', () => {
                    const station = DataLayer.getStation(Number(item.dataset.id));
                    if (!station) return;
                    input.value = station.name;
                    input.dataset.stationId = station.id;
                    dropdown.classList.remove('show');
                });
            });
            dropdown.classList.add('show');
        }, 140);
    });

    input.addEventListener('blur', () => {
        setTimeout(() => dropdown.classList.remove('show'), 160);
        const matches = DataLayer.getStationsByName(input.value.trim());
        if (matches.length === 1) input.dataset.stationId = matches[0].id;
    });

    input.addEventListener('focus', () => {
        if (input.value.trim()) input.dispatchEvent(new Event('input'));
    });
}

function highlightMatch(name, keyword) {
    const plain = name.replace(/<[^>]+>/g, '');
    const idx = plain.toLowerCase().indexOf(keyword.toLowerCase());
    if (idx < 0) return name;
    return `${name.slice(0, idx)}<strong style="color:var(--primary-500)">${name.slice(idx, idx + keyword.length)}</strong>${name.slice(idx + keyword.length)}`;
}

function dedupeStations(stations) {
    const seen = new Set();
    return stations.filter(station => {
        if (seen.has(station.id)) return false;
        seen.add(station.id);
        return true;
    });
}

function selectPathMode(mode, button) {
    currentPathMode = mode;
    document.querySelectorAll('.strategy-btn').forEach(node => node.classList.remove('active'));
    button?.classList.add('active');
}

function swapStations() {
    const start = document.getElementById('start-station');
    const end = document.getElementById('end-station');
    [start.value, end.value] = [end.value, start.value];
    [start.dataset.stationId, end.dataset.stationId] = [end.dataset.stationId, start.dataset.stationId];
}

function resolveId(input) {
    const direct = Number(input.dataset.stationId || 0);
    if (direct) return direct;
    const matches = DataLayer.getStationsByName(input.value.trim());
    return matches.length ? matches[0].id : null;
}

function isStationAvailable(stationId) {
    return DataLayer.stationExists(stationId) && DataLayer.isStationOpen(stationId);
}

function shortestPath(startId, endId) {
    const adj = DataLayer.getAdjacency();
    const bestTime = new Map();
    const bestTransfers = new Map();
    const predecessor = new Map();
    const queue = [{ stationId: startId, currentLine: '', totalTime: 0, transferCount: 0 }];
    const startKey = stateKey(startId, '');
    bestTime.set(startKey, 0);
    bestTransfers.set(startKey, 0);

    let found = false;
    let bestEndState = null;
    let bestEndTime = Number.POSITIVE_INFINITY;
    let bestEndTransfers = Number.POSITIVE_INFINITY;

    while (queue.length) {
        queue.sort((a, b) => a.totalTime - b.totalTime || a.transferCount - b.transferCount);
        const node = queue.shift();
        if (!isStationAvailable(node.stationId)) continue;

        if (node.stationId === endId) {
            if (node.totalTime < bestEndTime || (node.totalTime === bestEndTime && node.transferCount < bestEndTransfers)) {
                found = true;
                bestEndState = { stationId: node.stationId, currentLine: node.currentLine };
                bestEndTime = node.totalTime;
                bestEndTransfers = node.transferCount;
            }
        }

        for (const edge of adj[node.stationId] || []) {
            if (!isStationAvailable(edge.dest)) continue;
            let nextLine = edge.line;
            let nextTransfers = node.transferCount;
            if (node.currentLine && edge.line !== '换乘' && DataLayer.transferLineKey(edge.line) !== DataLayer.transferLineKey(node.currentLine)) {
                nextTransfers += 1;
            }
            if (edge.line === '换乘') nextLine = node.currentLine;
            const nextStateKey = stateKey(edge.dest, nextLine);
            const nextTime = node.totalTime + edge.time;
            const prevBestTime = bestTime.get(nextStateKey);
            const prevBestTransfers = bestTransfers.get(nextStateKey);
            const better = prevBestTime === undefined || nextTime < prevBestTime || (nextTime === prevBestTime && nextTransfers < prevBestTransfers);
            if (!better) continue;
            bestTime.set(nextStateKey, nextTime);
            bestTransfers.set(nextStateKey, nextTransfers);
            predecessor.set(nextStateKey, {
                prevStationId: node.stationId,
                prevLine: node.currentLine,
                edgeLine: edge.line,
                edgeTime: edge.time
            });
            queue.push({ stationId: edge.dest, currentLine: nextLine, totalTime: nextTime, transferCount: nextTransfers });
        }
    }

    if (!found || !bestEndState) return emptyPath();
    return reconstructPath(startId, bestEndState, predecessor);
}

function minTransferPath(startId, endId) {
    const adj = DataLayer.getAdjacency();
    const bestTransfers = new Map();
    const bestTimes = new Map();
    const predecessor = new Map();
    const queue = [{ stationId: startId, currentLine: '', totalTime: 0, transferCount: 0 }];
    const startKey = stateKey(startId, '');
    bestTransfers.set(startKey, 0);
    bestTimes.set(startKey, 0);

    let found = false;
    let bestEndState = null;
    let bestEndTransfers = Number.POSITIVE_INFINITY;
    let bestEndTime = Number.POSITIVE_INFINITY;

    while (queue.length) {
        queue.sort((a, b) => a.transferCount - b.transferCount || a.totalTime - b.totalTime);
        const node = queue.shift();
        if (!isStationAvailable(node.stationId)) continue;

        if (node.stationId === endId) {
            if (node.transferCount < bestEndTransfers || (node.transferCount === bestEndTransfers && node.totalTime < bestEndTime)) {
                found = true;
                bestEndState = { stationId: node.stationId, currentLine: node.currentLine };
                bestEndTransfers = node.transferCount;
                bestEndTime = node.totalTime;
            }
        }

        for (const edge of adj[node.stationId] || []) {
            if (!isStationAvailable(edge.dest)) continue;
            let nextLine = edge.line;
            let nextTransfers = node.transferCount;
            if (node.currentLine && edge.line !== '换乘' && DataLayer.transferLineKey(edge.line) !== DataLayer.transferLineKey(node.currentLine)) {
                nextTransfers += 1;
            }
            if (edge.line === '换乘') nextLine = node.currentLine;
            const nextStateKey = stateKey(edge.dest, nextLine);
            const nextTime = node.totalTime + edge.time;
            const prevTransfers = bestTransfers.get(nextStateKey);
            const prevTime = bestTimes.get(nextStateKey);
            const better = prevTransfers === undefined || nextTransfers < prevTransfers || (nextTransfers === prevTransfers && nextTime < prevTime);
            if (!better) continue;
            bestTransfers.set(nextStateKey, nextTransfers);
            bestTimes.set(nextStateKey, nextTime);
            predecessor.set(nextStateKey, {
                prevStationId: node.stationId,
                prevLine: node.currentLine,
                edgeLine: edge.line,
                edgeTime: edge.time
            });
            queue.push({ stationId: edge.dest, currentLine: nextLine, totalTime: nextTime, transferCount: nextTransfers });
        }
    }

    if (!found || !bestEndState) return emptyPath();
    return reconstructPath(startId, bestEndState, predecessor);
}

function kShortestPaths(startId, endId, k) {
    return enumerateBestPaths(startId, endId, k, 'time');
}

function kMinTransferPaths(startId, endId, k) {
    return enumerateBestPaths(startId, endId, k, 'transfer');
}

function compareQueueNode(a, b, mode) {
    if (mode === 'transfer') {
        if (a.transferCount !== b.transferCount) return a.transferCount - b.transferCount;
        return a.totalTime - b.totalTime;
    }
    if (a.totalTime !== b.totalTime) return a.totalTime - b.totalTime;
    return a.transferCount - b.transferCount;
}

function enqueueSorted(queue, node, mode) {
    let left = 0;
    let right = queue.length;
    while (left < right) {
        const mid = Math.floor((left + right) / 2);
        if (compareQueueNode(node, queue[mid], mode) < 0) right = mid;
        else left = mid + 1;
    }
    queue.splice(left, 0, node);
}

function shouldKeepCandidate(bestByState, stateKeyValue, candidate, mode, limitPerState) {
    const existing = bestByState.get(stateKeyValue) || [];
    const dominated = existing.some(item => {
        if (mode === 'transfer') {
            return item.transferCount <= candidate.transferCount && item.totalTime <= candidate.totalTime;
        }
        return item.totalTime <= candidate.totalTime && item.transferCount <= candidate.transferCount;
    });
    if (dominated) return false;

    const survivors = existing.filter(item => {
        if (mode === 'transfer') {
            return !(candidate.transferCount <= item.transferCount && candidate.totalTime <= item.totalTime);
        }
        return !(candidate.totalTime <= item.totalTime && candidate.transferCount <= item.transferCount);
    });

    survivors.push({ totalTime: candidate.totalTime, transferCount: candidate.transferCount });
    survivors.sort((a, b) => compareQueueNode(a, b, mode));
    if (survivors.length > limitPerState) survivors.length = limitPerState;
    const kept = survivors.some(item => item.totalTime === candidate.totalTime && item.transferCount === candidate.transferCount);
    if (!kept) return false;
    bestByState.set(stateKeyValue, survivors);
    return true;
}

function enumerateBestPaths(startId, endId, k, mode) {
    if (k <= 0 || !isStationAvailable(startId) || !isStationAvailable(endId)) return [];
    const adj = DataLayer.getAdjacency();
    const minRemain = buildReverseMinRemain(endId, adj);
    if (!minRemain.has(startId)) return [];
    const limitPerState = Math.max(4, k + 1);
    const maxQueueSize = 6000;
    const maxExpandedNodes = 25000;
    const maxDepth = Object.keys(adj).length;
    const bestByState = new Map();

    const queue = [{
        stationId: startId,
        currentLine: '',
        edgeLine: '',
        edgeTime: 0,
        totalTime: 0,
        transferCount: 0,
        depth: 1,
        prev: null
    }];
    bestByState.set(stateKey(startId, ''), [{ totalTime: 0, transferCount: 0 }]);
    const seen = new Set();
    const results = [];
    let expandedNodes = 0;
    let worstTransfers = Number.POSITIVE_INFINITY;
    let worstTime = Number.POSITIVE_INFINITY;

    while (queue.length && results.length < k) {
        expandedNodes += 1;
        if (expandedNodes > maxExpandedNodes) break;
        const node = queue.shift();
        const remain = minRemain.get(node.stationId);
        if (remain === undefined) continue;

        if (mode === 'time' && Number.isFinite(worstTime) && node.totalTime + remain > worstTime) continue;
        if (mode === 'transfer' && Number.isFinite(worstTransfers)) {
            if (node.transferCount > worstTransfers) continue;
            if (node.transferCount === worstTransfers && node.totalTime + remain > worstTime) continue;
        }

        if (node.stationId === endId) {
            const path = buildPathFromNode(node);
            const key = path.stations.join(',');
            if (!seen.has(key)) {
                seen.add(key);
                results.push(path);
                if (results.length === k) {
                    worstTransfers = path.transferCount;
                    worstTime = path.totalTime;
                }
            }
            continue;
        }

        if (node.depth > maxDepth) continue;

        for (const edge of adj[node.stationId] || []) {
            if (!isStationAvailable(edge.dest)) continue;
            if (appearsInPath(node, edge.dest)) continue;
            const nextRemain = minRemain.get(edge.dest);
            if (nextRemain === undefined) continue;

            let nextTransfers = node.transferCount;
            if (node.currentLine && edge.line !== '换乘' && DataLayer.transferLineKey(edge.line) !== DataLayer.transferLineKey(node.currentLine)) {
                nextTransfers += 1;
            }
            const nextTime = node.totalTime + edge.time;
            if (mode === 'time' && Number.isFinite(worstTime) && nextTime + nextRemain > worstTime) continue;
            if (mode === 'transfer' && Number.isFinite(worstTransfers)) {
                if (nextTransfers > worstTransfers) continue;
                if (nextTransfers === worstTransfers && nextTime + nextRemain > worstTime) continue;
            }

            const nextCurrentLine = edge.line === '换乘' ? node.currentLine : edge.line;
            const nextStateKey = stateKey(edge.dest, nextCurrentLine);
            const nextCandidate = {
                totalTime: nextTime,
                transferCount: nextTransfers
            };
            if (!shouldKeepCandidate(bestByState, nextStateKey, nextCandidate, mode, limitPerState)) continue;

            enqueueSorted(queue, {
                stationId: edge.dest,
                currentLine: nextCurrentLine,
                edgeLine: edge.line,
                edgeTime: edge.time,
                totalTime: nextTime,
                transferCount: nextTransfers,
                depth: node.depth + 1,
                prev: node
            }, mode);

            if (queue.length > maxQueueSize) queue.length = maxQueueSize;
        }
    }

    return results;
}

function buildReverseMinRemain(endId, adj) {
    const reverseAdj = new Map();
    Object.entries(adj).forEach(([src, edges]) => {
        const source = Number(src);
        if (!isStationAvailable(source)) return;
        edges.forEach(edge => {
            if (!isStationAvailable(edge.dest)) return;
            if (!reverseAdj.has(edge.dest)) reverseAdj.set(edge.dest, []);
            reverseAdj.get(edge.dest).push({ src: source, time: edge.time });
        });
    });

    const best = new Map([[endId, 0]]);
    const queue = [{ stationId: endId, totalTime: 0 }];
    while (queue.length) {
        queue.sort((a, b) => a.totalTime - b.totalTime);
        const current = queue.shift();
        if (current.totalTime !== best.get(current.stationId)) continue;
        for (const prev of reverseAdj.get(current.stationId) || []) {
            const nextTime = current.totalTime + prev.time;
            if (!best.has(prev.src) || nextTime < best.get(prev.src)) {
                best.set(prev.src, nextTime);
                queue.push({ stationId: prev.src, totalTime: nextTime });
            }
        }
    }
    return best;
}

function stateKey(stationId, currentLine) {
    return `${stationId}|${currentLine}`;
}

function reconstructPath(startId, endState, predecessor) {
    const stations = [];
    const lineNames = [];
    const segmentTimes = [];
    let currentStationId = endState.stationId;
    let currentLine = endState.currentLine;
    let reachedStart = startId === endState.stationId;

    while (!(currentStationId === startId && currentLine === '')) {
        stations.push(currentStationId);
        const prev = predecessor.get(stateKey(currentStationId, currentLine));
        if (!prev) {
            reachedStart = false;
            break;
        }
        lineNames.push(prev.edgeLine);
        segmentTimes.push(prev.edgeTime);
        currentStationId = prev.prevStationId;
        currentLine = prev.prevLine;
        if (currentStationId === startId && currentLine === '') reachedStart = true;
    }

    if (!reachedStart) return emptyPath();
    stations.push(startId);
    stations.reverse();
    lineNames.reverse();
    segmentTimes.reverse();
    return finalizePath(stations, lineNames, segmentTimes);
}

function finalizePath(stations, lineNames, segmentTimes) {
    if (!stations.length) return emptyPath();
    if (lineNames.length + 1 !== stations.length || segmentTimes.length !== lineNames.length) return emptyPath();
    let totalTime = 0;
    let transferCount = 0;
    let prevRideLine = '';

    lineNames.forEach((line, index) => {
        totalTime += segmentTimes[index];
        const edgeKey = DataLayer.transferLineKey(line);
        if (line !== '换乘' && prevRideLine && edgeKey !== prevRideLine) transferCount += 1;
        if (line !== '换乘') prevRideLine = edgeKey;
    });

    return { stations, lineNames, segmentTimes, totalTime, transferCount };
}

function buildPathFromNode(node) {
    const stations = [];
    const lines = [];
    const times = [];
    for (let cur = node; cur; cur = cur.prev) {
        stations.push(cur.stationId);
        if (cur.prev) {
            lines.push(cur.edgeLine);
            times.push(cur.edgeTime);
        }
    }
    stations.reverse();
    lines.reverse();
    times.reverse();
    return finalizePath(stations, lines, times);
}

function appearsInPath(node, stationId) {
    for (let cur = node; cur; cur = cur.prev) {
        if (cur.stationId === stationId) return true;
    }
    return false;
}

function emptyPath() {
    return { stations: [], lineNames: [], segmentTimes: [], totalTime: 0, transferCount: 0 };
}

function searchPath() {
    const startInput = document.getElementById('start-station');
    const endInput = document.getElementById('end-station');
    const startId = resolveId(startInput);
    const endId = resolveId(endInput);
    if (!startId || !endId) {
        showToast('请选择有效的起点和终点站', 'danger');
        return;
    }
    if (startId === endId) {
        showToast('起点和终点不能相同', 'warning');
        return;
    }

    const panel = document.getElementById('path-results');
    panel.innerHTML = '<div class="empty-results"><div class="loading" style="margin:0 auto"></div><p style="margin-top:12px">正在计算最优路线...</p></div>';

    setTimeout(() => {
        let paths = [];
        let label = '';
        if (currentPathMode === 'time') {
            paths = [shortestPath(startId, endId)];
            label = '最短时间';
        } else if (currentPathMode === 'time-k') {
            paths = kShortestPaths(startId, endId, 3);
            label = '三条最短时间路径';
        } else if (currentPathMode === 'transfer') {
            paths = [minTransferPath(startId, endId)];
            label = '最少换乘';
        } else {
            paths = kMinTransferPaths(startId, endId, 3);
            label = '三条最少换乘路径';
        }

        const valid = paths.filter(path => path && path.stations.length);
        if (!valid.length) {
            panel.innerHTML = '<div class="empty-results"><h3>未找到可用路径</h3><p>当前站点状态可能导致路线不可达</p></div>';
            return;
        }

        const startName = DataLayer.getStation(startId)?.name || '起点';
        const endName = DataLayer.getStation(endId)?.name || '终点';
        panel.innerHTML = `<div style="font-size:14px;color:var(--text-tertiary);margin-bottom:8px">${escapeHtml(startName)} → ${escapeHtml(endName)} · ${label}</div>` +
            valid.map((path, index) => renderPathCard(path, index)).join('');
    }, 180);
}

function renderPathCard(path, index) {
    const numColors = ['var(--primary-500)', 'var(--accent-500)', 'var(--success-500)'];
    const notes = [];
    let currentLine = '';
    path.lineNames.forEach((line, i) => {
        if (!line) return;
        if (line.includes('换乘')) {
            let nextLine = '';
            for (let j = i + 1; j < path.lineNames.length; j += 1) {
                if (path.lineNames[j] && !path.lineNames[j].includes('换乘')) {
                    nextLine = path.lineNames[j];
                    break;
                }
            }
            const transferStation = DataLayer.getStation(path.stations[i + 1]);
            const transferName = transferStation ? transferStation.name : '未知';
            if (currentLine && nextLine) notes.push(`在 ${transferName} 从 ${currentLine} 换乘至 ${nextLine}`);
            else if (nextLine) notes.push(`在 ${transferName} 换乘至 ${nextLine}`);
            else notes.push(`在 ${transferName} 换乘`);
            return;
        }
        currentLine = line;
    });

    const startLine = path.lineNames.find(line => line && !line.includes('换乘')) || '';
    const visual = path.stations.map((stationId, i) => {
        const station = DataLayer.getStation(stationId);
        const stationName = station ? station.name : String(stationId);
        const current = `<span class="route-station-name">${escapeHtml(stationName)}</span>`;
        if (i === path.stations.length - 1) return current;
        const line = path.lineNames[i] || '';
        if (line === '换乘') return `${current}<span class="route-transfer-badge">⇄ 换乘</span>`;
        const color = LC[line] || DataLayer.getLineColor(line);
        return `${current}<span class="route-connector-viz"><span class="route-line-segment" style="background:${color}"></span></span>`;
    }).join('');

    return `<div class="path-result-card ${index === 0 ? 'recommended' : ''}" style="animation-delay:${index * 0.1}s">
        <div class="path-route-header">
            <div class="route-number" style="background:${numColors[index % numColors.length]}">${index + 1}</div>
            <div class="route-title">
                <h4>${path.totalTime} 分钟 · ${path.transferCount} 次换乘</h4>
                <p>共 ${path.stations.length} 站${startLine ? ` · 起始乘坐 ${escapeHtml(startLine)}` : ''}</p>
            </div>
        </div>
        <div class="route-stats">
            <div class="route-stat"><div class="route-stat-value">${path.totalTime}</div><div class="route-stat-label">分钟</div></div>
            <div class="route-stat"><div class="route-stat-value">${path.transferCount}</div><div class="route-stat-label">换乘</div></div>
            <div class="route-stat"><div class="route-stat-value">${path.stations.length}</div><div class="route-stat-label">站点</div></div>
        </div>
        <div class="route-visual">${visual}</div>
        ${notes.length ? `<div class="transfer-notes">${notes.map(note => `<div class="transfer-note">${escapeHtml(note)}</div>`).join('')}</div>` : ''}
    </div>`;
}

function renderDashboard() {
    const totalStations = DataLayer.stationCount();
    const totalLines = DataLayer.lineCount();
    const closedStations = DataLayer.getClosedStations();
    const openCount = totalStations - closedStations.length;
    const lines = DataLayer.getAllLines();
    const lineStats = lines.map(line => {
        const stations = DataLayer.getStationsByLine(line);
        const closedCount = stations.filter(station => !station.open).length;
        return { line, stations, count: stations.length, closedCount };
    });
    const abnormalLines = lineStats.filter(item => item.closedCount > 0);
    const busiestLine = [...lineStats].sort((a, b) => b.count - a.count)[0];
    const transferStationCount = new Set(
        DataLayer.getStations()
            .filter(station => DataLayer.getLinesForStation(station.name).length > 1)
            .map(station => station.name)
    ).size;

    const serviceRate = totalStations ? ((openCount / totalStations) * 100).toFixed(1) : '0.0';

    document.getElementById('dashboard-story-strip').innerHTML = `
        <div class="story-pill">
            <div class="story-pill-step">Step 01</div>
            <div class="story-pill-title">加载真实数据</div>
            <div class="story-pill-desc">读取站点、连接、换乘与状态 CSV，构建可查询网络。</div>
        </div>
        <div class="story-pill">
            <div class="story-pill-step">Step 02</div>
            <div class="story-pill-title">执行运营查询</div>
            <div class="story-pill-desc">路径、台账、站点检索联动展示，支持答辩场景快速切换。</div>
        </div>
        <div class="story-pill">
            <div class="story-pill-step">Step 03</div>
            <div class="story-pill-title">更新状态与分析</div>
            <div class="story-pill-desc">手动或批量导入站点状态，实时观察网络影响。</div>
        </div>`;

    document.getElementById('dashboard-station-summary').innerHTML = `
        <div class="station-summary-header">
            <div class="station-summary-title">站点信息摘要</div>
            <div class="station-summary-note">基于当前加载的数据实时统计</div>
        </div>
        <div class="station-summary-list">
            <div class="station-summary-row">
                <div class="station-summary-label">唯一站点数</div>
                <div class="station-summary-value">共 <strong>${totalStations}</strong> 个站点，覆盖 <strong>${totalLines}</strong> 条线路。</div>
            </div>
            <div class="station-summary-row">
                <div class="station-summary-label">换乘站数量</div>
                <div class="station-summary-value">当前识别到 <strong>${transferStationCount}</strong> 个换乘站，用于展示多线路交汇与换乘关系。</div>
            </div>
            <div class="station-summary-row">
                <div class="station-summary-label">线路规模最大</div>
                <div class="station-summary-value">${busiestLine ? `<strong>${busiestLine.line}</strong> 共 <strong>${busiestLine.count}</strong> 个站点。` : '暂无线路数据。'}</div>
            </div>
            <div class="station-summary-row">
                <div class="station-summary-label">当前状态</div>
                <div class="station-summary-value">${closedStations.length ? `当前有 <strong>${closedStations.length}</strong> 个关闭站点，涉及 <strong>${abnormalLines.length}</strong> 条线路。` : '当前所有站点均为开放状态，可直接进行路径与线路查询。'}</div>
            </div>
        </div>`;

    document.getElementById('stats-grid').innerHTML = `
        <div class="stat-card blue"><div class="stat-label">运营线路</div><div class="stat-value">${totalLines}</div><div class="stat-subtitle">条地铁线路</div></div>
        <div class="stat-card green"><div class="stat-label">站点总数</div><div class="stat-value">${totalStations}</div><div class="stat-subtitle">个唯一站点</div></div>
        <div class="stat-card purple"><div class="stat-label">运营中</div><div class="stat-value">${openCount}</div><div class="stat-change positive">${serviceRate}%</div></div>
        <div class="stat-card orange"><div class="stat-label">关闭站点</div><div class="stat-value">${closedStations.length}</div><div class="stat-subtitle">需要关注</div></div>
    `;

    document.getElementById('line-status-grid').innerHTML = lines.map(line => {
        const stations = DataLayer.getStationsByLine(line);
        const closedCount = stations.filter(station => !station.open).length;
        const color = LC[line] || DataLayer.getLineColor(line);
        return `<div class="line-status-item">
            <div class="line-color" style="background:${color}"></div>
            <div class="line-info"><div class="line-name">${escapeHtml(line)}</div><div class="line-detail-text">${stations.length} 站${closedCount ? ` · ${closedCount} 关闭` : ''}</div></div>
            <span class="line-status-badge ${closedCount ? 'warning' : 'normal'}">${closedCount ? '异常' : '正常'}</span>
        </div>`;
    }).join('');

    const maxCount = Math.max(...lines.map(line => DataLayer.getStationsByLine(line).length), 1);
    document.getElementById('chart-stats').innerHTML = `<div class="bar-chart">${lines.map(line => {
        const count = DataLayer.getStationsByLine(line).length;
        const color = LC[line] || DataLayer.getLineColor(line);
        const height = Math.max(10, (count / maxCount) * 160);
        return `<div class="bar-item"><div class="bar-value">${count}</div><div class="bar" style="height:${height}px;background:${color};opacity:0.82"></div><div class="bar-label">${escapeHtml(line.replace('号线', ''))}</div></div>`;
    }).join('')}</div>`;

    document.getElementById('alert-list').innerHTML = closedStations.length
        ? closedStations.slice(0, 6).map(station => `<div class="alert-item critical">
            <span class="alert-icon">🔴</span>
            <div class="alert-content"><div class="alert-title">${escapeHtml(station.name)}</div><div class="alert-desc">${escapeHtml(station.line)} · ID ${station.id}</div></div>
        </div>`).join('')
        : '<div style="text-align:center;padding:40px;color:var(--text-tertiary)"><p>当前无异常站点</p></div>';
}

function searchStations() {
    const keyword = document.getElementById('station-search').value.trim();
    const list = document.getElementById('station-list');
    const count = document.getElementById('search-count');
    if (!keyword) {
        list.innerHTML = '<div class="empty-results"><h3>搜索站点</h3><p>输入关键词查找站点信息</p></div>';
        count.textContent = '';
        return;
    }

    const results = dedupeStations(DataLayer.fuzzySearch(keyword));
    count.textContent = results.length ? `${results.length} 个结果` : '';
    if (!results.length) {
        list.innerHTML = '<div class="empty-results"><h3>未找到匹配</h3><p>请尝试其他关键词</p></div>';
        return;
    }

    list.innerHTML = results.map(station => {
        const lines = DataLayer.getLinesForStation(station.name);
        const isTransfer = lines.length > 1;
        return `<div class="station-card">
            <div class="station-card-header">
                <span class="station-name">${escapeHtml(station.name)}</span>
                <span class="station-status ${station.open ? 'open' : 'closed'}">${station.open ? '运营中' : '已关闭'}</span>
            </div>
            <div class="station-card-body">
                ${lines.map(line => `<span class="station-line-tag" style="background:${LC[line] || DataLayer.getLineColor(line)}">${escapeHtml(line)}</span>`).join('')}
                ${isTransfer ? '<span class="tag transfer-tag">换乘站</span>' : ''}
            </div>
            <div class="station-id">ID: ${station.id}</div>
        </div>`;
    }).join('');
}

function renderLineFilter() {
    allLines = DataLayer.getAllLines();
    allLines.forEach(line => { LC[line] = DataLayer.getLineColor(line); });
    document.getElementById('line-filter').innerHTML = allLines.map(line => `<button class="line-chip" style="--lc:${LC[line] || '#666'}" onclick="showLineDetail('${escapeHtml(line)}')" data-line="${escapeHtml(line)}">${escapeHtml(line)}</button>`).join('');
    const select = document.getElementById('line-select');
    if (select) {
        select.innerHTML = '<option value="">选择线路查看详情</option>' + allLines.map(line => `<option value="${escapeHtml(line)}">${escapeHtml(line)}</option>`).join('');
    }
}

function reorderStartingAt(stationIds, startId) {
    const idx = stationIds.indexOf(startId);
    if (idx === -1) return [...stationIds];
    return stationIds.slice(idx).concat(stationIds.slice(0, idx));
}

function resolvePreferredLineStart(lineName) {
    const preferred = LINE_STARTS[lineName];
    if (!preferred) return -1;
    const normalized = DataLayer.normalizeStationName(preferred);
    const target = DataLayer.getStationsByLine(lineName).find(station => station.name === normalized);
    return target ? target.id : -1;
}

function formatStationWithTransferLines(station, currentLine) {
    const otherLines = DataLayer.getLinesForStation(station.name)
        .filter(line => line && line !== currentLine)
        .sort(DataLayer.compareLines);
    if (!otherLines.length) return `${station.id} - ${station.name}`;
    return `${station.id} - ${station.name} (可换乘: ${otherLines.join('/')})`;
}

function showLineDetail(lineName, button) {
    if (!lineName) return;
    document.querySelectorAll('.line-chip').forEach(node => {
        node.classList.remove('active');
        node.style.background = '';
        node.style.color = '';
    });

    const lineButton = button || document.querySelector(`.line-chip[data-line="${CSS.escape(lineName)}"]`);
    if (lineButton) {
        lineButton.classList.add('active');
        lineButton.style.background = LC[lineName] || DataLayer.getLineColor(lineName);
        lineButton.style.color = '#fff';
    }
    const select = document.getElementById('line-select');
    if (select) select.value = lineName;

    let stationIds = DataLayer.getStationsOnLine(lineName);
    const isLoop = lineName === '4号线';
    if (!stationIds.length) {
        stationIds = DataLayer.getStationsByLine(lineName).map(station => station.id);
    }
    const preferredStartId = resolvePreferredLineStart(lineName);
    if (preferredStartId !== -1) stationIds = reorderStartingAt(stationIds, preferredStartId);

    const stations = stationIds.map(id => DataLayer.getStation(id)).filter(Boolean);
    const color = LC[lineName] || DataLayer.getLineColor(lineName);
    const openCount = stations.filter(station => station.open).length;
    const closedCount = stations.length - openCount;
    const firstStation = stations[0];
    const lastStation = stations[stations.length - 1];

    document.getElementById('line-detail-view').innerHTML = `
        <div class="line-summary">
            <div class="line-summary-mark" style="background:${color}20;color:${color}">${escapeHtml(lineName.replace('号线', ''))}</div>
            <div>
                <h3>${escapeHtml(lineName)}</h3>
                <p>${stations.length} 站 · 起点 ${escapeHtml(firstStation?.name || '-')} · 终点 ${escapeHtml(lastStation?.name || '-')} ${isLoop ? '· 环线' : ''}</p>
            </div>
        </div>
        <div class="line-summary-stats">
            <div class="metric-card compact"><div class="metric-value" style="color:${color}">${stations.length}</div><div class="metric-label">站点数</div></div>
            <div class="metric-card compact"><div class="metric-value" style="color:var(--success-500)">${openCount}</div><div class="metric-label">开放</div></div>
            <div class="metric-card compact"><div class="metric-value" style="color:var(--danger-500)">${closedCount}</div><div class="metric-label">关闭</div></div>
            <div class="metric-card compact"><div class="metric-value" style="color:var(--warning-500)">${isLoop ? '是' : '否'}</div><div class="metric-label">环线</div></div>
        </div>
        <div class="line-route-text">${stations.map(station => escapeHtml(formatStationWithTransferLines(station, lineName))).join(isLoop ? ' → ' : ' → ')}${isLoop && stations.length ? ` → ${escapeHtml(formatStationWithTransferLines(stations[0], lineName))}` : ''}</div>
        <div class="line-timeline" style="--line-color:${color}">
            ${stations.map((station, index) => {
                const isTransfer = DataLayer.getLinesForStation(station.name).length > 1;
                const nextStation = stations[index + 1];
                let edgeTime = '';
                if (nextStation) {
                    const edge = (DataLayer.getAdjacency()[station.id] || []).find(item => item.dest === nextStation.id && DataLayer.normalizeLineName(item.line) === lineName);
                    if (edge) edgeTime = `${edge.time}min`;
                }
                return `<div class="timeline-item">
                    <div class="timeline-dot ${station.open ? 'active' : ''} ${isTransfer ? 'transfer' : ''}" style="border-color:${color};color:${color}"></div>
                    <div class="timeline-content">
                        <span class="timeline-station" style="${station.open ? '' : 'opacity:0.4;text-decoration:line-through'}">${escapeHtml(station.name)}</span>
                        <div class="timeline-tags">${isTransfer ? '<span class="tag transfer-tag">换乘</span>' : ''}${station.open ? '' : '<span class="tag closed-tag">关闭</span>'}</div>
                    </div>
                    ${edgeTime ? `<span class="timeline-time">${edgeTime}</span>` : ''}
                </div>`;
            }).join('')}
        </div>`;
}

function toggleMapView(view) {
    document.querySelectorAll('.toggle-btn-view').forEach(node => node.classList.remove('active'));
    document.querySelector(`.toggle-btn-view[data-view="${view}"]`)?.classList.add('active');
    document.getElementById('line-detail-view')?.classList.toggle('compact-view', view === 'compact');
}

function renderStatusOverview() {
    const total = DataLayer.stationCount();
    const closed = DataLayer.getClosedStations().length;
    const open = total - closed;
    const lines = DataLayer.lineCount();
    document.getElementById('status-metrics').innerHTML = `
        <div class="metric-card"><div class="metric-value" style="color:var(--primary-500)">${lines}</div><div class="metric-label">运营线路</div></div>
        <div class="metric-card"><div class="metric-value" style="color:var(--success-500)">${open}</div><div class="metric-label">正常站点</div></div>
        <div class="metric-card"><div class="metric-value" style="color:var(--danger-500)">${closed}</div><div class="metric-label">关闭站点</div></div>
        <div class="metric-card"><div class="metric-value" style="color:var(--warning-500)">${total}</div><div class="metric-label">唯一站点总数</div></div>
    `;
}

function renderClosedStations() {
    const closedStations = DataLayer.getClosedStations();
    document.getElementById('closed-count').textContent = closedStations.length;
    document.getElementById('closed-stations').innerHTML = closedStations.length
        ? closedStations.map(station => `<div class="closed-station-item">
            <div class="closed-station-info"><div class="closed-dot"></div><span class="closed-station-name">${escapeHtml(station.name)} (${escapeHtml(station.line)})</span></div>
            <button class="restore-btn" onclick="restoreStation(${station.id})">恢复</button>
        </div>`).join('')
        : '<div style="text-align:center;padding:30px;color:var(--text-tertiary)"><p>所有站点正常运营</p></div>';
}

function restoreStation(stationId) {
    if (DataLayer.setStationStatus(stationId, true)) {
        refreshOperationalViews();
        showToast('站点已恢复运营', 'success');
    }
}

function setStationStatus(isOpen) {
    const input = document.getElementById('toggle-station');
    const name = input.value.trim();
    if (!name) {
        showToast('请输入站点名称', 'warning');
        return;
    }
    const matches = DataLayer.getStationsByName(name);
    if (!matches.length) {
        showToast('未找到站点', 'danger');
        return;
    }
    matches.forEach(station => DataLayer.setStationStatus(station.id, isOpen));
    input.value = '';
    refreshOperationalViews();
    showToast(isOpen ? '站点已开启运营' : '站点已关闭', isOpen ? 'success' : 'warning');
}

function analyzeImpact() {
    const input = document.getElementById('analyze-station');
    const name = input.value.trim();
    const container = document.getElementById('analysis-result');
    if (!name) {
        showToast('请输入要分析的站点', 'warning');
        return;
    }
    const matches = DataLayer.getStationsByName(name);
    if (!matches.length) {
        container.innerHTML = '<p style="color:var(--text-tertiary)">未找到站点</p>';
        container.classList.add('show');
        return;
    }

    const target = matches[0];
    const affectedLines = new Set();
    if (target.line) affectedLines.add(target.line);
    DataLayer.getLinesForStation(target.name).forEach(line => affectedLines.add(line));

    const directlyAffected = [];
    const seen = new Set();
    (DataLayer.getAdjacency()[target.id] || []).forEach(edge => {
        if (edge.line === '换乘') return;
        if (!seen.has(edge.dest)) {
            seen.add(edge.dest);
            directlyAffected.push({ dest: edge.dest, line: edge.line });
        }
        if (edge.line) affectedLines.add(DataLayer.normalizeLineName(edge.line));
    });
    if (!directlyAffected.length) {
        (DataLayer.getAdjacency()[target.id] || []).forEach(edge => {
            if (!seen.has(edge.dest)) {
                seen.add(edge.dest);
                directlyAffected.push({ dest: edge.dest, line: edge.line });
            }
        });
    }
    directlyAffected.sort((a, b) => a.dest - b.dest);

    let level = '低影响';
    let reason = '影响范围局限于单侧或末端连接';
    let cls = 'low';
    if (DataLayer.getLinesForStation(target.name).length >= 2 || affectedLines.size >= 2 || directlyAffected.length >= 3) {
        level = '高影响';
        reason = '涉及多线路或影响相邻站点较多';
        cls = 'high';
    } else if (directlyAffected.length === 2) {
        level = '中影响';
        reason = '主要影响同线路双向相邻站点';
        cls = 'medium';
    }

    container.innerHTML = `
        <div class="impact-header">
            <div class="impact-title">${target.id} · ${escapeHtml(target.name)} (${escapeHtml(target.line)})</div>
            <span class="impact-badge ${cls}">${level}</span>
        </div>
        <div class="impact-details">
            <p><span class="label">假设状态：</span>关闭</p>
            <p><span class="label">判定依据：</span>${escapeHtml(reason)}</p>
            <p><span class="label">受影响线路：</span>${escapeHtml([...affectedLines].sort(DataLayer.compareLines).join(' / ') || '无')}</p>
            <p><span class="label">直接影响站点：</span></p>
            ${directlyAffected.length
                ? directlyAffected.map(item => {
                    const station = DataLayer.getStation(item.dest);
                    return `<p style="margin-left:12px">→ ${station ? `${escapeHtml(station.name)} (${escapeHtml(station.line)})` : item.dest}${item.line ? ` [连接线路: ${escapeHtml(item.line)}]` : ''}</p>`;
                }).join('')
                : '<p style="margin-left:12px;color:var(--text-muted)">无相邻站点记录</p>'}
        </div>`;
    container.classList.add('show');
}

async function importStatusFile(event) {
    const file = event.target.files?.[0];
    if (!file) return;
    try {
        const text = await file.text();
        const report = DataLayer.updateStatusFromCsvText(text);
        refreshOperationalViews();
        document.getElementById('status-import-hint').textContent = `导入完成：总行数 ${report.totalRows}，成功 ${report.updatedRows}，站点不存在 ${report.missingStationRows}，格式错误 ${report.invalidRows}。`;
        showToast('状态 CSV 导入完成', 'success');
    } catch (error) {
        document.getElementById('status-import-hint').textContent = `导入失败：${error.message}`;
        showToast('状态 CSV 导入失败', 'danger');
    } finally {
        event.target.value = '';
    }
}

function resetStationStates() {
    if (!DataLayer.resetToInitialState()) {
        showToast('未加载初始状态数据', 'warning');
        return;
    }
    document.getElementById('status-import-hint').textContent = '已恢复为 Station_init.CSV 中的初始运营状态。';
    refreshOperationalViews();
    showToast('已恢复初始状态', 'success');
}

function refreshOperationalViews() {
    renderDashboard();
    renderStatusOverview();
    renderClosedStations();
    const activeLine = document.getElementById('line-select')?.value;
    if (activeLine) showLineDetail(activeLine);
}

async function bootstrap() {
    try {
        await DataLayer.init();
        DataLayer.getAllLines().forEach(line => { LC[line] = DataLayer.getLineColor(line); });
        setupAutocomplete('start-station', 'start-dropdown');
        setupAutocomplete('end-station', 'end-dropdown');
        updateTime();
        renderDashboard();
        renderLineFilter();
        renderStatusOverview();
        renderClosedStations();
        document.getElementById('line-data-source').textContent = '线路数据来源：站点表 / 连边表 / 换乘时间表';
    } catch (error) {
        const openHint = window.location.protocol === 'file:'
            ? '请改为访问 http://127.0.0.1:8000/index.html，或使用本地静态服务器打开 frontend 目录。'
            : '请确认当前静态服务器的站点根目录包含 frontend/data 或可访问上级 data 目录。';
        document.body.innerHTML = `<div style="min-height:100vh;display:flex;align-items:center;justify-content:center;background:#0f172a;color:#f8fafc;padding:32px;text-align:center"><div><h1 style="font-size:28px;margin-bottom:12px">数据加载失败</h1><p style="color:#94a3b8">${escapeHtml(error.message)}</p><p style="margin-top:12px;color:#64748b">${escapeHtml(openHint)}</p></div></div>`;
    }
}

document.addEventListener('DOMContentLoaded', bootstrap);
