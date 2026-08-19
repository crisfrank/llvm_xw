import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { writeFileSync } from 'node:fs';

const resultPath = 'C:/Users/xuwen/AppData/Local/Codex/feishu-docs/screenshot-audit-final.json';
const spaceId = '7656745550775209160';
const targets = [
  { title: 'LLVM开发' }, { title: '项目构建' }, { title: '开发参考手册' }, { title: '新增某个指令' }, { title: 'TIPS' },
  { title: '增加kernel printf打印' }, { title: '新增XIA后端' }, { prefix: 'ControlCode_测试维度_飞书思' },
  { title: 'AI芯片相关' }, { title: '芯片制造流程' }, { title: '硬件执行指令流程' }, { prefix: '设计方案总览-轻量级日志/产物' },
  { title: '设计方案总览-RegCal' }, { title: '草稿' }, { title: '思维导图' },
];

const proc = spawn('powershell.exe', [
  '-NoLogo', '-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass', '-File',
  'C:/Users/xuwen/plugins/feishu-docs/scripts/run-mcp.ps1',
], { stdio: ['pipe', 'pipe', 'pipe'], windowsHide: true });
const rl = createInterface({ input: proc.stdout });
const waiting = new Map();
let nextId = 1;

rl.on('line', line => {
  let message;
  try { message = JSON.parse(line); } catch { return; }
  const waiter = waiting.get(message.id);
  if (waiter) { waiting.delete(message.id); waiter.resolve(message); }
});

function request(method, params) {
  return new Promise((resolve, reject) => {
    const id = nextId++;
    const timeout = setTimeout(() => { waiting.delete(id); reject(new Error(`timeout: ${method}`)); }, 30000);
    waiting.set(id, { resolve: value => { clearTimeout(timeout); resolve(value); }, reject });
    proc.stdin.write(JSON.stringify({ jsonrpc: '2.0', id, method, params }) + '\n');
  });
}
function notify(method, params) { proc.stdin.write(JSON.stringify({ jsonrpc: '2.0', method, params }) + '\n'); }
function parse(message) {
  const text = (message.result?.content ?? []).map(x => x.text ?? '').join('\n');
  try { return JSON.parse(text); } catch { return { raw: text }; }
}
function titleOf(value) { return value?.title ?? value?.name ?? ''; }
function tokenOf(value) { return value?.obj_token ?? value?.objToken ?? value?.token; }
function typeOf(value) {
  const type = value?.obj_type ?? value?.objType ?? value?.type;
  if (type === 8 || type === '8') return 'docx';
  if (type === 4 || type === '4') return 'mindnote';
  if (type === 3 || type === '3') return 'sheet';
  if (type === 6 || type === '6') return 'bitable';
  return typeof type === 'string' ? type : 'docx';
}

try {
  await request('initialize', { protocolVersion: '2025-03-26', capabilities: {}, clientInfo: { name: 'feishu-screenshot-audit', version: '1.0.0' } });
  notify('notifications/initialized', {});
  const listed = await request('tools/list', {});
  const tools = listed.result?.tools ?? [];
  const searchTool = tools.find(t => /wiki.*node.*search/i.test(t.name));
  const authTool = tools.find(t => /drive.*permission.*auth/i.test(t.name));
  if (!searchTool || !authTool) throw new Error('Required audit tools are unavailable');

  const results = [];
  for (let index = 0; index < targets.length; index++) {
    const target = targets[index];
    const searched = await request('tools/call', { name: searchTool.name, arguments: {
      data: { query: target.title ?? target.prefix, space_id: spaceId }, params: { page_size: 50 }, useUAT: true,
    } });
    const searchValue = parse(searched);
    const items = searchValue?.items ?? searchValue?.data?.items ?? [];
    const item = items.find(x => target.title ? titleOf(x) === target.title : titleOf(x).startsWith(target.prefix)) ?? (items.length === 1 ? items[0] : null);
    if (!item) { results.push({ index, target, status: 'not_found', matches: items.map(titleOf) }); continue; }
    const token = tokenOf(item), type = typeOf(item);
    const check = async (action, useUAT) => parse(await request('tools/call', { name: authTool.name, arguments: { path: { token }, params: { type, action }, useUAT } }));
    const userView = await check('view', true);
    const userEdit = await check('edit', true);
    const appView = await check('view', false);
    const appEdit = await check('edit', false);
    results.push({ index, target, title: titleOf(item), nodeId: item.node_id, token, type,
      user: { view: userView.auth_result ?? null, edit: userEdit.auth_result ?? null },
      application: { view: appView.auth_result ?? null, edit: appEdit.auth_result ?? null },
      raw: { userView, userEdit, appView, appEdit },
    });
  }
  writeFileSync(resultPath, JSON.stringify({ results, toolNames: tools.map(t => t.name) }, null, 2), 'utf8');
  proc.kill();
  process.exit(0);
} catch (error) {
  writeFileSync(resultPath, JSON.stringify({ error: error.stack ?? error.message }, null, 2), 'utf8');
  try { proc.kill(); } catch {}
  process.exit(1);
}
