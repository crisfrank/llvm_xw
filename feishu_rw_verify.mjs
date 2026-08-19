import { spawn } from 'node:child_process';
import { writeFileSync } from 'node:fs';
const resultPath='C:/Users/xuwen/AppData/Local/Codex/feishu-docs/rw-verify-result.json';
const documentToken='UN18diUY6oPLe9xq3XKcdYkInNb';
const proc=spawn('powershell.exe',['-NoLogo','-NoProfile','-NonInteractive','-ExecutionPolicy','Bypass','-File','C:/Users/xuwen/plugins/feishu-docs/scripts/run-mcp.ps1'],{stdio:['pipe','pipe','pipe'],windowsHide:true});
let buffer='',tools=[];
const send=v=>proc.stdin.write(JSON.stringify(v)+'\n');
function done(v,c=0){clearTimeout(timer);writeFileSync(resultPath,JSON.stringify(v,null,2),'utf8');try{proc.kill()}catch{}process.exit(c)}
const timer=setTimeout(()=>done({error:'timeout'},1),60000);
proc.stderr.on('data',()=>{});
proc.stdout.on('data',d=>{buffer+=d.toString();for(;;){const e=buffer.indexOf('\n');if(e<0)return;const line=buffer.slice(0,e).replace(/\r$/,'');buffer=buffer.slice(e+1);if(!line.trim())continue;let m;try{m=JSON.parse(line)}catch{continue}
if(m.id===1){send({jsonrpc:'2.0',method:'notifications/initialized',params:{}});send({jsonrpc:'2.0',id:2,method:'tools/list',params:{}})}
else if(m.id===2){tools=m.result?.tools??[];const a=tools.find(t=>/drive.*permission.*auth/i.test(t.name));if(!a)done({error:'auth tool unavailable',toolNames:tools.map(t=>t.name)},1);send({jsonrpc:'2.0',id:3,method:'tools/call',params:{name:a.name,arguments:{path:{token:documentToken},params:{type:'docx',action:'edit'},useUAT:true}}})}
else if(m.id===3){const names=tools.map(t=>t.name);done({editCheck:m,toolNames:names,capabilities:{docxRead:names.some(n=>/docx.*raw.*content/i.test(n)),docxCreate:names.some(n=>/docx.*document.*create/i.test(n)),docxBlockCreate:names.some(n=>/docx.*block.*children.*create/i.test(n)),docxBlockPatch:names.some(n=>/docx.*block.*patch/i.test(n)),bitableRead:names.some(n=>/bitable.*record.*(search|list|get)/i.test(n)),bitableCreate:names.some(n=>/bitable.*record.*create/i.test(n)),bitableUpdate:names.some(n=>/bitable.*record.*update/i.test(n))}},0)}}});
proc.on('error',e=>done({error:e.stack??e.message},1));
send({jsonrpc:'2.0',id:1,method:'initialize',params:{protocolVersion:'2025-03-26',capabilities:{},clientInfo:{name:'feishu-rw-verify',version:'1.0.0'}}});
