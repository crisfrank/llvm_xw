const Module = require('node:module');
const { spawnSync } = require('node:child_process');
const bridgePath = 'C:/Users/xuwen/plugins/feishu-docs/scripts/keytar-bridge.ps1';
const originalLoad = Module._load;
function bridge(action, service, account) {
  const result = spawnSync('powershell.exe',['-NoLogo','-NoProfile','-NonInteractive','-ExecutionPolicy','Bypass','-File',bridgePath,'-Action',action,'-Service',service,'-Account',account],{encoding:'utf8',windowsHide:true});
  if(result.status!==0) throw new Error((result.stderr||result.stdout||'').trim());
  return (result.stdout||'').replace(/\r?\n$/,'');
}
Module._load=function(request,parent,isMain){
  if(request==='keytar') return {getPassword:async(s,a)=>bridge('Get',s,a)||null,setPassword:async()=>{throw new Error('read-only audit')},deletePassword:async()=>{throw new Error('read-only audit')},findPassword:async s=>bridge('Find',s,'')||null,findCredentials:async()=>[]};
  return originalLoad.call(this,request,parent,isMain);
};
const {storageManager}=require('C:/Users/xuwen/plugins/feishu-docs/node_modules/.pnpm/@larksuiteoapi+lark-mcp@0.5.1_zod@4.4.3/node_modules/@larksuiteoapi/lark-mcp/dist/auth/utils/storage-manager.js');
(async()=>{const data=await storageManager.loadStorageData();const appId='cli_aae19b42b078dbfc';const key=data.localTokens?.[appId];const record=key?data.tokens?.[key]:undefined;const safe={appId,hasActiveUserToken:Boolean(key&&record),scopes:record?.scopes??record?.scope??record?.extra?.scope??null,expiresAt:record?.expiresAt??null};process.stdout.write(JSON.stringify(safe,null,2))})().catch(e=>{process.stderr.write(e.stack||String(e));process.exit(1)});
