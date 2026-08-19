import { spawn } from 'node:child_process';

const proc = spawn('powershell.exe', [
  '-NoLogo', '-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass', '-File',
  'C:/Users/xuwen/plugins/feishu-docs/scripts/run-mcp.ps1',
], { stdio: ['pipe', 'pipe', 'pipe'], windowsHide: true });

let buffer = '';
let stage = 'initialize';
const timer = setTimeout(() => finish('Timed out waiting for MCP response.\n', 1), 45000);

function send(message) { proc.stdin.write(`${JSON.stringify(message)}\n`); }
function finish(error = '', code = 0) {
  clearTimeout(timer);
  if (error) process.stderr.write(error);
  try { proc.kill(); } catch {}
  process.exit(code);
}

proc.stderr.on('data', data => process.stderr.write(`[mcp stderr] ${data}`));
proc.stdout.on('data', data => {
  const chunk = data.toString();
  process.stderr.write(`[mcp stdout bytes=${Buffer.byteLength(chunk)}]\n`);
  buffer += chunk;
  for (;;) {
    const end = buffer.indexOf('\n');
    if (end < 0) return;
    const line = buffer.slice(0, end).replace(/\r$/, '');
    buffer = buffer.slice(end + 1);
    if (!line.trim()) continue;
    let message;
    try { message = JSON.parse(line); }
    catch { process.stderr.write(`[non-json stdout] ${line}\n`); continue; }
    if (message.id === 1) {
      stage = 'tools/list';
      send({ jsonrpc: '2.0', method: 'notifications/initialized', params: {} });
      send({ jsonrpc: '2.0', id: 2, method: 'tools/list', params: {} });
    } else if (message.id === 2) {
      process.stdout.write(JSON.stringify(message, null, 2));
      finish();
    } else {
      process.stderr.write(`[other message] ${JSON.stringify(message)}\n`);
    }
  }
});
proc.on('error', error => finish(`${error.stack ?? error.message}\n`, 1));
proc.on('exit', (code, signal) => {
  if (code !== null && code !== 0) finish(`MCP exited code=${code}, signal=${signal}, stage=${stage}\n`, 1);
});

send({ jsonrpc: '2.0', id: 1, method: 'initialize', params: { protocolVersion: '2025-03-26', capabilities: {}, clientInfo: { name: 'feishu-readonly-check', version: '1.0.0' } } });
