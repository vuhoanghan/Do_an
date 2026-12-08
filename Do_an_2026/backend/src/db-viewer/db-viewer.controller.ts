import { Controller, Get, Header, Query, BadRequestException } from '@nestjs/common';
import { PrismaService } from '../prisma/prisma.service';

const ALLOWED_TABLES = [
  'SensorData',
  'WeatherData',
  'Predictions',
  'GrowthStage',
  'PumpState',
  'User',
] as const;

type TableName = (typeof ALLOWED_TABLES)[number];

@Controller('db-viewer')
export class DbViewerController {
  constructor(private readonly prisma: PrismaService) {}

  @Get('api/tables')
  async getTableCounts() {
    const [sensorData, weatherData, predictions, growthStage, pumpState, user] =
      await Promise.all([
        this.prisma.sensorData.count(),
        this.prisma.weatherData.count(),
        this.prisma.predictions.count(),
        this.prisma.growthStage.count(),
        this.prisma.pumpState.count(),
        this.prisma.user.count(),
      ]);

    return [
      { name: 'SensorData', count: sensorData },
      { name: 'WeatherData', count: weatherData },
      { name: 'Predictions', count: predictions },
      { name: 'GrowthStage', count: growthStage },
      { name: 'PumpState', count: pumpState },
      { name: 'User', count: user },
    ];
  }

  @Get('api/data')
  async getTableData(
    @Query('table') table: string = 'SensorData',
    @Query('take') takeStr: string = '100',
    @Query('skip') skipStr: string = '0',
  ) {
    if (!ALLOWED_TABLES.includes(table as TableName)) {
      throw new BadRequestException(`Invalid table: ${table}`);
    }

    const take = Math.min(Math.max(parseInt(takeStr, 10) || 100, 1), 500);
    const skip = Math.max(parseInt(skipStr, 10) || 0, 0);

    let total = 0;
    let rows: Record<string, any>[] = [];

    switch (table as TableName) {
      case 'SensorData':
        [total, rows] = await Promise.all([
          this.prisma.sensorData.count(),
          this.prisma.sensorData.findMany({
            orderBy: { timestamp: 'desc' },
            take,
            skip,
          }),
        ]);
        break;
      case 'WeatherData':
        [total, rows] = await Promise.all([
          this.prisma.weatherData.count(),
          this.prisma.weatherData.findMany({
            orderBy: { date: 'desc' },
            take,
            skip,
          }),
        ]);
        break;
      case 'Predictions':
        [total, rows] = await Promise.all([
          this.prisma.predictions.count(),
          this.prisma.predictions.findMany({
            orderBy: { forecastDate: 'desc' },
            take,
            skip,
          }),
        ]);
        break;
      case 'GrowthStage':
        [total, rows] = await Promise.all([
          this.prisma.growthStage.count(),
          this.prisma.growthStage.findMany({
            orderBy: { createdAt: 'desc' },
            take,
            skip,
          }),
        ]);
        break;
      case 'PumpState':
        [total, rows] = await Promise.all([
          this.prisma.pumpState.count(),
          this.prisma.pumpState.findMany({
            orderBy: { id: 'asc' },
            take,
            skip,
          }),
        ]);
        break;
      case 'User': {
        const [count, users] = await Promise.all([
          this.prisma.user.count(),
          this.prisma.user.findMany({
            orderBy: { createdAt: 'desc' },
            take,
            skip,
          }),
        ]);
        total = count;
        rows = users.map((u) => ({
          ...u,
          password: '••••••••',
        }));
        break;
      }
    }

    return { table, total, take, skip, rows };
  }

  @Get()
  @Header('Content-Type', 'text/html; charset=utf-8')
  getViewerPage(): string {
    return `<!DOCTYPE html>
<html lang="vi">
<head>
  <meta charset="UTF-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1.0" />
  <title>AgriSmart Database Viewer</title>
  <style>
    * { box-sizing: border-box; margin: 0; padding: 0; }
    body {
      font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif;
      background: #f8fafc;
      color: #1e293b;
      font-size: 13px;
    }
    .tabs {
      display: flex;
      align-items: center;
      gap: 2px;
      background: #f1f5f9;
      border-bottom: 1px solid #e2e8f0;
      padding: 6px 12px 0;
      overflow-x: auto;
    }
    .tab {
      display: inline-flex;
      align-items: center;
      gap: 6px;
      padding: 8px 14px;
      border: 1px solid transparent;
      border-bottom: none;
      border-radius: 6px 6px 0 0;
      background: transparent;
      color: #475569;
      cursor: pointer;
      font-size: 13px;
      font-weight: 500;
      white-space: nowrap;
    }
    .tab:hover { background: #e2e8f0; color: #0f172a; }
    .tab.active {
      background: #ffffff;
      color: #0f172a;
      border-color: #e2e8f0;
      font-weight: 600;
      position: relative;
      top: 1px;
    }
    .badge {
      background: #e2e8f0;
      color: #334155;
      border-radius: 999px;
      padding: 1px 7px;
      font-size: 11px;
      font-weight: 600;
    }
    .tab.active .badge { background: #dbeafe; color: #1d4ed8; }
    .toolbar {
      display: flex;
      flex-wrap: wrap;
      align-items: center;
      justify-content: space-between;
      gap: 10px;
      padding: 10px 14px;
      background: #ffffff;
      border-bottom: 1px solid #e2e8f0;
    }
    .toolbar-left, .toolbar-right {
      display: flex;
      align-items: center;
      gap: 8px;
      flex-wrap: wrap;
    }
    button.btn {
      padding: 5px 11px;
      border: 1px solid #cbd5e1;
      border-radius: 5px;
      background: #ffffff;
      color: #1e293b;
      cursor: pointer;
      font-size: 12px;
      font-weight: 500;
    }
    button.btn:hover:not(:disabled) { background: #f1f5f9; }
    button.btn:disabled { opacity: 0.45; cursor: not-allowed; }
    .pill {
      display: inline-flex;
      align-items: center;
      gap: 5px;
      padding: 4px 10px;
      border-radius: 5px;
      background: #f1f5f9;
      color: #334155;
      font-size: 12px;
      font-weight: 500;
    }
    input.search {
      padding: 5px 10px;
      border: 1px solid #cbd5e1;
      border-radius: 5px;
      font-size: 12px;
      width: 210px;
      outline: none;
    }
    input.search:focus { border-color: #3b82f6; }
    .table-wrap {
      width: 100%;
      overflow: auto;
      height: calc(100vh - 88px);
      background: #ffffff;
    }
    table {
      width: 100%;
      border-collapse: collapse;
      text-align: left;
    }
    thead th {
      position: sticky;
      top: 0;
      background: #f8fafc;
      color: #334155;
      font-weight: 600;
      padding: 9px 12px;
      border-bottom: 1px solid #e2e8f0;
      border-right: 1px solid #f1f5f9;
      white-space: nowrap;
      z-index: 1;
    }
    tbody td {
      padding: 7px 12px;
      border-bottom: 1px solid #f1f5f9;
      border-right: 1px solid #f8fafc;
      white-space: nowrap;
      max-width: 280px;
      overflow: hidden;
      text-overflow: ellipsis;
      font-family: ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
      font-size: 12px;
    }
    tbody tr:hover { background: #f8fafc; }
    .null-val { color: #94a3b8; font-style: italic; }
    .bool-true { color: #16a34a; font-weight: 600; }
    .bool-false { color: #dc2626; font-weight: 600; }
    .status {
      padding: 32px;
      text-align: center;
      color: #64748b;
      font-size: 14px;
    }
    .error { color: #dc2626; }
  </style>
</head>
<body>
  <div class="tabs" id="tabs"></div>
  <div class="toolbar">
    <div class="toolbar-left">
      <button class="btn" id="refreshBtn" onclick="loadAll()">↻ Refresh</button>
      <span class="pill" id="showingInfo">Showing 0 of 0</span>
      <input class="search" id="searchInput" type="text" placeholder="Lọc nhanh trong trang hiện tại..." oninput="renderTable()" />
      <label class="pill" style="cursor:pointer;">
        <input type="checkbox" id="autoRefresh" onchange="toggleAutoRefresh()" />
        Tự làm mới (10s)
      </label>
    </div>
    <div class="toolbar-right">
      <button class="btn" id="prevBtn" onclick="changePage(-1)">← Trước</button>
      <span class="pill" id="pageInfo">Trang 1</span>
      <button class="btn" id="nextBtn" onclick="changePage(1)">Sau →</button>
    </div>
  </div>
  <div class="table-wrap" id="tableWrap">
    <div class="status">Đang tải dữ liệu...</div>
  </div>

  <script>
    const TABLES = ['SensorData', 'WeatherData', 'Predictions', 'GrowthStage', 'PumpState', 'User'];
    let activeTable = 'SensorData';
    let tableCounts = {};
    let currentRows = [];
    let totalRows = 0;
    let take = 100;
    let skip = 0;
    let autoTimer = null;

    function renderTabs() {
      const container = document.getElementById('tabs');
      container.innerHTML = TABLES.map((t) => {
        const count = tableCounts[t] ?? '…';
        const cls = t === activeTable ? 'tab active' : 'tab';
        return '<button class="' + cls + '" onclick="selectTable(\\'' + t + '\\')">' +
               t + ' <span class="badge">' + count + '</span></button>';
      }).join('');
    }

    function selectTable(name) {
      activeTable = name;
      skip = 0;
      document.getElementById('searchInput').value = '';
      renderTabs();
      loadData();
    }

    function changePage(dir) {
      const nextSkip = skip + dir * take;
      if (nextSkip < 0 || nextSkip >= totalRows) return;
      skip = nextSkip;
      loadData();
    }

    function toggleAutoRefresh() {
      if (autoTimer) { clearInterval(autoTimer); autoTimer = null; }
      if (document.getElementById('autoRefresh').checked) {
        autoTimer = setInterval(loadAll, 10000);
      }
    }

    function escapeHtml(str) {
      return String(str)
        .replace(/&/g, '&amp;')
        .replace(/</g, '&lt;')
        .replace(/>/g, '&gt;')
        .replace(/"/g, '&quot;');
    }

    function formatCell(val) {
      if (val === null || val === undefined) return '<span class="null-val">null</span>';
      if (typeof val === 'boolean') {
        return val ? '<span class="bool-true">true</span>' : '<span class="bool-false">false</span>';
      }
      if (typeof val === 'number') {
        return Number.isInteger(val) ? String(val) : Number(val.toFixed(4)).toString();
      }
      return escapeHtml(val);
    }

    function renderTable() {
      const wrap = document.getElementById('tableWrap');
      const q = document.getElementById('searchInput').value.trim().toLowerCase();
      const filtered = q
        ? currentRows.filter((row) =>
            Object.values(row).some((v) => String(v ?? '').toLowerCase().includes(q))
          )
        : currentRows;

      if (!filtered.length) {
        wrap.innerHTML = '<div class="status">Không có dữ liệu trong bảng ' + activeTable + '.</div>';
        return;
      }

      const cols = Object.keys(filtered[0]);
      let html = '<table><thead><tr><th>#</th>' +
        cols.map((c) => '<th>' + escapeHtml(c) + '</th>').join('') +
        '</tr></thead><tbody>';

      filtered.forEach((row, idx) => {
        html += '<tr><td>' + (skip + idx + 1) + '</td>' +
          cols.map((c) => '<td title="' + escapeHtml(row[c] ?? '') + '">' + formatCell(row[c]) + '</td>').join('') +
          '</tr>';
      });
      html += '</tbody></table>';
      wrap.innerHTML = html;
    }

    async function loadCounts() {
      const res = await fetch('/db-viewer/api/tables');
      if (!res.ok) throw new Error('HTTP ' + res.status);
      const data = await res.json();
      data.forEach((item) => { tableCounts[item.name] = item.count; });
      renderTabs();
    }

    async function loadData() {
      const wrap = document.getElementById('tableWrap');
      try {
        const res = await fetch('/db-viewer/api/data?table=' + encodeURIComponent(activeTable) + '&take=' + take + '&skip=' + skip);
        if (!res.ok) throw new Error('HTTP ' + res.status);
        const data = await res.json();
        currentRows = data.rows || [];
        totalRows = data.total || 0;
        tableCounts[activeTable] = totalRows;
        renderTabs();

        const start = totalRows === 0 ? 0 : skip + 1;
        const end = Math.min(skip + currentRows.length, totalRows);
        document.getElementById('showingInfo').textContent = 'Showing ' + start + '–' + end + ' of ' + totalRows;
        const page = Math.floor(skip / take) + 1;
        const totalPages = Math.max(1, Math.ceil(totalRows / take));
        document.getElementById('pageInfo').textContent = 'Trang ' + page + ' / ' + totalPages;
        document.getElementById('prevBtn').disabled = skip <= 0;
        document.getElementById('nextBtn').disabled = skip + take >= totalRows;

        renderTable();
      } catch (err) {
        wrap.innerHTML = '<div class="status error">Lỗi tải dữ liệu: ' + escapeHtml(err.message) + '</div>';
      }
    }

    async function loadAll() {
      try {
        await Promise.all([loadCounts(), loadData()]);
      } catch (err) {
        document.getElementById('tableWrap').innerHTML =
          '<div class="status error">Không kết nối được server: ' + escapeHtml(err.message) + '</div>';
      }
    }

    renderTabs();
    loadAll();
  </script>
</body>
</html>`;
  }
}
