import { spawn } from 'node:child_process';

const wikiToken = 'FlNNwt0V0iaU8WkONrNc7wKqnLc';
const proc = spawn('powershell.exe', [
  '-NoLogo', '-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass', '-File',
  'C:/Users/xuwen/plugins/feishu-docs/scripts/run-mcp.ps1',
], { stdio: ['pipe', 'pipe', 'pipe'], windowsHide: true });

let buffer = '';
let tools = [];
let node;
const timer = setTimeout(() => finish('Timed out waiting for Feishu MCP response.\n', 1), 60000);

function send(message) { proc.stdin.write(`${JSON.stringify(message)}\n`); }
function finish(error = '', code = 0) {
  clearTimeout(timer);
  if (error) process.stderr.write(error);
  try { proc.kill(); } catch {}
  process.exitCode = code;
}
function output(value) {
  const text = JSON.stringify(value, null, 2);
  process.stdout.write(text, () => finish());
}
function toolName(pattern) {
  return tools.find(t => pattern.test(t.name))?.name;
}

proc.stderr.on('data', data => process.stderr.write(data));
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
      const wikiTool = toolName(/wiki.*space.*get.*node/i);
      if (!wikiTool) return output({ error: 'Wiki node tool unavailable', tools });
      send({ jsonrpc: '2.0', id: 3, method: 'tools/call', params: { name: wikiTool, arguments: { path: { token: wikiToken } } } });
      continue;
    }
    if (message.id === 3) {
      if (message.error || message.result?.isError) return output({ stage: 'wiki', response: message, tools });
      const combined = (message.result?.content ?? []).map(x => x.text ?? '').join('\n');
      try { node = JSON.parse(combined); } catch { node = { raw: combined }; }
      const documentToken = node?.data?.node?.obj_token ?? node?.data?.node?.objToken ?? node?.node?.obj_token ?? node?.obj_token;
      const objectType = node?.data?.node?.obj_type ?? node?.data?.node?.objType ?? node?.node?.obj_type ?? node?.obj_type;
      if (!documentToken) return output({ stage: 'wiki', response: message, parsed: node, tools });
      const rawTool = toolName(/docx.*document.*raw.*content/i);
      if (!rawTool) return output({ error: 'Raw document content tool unavailable', wiki: node, tools });
      send({ jsonrpc: '2.0', id: 4, method: 'tools/call', params: { name: rawTool, arguments: { path: { document_id: documentToken } } } });
      continue;
    }
    if (message.id === 4) output({ wiki: node, document: message, toolNames: tools.map(t => t.name) });
  }
});
proc.on('error', error => finish(`${error.stack ?? error.message}\n`, 1));
send({ jsonrpc: '2.0', id: 1, method: 'initialize', params: { protocolVersion: '2025-03-26', capabilities: {}, clientInfo: { name: 'feishu-readonly-check', version: '1.0.0' } } });
