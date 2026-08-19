import { Client } from 'file:///C:/Users/xuwen/.codex/plugins/cache/personal/feishu-docs/0.1.0/node_modules/.pnpm/@modelcontextprotocol+sdk@1.30.0_zod@4.4.3/node_modules/@modelcontextprotocol/sdk/dist/esm/client/index.js';
import { StdioClientTransport } from 'file:///C:/Users/xuwen/.codex/plugins/cache/personal/feishu-docs/0.1.0/node_modules/.pnpm/@modelcontextprotocol+sdk@1.30.0_zod@4.4.3/node_modules/@modelcontextprotocol/sdk/dist/esm/client/stdio.js';

const transport = new StdioClientTransport({
  command: 'powershell.exe',
  args: ['-NoLogo', '-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass', '-File', 'C:/Users/xuwen/.codex/plugins/cache/personal/feishu-docs/0.1.0/scripts/run-mcp.ps1'],
});
const client = new Client({ name: 'feishu-readonly-permission-check', version: '1.0.0' }, { capabilities: {} });
await client.connect(transport);
const result = await client.listTools();
process.stdout.write(JSON.stringify(result.tools.map(({ name, description, inputSchema }) => ({ name, description, inputSchema })), null, 2));
await client.close();
