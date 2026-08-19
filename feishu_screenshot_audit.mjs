import { spawn } from 'node:child_process';
import { writeFileSync } from 'node:fs';

const resultPath='C:/Users/xuwen/AppData/Local/Codex/feishu-docs/screenshot-audit-result.json';
const spaceId='7656745550775209160';
const targets=[
  {title:'项目构建'}, {title:'开发参考手册'}, {title:'新增某个指令'}, {title:'TIPS'},
  {title:'增加kernel printf打印'}, {title:'新增XIA后端'}, {prefix:'ControlCode_测试维度_飞书思'},
  {title:'芯片制造流程'}, {title:'硬件执行指令流程'}, {prefix:'设计方案总览-轻量级日志/产物'},
  {title:'设计方案总览-RegCal'}, {title:'思维导图'},
];
const proc=spawn('powershell.exe',['-NoLogo','-NoProfile','-NonInteractive','-ExecutionPolicy','Bypass','-File','C:/Users/xuwen/plugins/feishu-docs/scripts/run-mcp.ps1'],{stdio:['pipe','pipe','pipe'],windowsHide:true});
let buffer='',tools=[],pending=new Map(),nextId=10,searches={},audits=[];
const send=v=>proc.stdin.write(JSON.stringify(v)+'\n');
const timer=setTimeout(()=>done({error:'timeout',searches,audits},1),120000);
function done(v,c=0){clearTimeout(timer);writeFileSync(resultPath,JSON.stringify(v,null,2),'utf8');try{proc.kill()}catch{}process.exit(c)}
function textOf(m){return (m.result?.content??[]).map(x=>x.text??'').join('\n')}
function parseText(m){const t=textOf(m);try{return JSON.parse(t)}catch{return{raw:t}}}
function call(name,args,meta){const id=nextId++;pending.set(id,meta);send({jsonrpc:'2.0',id,method:'tools/call',params:{name,arguments:args}})}
function extractItems(p){return p?.items??p?.data?.items??p?.nodes??p?.data?.nodes??[]}
function tokenOf(x){return x?.obj_token??x?.objToken??x?.token??x?.document_token}
function typeOf(x){return x?.obj_type??x?.objType??x?.type}
function titleOf(x){return x?.title??x?.name??''}
function maybeFinish(){if(audits.length===targets.length&&pending.size===0)done({targets,searches,audits,toolNames:tools.map(t=>t.name)})}
proc.stderr.on('data',()=>{});
proc.stdout.on('data',d=>{buffer+=d.toString();for(;;){const e=buffer.indexOf('\n');if(e<0)return;const line=buffer.slice(0,e).replace(/\r$/,'');buffer=buffer.slice(e+1);if(!line.trim())continue;let m;try{m=JSON.parse(line)}catch{continue}
if(m.id===1){send({jsonrpc:'2.0',method:'notifications/initialized',params:{}});send({jsonrpc:'2.0',id:2,method:'tools/list',params:{}});continue}
if(m.id===2){tools=m.result?.tools??[];const s=tools.find(t=>/wiki.*node.*search/i.test(t.name));if(!s)done({error:'search tool unavailable',toolNames:tools.map(t=>t.name)},1);for(const [i,t] of targets.entries())call(s.name,{data:{query:t.title??t.prefix,space_id:spaceId},params:{page_size:50},useUAT:true},{kind:'search',index:i});continue}
const meta=pending.get(m.id);if(!meta)continue;pending.delete(m.id);
if(meta.kind==='search'){const p=parseText(m),items=extractItems(p),target=targets[meta.index];searches[meta.index]={query:target.title??target.prefix,response:p};const exact=items.find(x=>target.title?titleOf(x)===target.title:titleOf(x).startsWith(target.prefix));const candidate=exact??(items.length===1?items[0]:null);if(!candidate){audits.push({index:meta.index,target,status:'not_found',matches:items.map(x=>({title:titleOf(x),token:tokenOf(x),type:typeOf(x)}))});maybeFinish();continue}const token=tokenOf(candidate),type=typeOf(candidate)||'docx';const auth=tools.find(t=>/drive.*permission.*auth/i.test(t.name));call(auth.name,{path:{token},params:{type,action:'view'},useUAT:true},{kind:'view',index:meta.index,target,candidate,token,type});continue}
if(meta.kind==='view'){const view=parseText(m);const auth=tools.find(t=>/drive.*permission.*auth/i.test(t.name));call(auth.name,{path:{token:meta.token},params:{type:meta.type,action:'edit'},useUAT:true},{kind:'edit',...meta,view});continue}
if(meta.kind==='edit'){audits.push({index:meta.index,target:meta.target,title:titleOf(meta.candidate),token:meta.token,type:meta.type,view:meta.view,edit:parseText(m)});maybeFinish();continue}
}}});
proc.on('error',e=>done({error:e.stack??e.message,searches,audits},1));
send({jsonrpc:'2.0',id:1,method:'initialize',params:{protocolVersion:'2025-03-26',capabilities:{},clientInfo:{name:'feishu-screenshot-audit',version:'1.0.0'}}});
