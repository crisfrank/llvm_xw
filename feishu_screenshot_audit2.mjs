import { spawn } from 'node:child_process';
import { writeFileSync } from 'node:fs';

const resultPath = 'C:/Users/xuwen/AppData/Local/Codex/feishu-docs/screenshot-audit-result.json';
const spaceId = '7656745550775209160';
const targets = [
  { title: '项目构建' }, { title: '开发参考手册' }, { title: '新增某个指令' }, { title: 'TIPS' },
  { title: '增加kernel printf打印' }, { title: '新增XIA后端' }, { prefix: 'ControlCode_测试维度_飞书思' },
  { title: '芯片制造流程' }, { title: '硬件执行指令流程' }, { prefix: '设计方案总览-轻量级日志/产物' },
  { title: '设计方案总览-RegCal' }, { title: '思维导图' },
];
const proc = spawn('powershell.exe', [
  '-NoLogo', '-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass', '-File',
  'C:/Users/xuwen/plugins/feishu-docs/scripts/run-mcp.ps1',
], { stdio: ['pipe', 'pipe', 'pipe'], windowsHide: true });

let buffer = '';
let tools = [];
let nextId = 10;
const pending = new Map();
const searches = {};
const audits = [];
const send = value => proc.stdin.write(JSON.stringify(value) + '\n');
const timer = setTimeout(() => done({ error: 'timeout', searches, audits }, 1), 120000);

function done(value, code = 0) {
  clearTimeout(timer);
  writeFileSync(resultPath, JSON.stringify(value, null, 2), 'utf8');
  try { proc.kill(); } catch {}
  process.exit(code);
}
function parseMessage(message) {
  const text = (message.result?.content ?? []).map(x => x.text ?? '').join('\n');
  try { return JSON.parse(text); } catch { return { raw: text }; }
}
function call(name, args, meta) {
  const id = nextId++;
  pending.set(id, meta);
  send({ jsonrpc: '2.0', id, method: 'tools/call', params: { name, arguments: args } });
}
function itemsOf(value) { return value?.items ?? value?.data?.items ?? value?.nodes ?? value?.data?.nodes ?? []; }
function titleOf(value) { return value?.title ?? value?.name ?? ''; }
function tokenOf(value) { return value?.obj_token ?? value?.objToken ?? value?.token ?? value?.document_token; }
function typeOf(value) { return value?.obj_type ?? value?.objType ?? value?.type ?? 'docx'; }
function maybeFinish() {
  if (audits.length === targets.length && pending.size === 0) {
    done({ targets, searches, audits, toolNames: tools.map(t => t.name) });
  }
}

proc.stderr.on('data', () => {});
proc.stdout.on('data', data => {
  buffer += data.toString();
  for (;;) {
    const end = buffer.indexOf('\n');
    if (end < 0) return;
    const line = buffer.slice(0, end).replace(/\r$/, '');
    buffer = buffer.slice(end + 1);
    if (!line.trim()) continue;
    let message;
    try { message = JSON.parse(line); } catch { continue; }

    if (message.id === 1) {
      send({ jsonrpc: '2.0', method: 'notifications/initialized', params: {} });
      send({ jsonrpc: '2.0', id: 2, method: 'tools/list', params: {} });
      continue;
    }
    if (message.id === 2) {
      tools = message.result?.tools ?? [];
      const searchTool = tools.find(t => /wiki.*node.*search/i.test(t.name));
      if (!searchTool) done({ error: 'search tool unavailable', toolNames: tools.map(t => t.name) }, 1);
      targets.forEach((target, index) => call(searchTool.name, {
        data: { query: target.title ?? target.prefix, space_id: spaceId }, params: { page_size: 50 }, useUAT: true,
      }, { kind: 'search', index }));
      continue;
    }

    const meta = pending.get(message.id);
    if (!meta) continue;
    pending.delete(message.id);

    if (meta.kind === 'search') {
      const parsed = parseMessage(message);
      const items = itemsOf(parsed);
      const target = targets[meta.index];
      searches[meta.index] = { query: target.title ?? target.prefix, response: parsed };
      const exact = items.find(x => target.title ? titleOf(x) === target.title : titleOf(x).startsWith(target.prefix));
      const candidate = exact ?? (items.length === 1 ? items[0] : null);
      if (!candidate) {
        audits.push({ index: meta.index, target, status: 'not_found', matches: items.map(x => ({ title: titleOf(x), token: tokenOf(x), type: typeOf(x) })) });
        maybeFinish();
        continue;
      }
      const authTool = tools.find(t => /drive.*permission.*auth/i.test(t.name));
      const token = tokenOf(candidate), type = typeOf(candidate);
      call(authTool.name, { path: { token }, params: { type, action: 'view' }, useUAT: true }, { kind: 'view', index: meta.index, target, candidate, token, type });
      continue;
    }
    if (meta.kind === 'view') {
      const authTool = tools.find(t => /drive.*permission.*auth/i.test(t.name));
      call(authTool.name, { path: { token: meta.token }, params: { type: meta.type, action: 'edit' }, useUAT: true }, { ...meta, kind: 'edit', view: parseMessage(message) });
      continue;
    }
    if (meta.kind === 'edit') {
      audits.push({ index: meta.index, target: meta.target, title: titleOf(meta.candidate), token: meta.token, type: meta.type, view: meta.view, edit: parseMessage(message) });
      maybeFinish();
    }
  }
});
proc.on('error', error => done({ error: error.stack ?? error.message, searches, audits }, 1));
send({ jsonrpc: '2.0', id: 1, method: 'initialize', params: { protocolVersion: '2025-03-26', capabilities: {}, clientInfo: { name: 'feishu-screenshot-audit', version: '1.0.0' } } });
