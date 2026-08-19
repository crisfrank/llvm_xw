import { spawn } from 'node:child_process';
import { writeFileSync } from 'node:fs';

const resultPath='C:/Users/xuwen/AppData/Local/Codex/feishu-docs/screenshot-audit-final.json';
const spaceId='7656745550775209160';
const targets=[
  {title:'LLVM开发'}, {title:'项目构建'}, {title:'开发参考手册'}, {title:'新增某个指令'}, {title:'TIPS'},
  {title:'增加kernel printf打印'}, {title:'新增XIA后端'}, {prefix:'ControlCode_测试维度_飞书思'},
  {title:'AI芯片相关'}, {title:'芯片制造流程'}, {title:'硬件执行指令流程'}, {prefix:'设计方案总览-轻量级日志/产物'},
  {title:'设计方案总览-RegCal'}, {title:'草稿'}, {title:'思维导图'},
];
const proc=spawn('powershell.exe',['-NoLogo','-NoProfile','-NonInteractive','-ExecutionPolicy','Bypass','-File','C:/Users/xuwen/plugins/feishu-docs/scripts/run-mcp.ps1'],{stdio:['pipe','pipe','pipe'],windowsHide:true});
let buffer='',tools=[],nextId=10;
const pending=new Map(),results=[];
const send=v=>proc.stdin.write(JSON.stringify(v)+'\n');
const timer=setTimeout(()=>done({error:'timeout',results},1),150000);
function done(v,c=0){clearTimeout(timer);writeFileSync(resultPath,JSON.stringify(v,null,2),'utf8');try{proc.kill()}catch{}process.exit(c)}
function parse(m){const t=(m.result?.content??[]).map(x=>x.text??'').join('\n');try{return JSON.parse(t)}catch{return{raw:t}}}
function call(name,args,meta){const id=nextId++;pending.set(id,meta);send({jsonrpc:'2.0',id,method:'tools/call',params:{name,arguments:args}})}
function items(p){return p?.items??p?.data?.items??[]}
function title(x){return x?.title??x?.name??''}
function token(x){return x?.obj_token??x?.objToken??x?.token}
function kind(x){const t=x?.obj_type??x?.objType??x?.type;return t===8||t==='8'?'docx':t===4||t==='4'?'mindnote':t===3||t==='3'?'sheet':t===6||t==='6'?'bitable':typeof t==='string'?t:'docx'}
function authValue(x){return typeof x?.auth_result==='boolean'?x.auth_result:null}
function finishOne(meta,last){results.push({index:meta.index,target:meta.target,title:title(meta.item),nodeId:meta.item?.node_id,token:meta.token,type:meta.type,user:{view:authValue(meta.userView),edit:authValue(meta.userEdit)},application:{view:authValue(meta.appView),edit:authValue(last)},raw:{userView:meta.userView,userEdit:meta.userEdit,appView:meta.appView,appEdit:last}});if(results.length===targets.length&&pending.size===0)done({results:results.sort((a,b)=>a.index-b.index),toolNames:tools.map(t=>t.name)})}
proc.stderr.on('data',()=>{});
proc.stdout.on('data',d=>{buffer+=d.toString();for(;;){const e=buffer.indexOf('\n');if(e<0)return;const line=buffer.slice(0,e).replace(/\r$/,'');buffer=buffer.slice(e+1);if(!line.trim())continue;let m;try{m=JSON.parse(line)}catch{continue}
if(m.id===1){send({jsonrpc:'2.0',method:'notifications/initialized',params:{}});send({jsonrpc:'2.0',id:2,method:'tools/list',params:{}});continue}
if(m.id===2){tools=m.result?.tools??[];const s=tools.find(t=>/wiki.*node.*search/i.test(t.name));if(!s)done({error:'search unavailable'},1);targets.forEach((target,index)=>call(s.name,{data:{query:target.title??target.prefix,space_id:spaceId},params:{page_size:50},useUAT:true},{stage:'search',index,target}));continue}
const meta=pending.get(m.id);if(!meta)continue;pending.delete(m.id);const a=tools.find(t=>/drive.*permission.*auth/i.test(t.name));
if(meta.stage==='search'){const p=parse(m),found=items(p),item=found.find(x=>meta.target.title?title(x)===meta.target.title:title(x).startsWith(meta.target.prefix))??(found.length===1?found[0]:null);if(!item){results.push({index:meta.index,target:meta.target,status:'not_found',matches:found.map(x=>title(x))});if(results.length===targets.length&&pending.size===0)done({results:results.sort((x,y)=>x.index-y.index)});continue}const tok=token(item),typ=kind(item);call(a.name,{path:{token:tok},params:{type:typ,action:'view'},useUAT:true},{...meta,stage:'userView',item,token:tok,type:typ});continue}
if(meta.stage==='userView'){call(a.name,{path:{token:meta.token},params:{type:meta.type,action:'edit'},useUAT:true},{...meta,stage:'userEdit',userView:parse(m)});continue}
if(meta.stage==='userEdit'){call(a.name,{path:{token:meta.token},params:{type:meta.type,action:'view'},useUAT:false},{...meta,stage:'appView',userEdit:parse(m)});continue}
if(meta.stage==='appView'){call(a.name,{path:{token:meta.token},params:{type:meta.type,action:'edit'},useUAT:false},{...meta,stage:'appEdit',appView:parse(m)});continue}
if(meta.stage==='appEdit'){finishOne(meta,parse(m));continue}
}}});
proc.on('error',e=>done({error:e.stack??e.message,results},1));
send({jsonrpc:'2.0',id:1,method:'initialize',params:{protocolVersion:'2025-03-26',capabilities:{},clientInfo:{name:'feishu-screenshot-audit-final',version:'1.0.0'}}});
