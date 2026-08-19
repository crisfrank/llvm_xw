const Module = require('node:module');
const path = require('node:path');
const { spawnSync } = require('node:child_process');

const bridgePath = 'C:/Users/xuwen/plugins/feishu-docs/scripts/keytar-bridge.ps1';
const originalLoad = Module._load;
function bridge(action, service, account) {
  const result = spawnSync('powershell.exe', ['-NoLogo','-NoProfile','-NonInteractive','-ExecutionPolicy','Bypass','-File',bridgePath,'-Action',action,'-Service',service,'-Account',account], {encoding:'utf8',windowsHide:true});
  if (result.status !== 0) throw new Error((result.stderr || result.stdout || '').trim());
  return (result.stdout || '').replace(/\r?\n$/, '');
}
Module._load = function(request, parent, isMain) {
  if (request === 'keytar') return {
    getPassword: async (service, account) => bridge('Get', service, account) || null,
    setPassword: async () => { throw new Error('read-only audit'); },
    deletePassword: async () => { throw new Error('read-only audit'); },
    findPassword: async service => bridge('Find', service, '') || null,
    findCredentials: async () => [],
  };
  return originalLoad.call(this, request, parent, isMain);
};

const storePath = 'C:/Users/xuwen/plugins/feishu-docs/node_modules/.pnpm/@larksuiteoapi+lark-mcp@0.5.1_zod@4.4.3/node_modules/@larksuiteoapi/lark-mcp/dist/auth/utils/storage-manager.js';
const { storageManager } = require(storePath);
(async () => {
  const data = await storageManager.loadStorageData();
  const appId = 'cli_aae19b42b078dbfc';
  const activeTokenKey = data.localTokens?.[appId];
  const record = activeTokenKey ? data.tokens?.[activeTokenKey] : undefined;
  const safe = {
    appId,
    hasActiveUserToken: Boolean(activeTokenKey && record),
    scope: record?.scope ?? record?.extra?.scope ?? null,
    expiresAt: record?.expiresAt ?? null,
    recordFields: record ? Object.keys(record).filter(k => !/token|secret|code/i.test(k)) : [],
  };
  process.stdout.write(JSON.stringify(safe, null, 2));
})().catch(error => { process.stderr.write(error.stack || String(error)); process.exit(1); });
