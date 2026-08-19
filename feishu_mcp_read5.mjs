import { spawn } from 'node:child_process';
import { writeFileSync } from 'node:fs';

const outPath = 'C:/Users/xuwen/AppData/Local/Codex/feishu-docs/readonly-check-result.json';
const wikiToken = 'FlNNwt0V0iaU8WkONrNc7wKqnLc';
const proc = spawn('powershell.exe', ['-NoLogo','-NoProfile','-NonInteractive','-ExecutionPolicy','Bypass','-File','C:/Users/xuwen/plugins/feishu-docs/scripts/run-mcp.ps1'], {stdio:['pipe','pipe','pipe'],windowsHide:true});
let buffer = '', tools = [], wikiResult;
const send = value => proc.stdin.write(JSON.stringify(value) + '\n');
function done(value, code = 0) {
  clearTimeout(timer);
  writeFileSync(outPath, JSON.stringify(value, null, 2), 'utf8');
  try { proc.kill(); } catch {}
  process.exit(code);
}
const timer = setTimeout(() => done({error:'timeout'}, 1), 60000);
proc.stderr.on('data', data => {});
proc.stdout.on('data', data => {
  buffer += data.toString();
  for (;;) {
    const end = buffer.indexOf('\n'); if (end < 0) return;
    const line = buffer.slice(0,end).replace(/\r$/,''); buffer = buffer.slice(end+1);
    if (!line.trim()) continue;
    let msg; try { msg = JSON.parse(line); } catch { continue; }
    if (msg.id === 1) {
      send({jsonrpc:'2.0',method:'notifications/initialized',params:{}});
      send({jsonrpc:'2.0',id:2,method:'tools/list',params:{}});
    } else if (msg.id === 2) {
      tools = msg.result?.tools ?? [];
      const w = tools.find(t=>/wiki.*space.*get.*node/i.test(t.name));
      const r = tools.find(t=>/docx.*document.*raw.*content/i.test(t.name));
      if (!w || !r) done({error:'tools unavailable',toolNames:tools.map(t=>t.name)},1);
      send({jsonrpc:'2.0',id:3,method:'tools/call',params:{name:w.name,arguments:{params:{token:wikiToken,obj_type:'wiki'},useUAT:true}}});
    } else if (msg.id === 3) {
      wikiResult = msg;
      const text = (msg.result?.content ?? []).map(x=>x.text ?? '').join('\n');
      let parsed; try { parsed=JSON.parse(text); } catch { parsed={raw:text}; }
      const token=parsed?.data?.node?.obj_token??parsed?.data?.node?.objToken??parsed?.node?.obj_token??parsed?.obj_token;
      if (!token) done({stage:'wiki',response:msg,parsed,toolNames:tools.map(t=>t.name)},1);
      const r=tools.find(t=>/docx.*document.*raw.*content/i.test(t.name));
      send({jsonrpc:'2.0',id:4,method:'tools/call',params:{name:r.name,arguments:{path:{document_id:token},useUAT:true}}});
    } else if (msg.id === 4) {
      done({wiki:wikiResult,document:msg,toolNames:tools.map(t=>t.name)},msg.result?.isError||msg.error?1:0);
    }
  }
});
proc.on('error', error => done({error:error.stack??error.message},1));
send({jsonrpc:'2.0',id:1,method:'initialize',params:{protocolVersion:'2025-03-26',capabilities:{},clientInfo:{name:'feishu-readonly-check',version:'1.0.0'}}});
