import { spawn } from 'node:child_process';

const proc = spawn('powershell.exe', [
  '-NoLogo', '-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass', '-File',
  'C:/Users/xuwen/.codex/plugins/cache/personal/feishu-docs/0.1.0/scripts/run-mcp.ps1',
], { stdio: ['pipe', 'pipe', 'pipe'] });

let buffer = '';
let initialized = false;
function send(message) {
  proc.stdin.write(`${JSON.stringify(message)}\n`);
}
function stop(error) {
  if (error) process.stderr.write(error);
  proc.kill();
  process.exit(error ? 1 : 0);
}
proc.stderr.on('data', data => process.stderr.write(data));
proc.stdout.on('data', data => {
  buffer += data.toString();
  for (;;) {
    const end = buffer.indexOf('\n');
    if (end < 0) return;
    const line = buffer.slice(0, end).trim();
    buffer = buffer.slice(end + 1);
    if (!line) continue;
    let message;
    try { message = JSON.parse(line); } catch { stop(`Unexpected MCP response: ${line}\n`); return; }
    if (message.id === 1) {
      send({ jsonrpc: '2.0', method: 'notifications/initialized', params: {} });
      send({ jsonrpc: '2.0', id: 2, method: 'tools/list', params: {} });
      initialized = true;
    } else if (initialized && message.id === 2) {
      process.stdout.write(JSON.stringify(message.result?.tools ?? message, null, 2));
      stop();
    }
  }
});
proc.on('error', error => stop(`${error.message}\n`));
send({ jsonrpc: '2.0', id: 1, method: 'initialize', params: { protocolVersion: '2025-11-25', capabilities: {}, clientInfo: { name: 'feishu-readonly-check', version: '1.0.0' } } });
