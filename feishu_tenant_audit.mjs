import { spawn } from 'node:child_process';
import { writeFileSync } from 'node:fs';

const resultPath = 'C:/Users/xuwen/AppData/Local/Codex/feishu-docs/tenant-audit-result.json';
const documentToken = 'UN18diUY6oPLe9xq3XKcdYkInNb';
const proc = spawn('powershell.exe', ['-NoLogo','-NoProfile','-NonInteractive','-ExecutionPolicy','Bypass','-File','//wsl.localhost/Ubuntu-24.04/home/xuwen/projects/llvm-xw/feishu-tenant-audit-mcp.ps1'], {stdio:['pipe','pipe','pipe'],windowsHide:true});
let buffer = '', tools = [], scopeResponse, viewResponse;
const send = value => proc.stdin.write(JSON.stringify(value) + '\n');
function done(value, code = 0) { clearTimeout(timer); writeFileSync(resultPath, JSON.stringify(value,null,2),'utf8'); try{proc.kill()}catch{} process.exit(code); }
const timer = setTimeout(()=>done({error:'timeout'},1),60000);
proc.stderr.on('data',()=>{});
proc.stdout.on('data',data=>{buffer+=data.toString();for(;;){const end=buffer.indexOf('\n');if(end<0)return;const line=buffer.slice(0,end).replace(/\r$/,'');buffer=buffer.slice(end+1);if(!line.trim())continue;let msg;try{msg=JSON.parse(line)}catch{continue}
if(msg.id===1){send({jsonrpc:'2.0',method:'notifications/initialized',params:{}});send({jsonrpc:'2.0',id:2,method:'tools/list',params:{}})}
else if(msg.id===2){tools=msg.result?.tools??[];const s=tools.find(t=>/application.*scope.*list/i.test(t.name)),a=tools.find(t=>/drive.*permission.*auth/i.test(t.name));if(!s||!a)done({error:'tools unavailable',tools},1);send({jsonrpc:'2.0',id:3,method:'tools/call',params:{name:s.name,arguments:{}}})}
else if(msg.id===3){scopeResponse=msg;const a=tools.find(t=>/drive.*permission.*auth/i.test(t.name));send({jsonrpc:'2.0',id:4,method:'tools/call',params:{name:a.name,arguments:{path:{token:documentToken},params:{type:'docx',action:'view'},useUAT:false}}})}
else if(msg.id===4){viewResponse=msg;const a=tools.find(t=>/drive.*permission.*auth/i.test(t.name));send({jsonrpc:'2.0',id:5,method:'tools/call',params:{name:a.name,arguments:{path:{token:documentToken},params:{type:'docx',action:'edit'},useUAT:false}}})}
else if(msg.id===5){done({applicationScopes:scopeResponse,resourceView:viewResponse,resourceEdit:msg,toolNames:tools.map(t=>t.name)},0)}}});
proc.on('error',e=>done({error:e.stack??e.message},1));
send({jsonrpc:'2.0',id:1,method:'initialize',params:{protocolVersion:'2025-03-26',capabilities:{},clientInfo:{name:'feishu-tenant-audit',version:'1.0.0'}}});
