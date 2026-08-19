import { spawn } from 'node:child_process';

const wikiToken = 'FlNNwt0V0iaU8WkONrNc7wKqnLc';
const proc = spawn('powershell.exe', ['-NoLogo','-NoProfile','-NonInteractive','-ExecutionPolicy','Bypass','-File','C:/Users/xuwen/plugins/feishu-docs/scripts/run-mcp.ps1'], { stdio: ['pipe','pipe','pipe'], windowsHide: true });
let buffer = '';
let tools = [];
let wikiResult;
const timer = setTimeout(() => done({ error: 'timeout' }, 1), 60000);
const send = value => proc.stdin.write(JSON.stringify(value) + '\n');
function done(value, code = 0) {
  clearTimeout(timer);
  const text = JSON.stringify(value, null, 2);
  process.stdout.write(text, () => {
    try { proc.kill(); } catch {}
    setTimeout(() => process.exit(code), 100);
  });
}
proc.stderr.on('data', data => process.stderr.write(data));
proc.stdout.on('data', data => {
  buffer += data.toString();
  for (;;) {
    const end = buffer.indexOf('\n');
    if (end < 0) return;
    const line = buffer.slice(0, end).replace(/\r$/, ''); buffer = buffer.slice(end + 1);
    if (!line.trim()) continue;
    let msg; try { msg = JSON.parse(line); } catch { continue; }
    if (msg.id === 1) {
      send({jsonrpc:'2.0',method:'notifications/initialized',params:{}});
      send({jsonrpc:'2.0',id:2,method:'tools/list',params:{}});
    } else if (msg.id === 2) {
      tools = msg.result?.tools ?? [];
      const wikiTool = tools.find(t => /wiki.*space.*get.*node/i.test(t.name));
      const rawTool = tools.find(t => /docx.*document.*raw.*content/i.test(t.name));
      if (!wikiTool || !rawTool) return done({error:'required tools unavailable', toolNames:tools.map(t=>t.name)}, 1);
      send({jsonrpc:'2.0',id:3,method:'tools/call',params:{name:wikiTool.name,arguments:{params:{token:wikiToken,obj_type:'wiki'},useUAT:true}}});
    } else if (msg.id === 3) {
      wikiResult = msg;
      const text = (msg.result?.content ?? []).map(x=>x.text ?? '').join('\n');
      let parsed; try { parsed=JSON.parse(text); } catch { parsed={raw:text}; }
      const token = parsed?.data?.node?.obj_token ?? parsed?.data?.node?.objToken ?? parsed?.node?.obj_token ?? parsed?.obj_token;
      if (!token) return done({stage:'wiki', response:msg, parsed, toolNames:tools.map(t=>t.name)}, msg.result?.isError || msg.error ? 1 : 0);
      const rawTool = tools.find(t => /docx.*document.*raw.*content/i.test(t.name));
      send({jsonrpc:'2.0',id:4,method:'tools/call',params:{name:rawTool.name,arguments:{path:{document_id:token},useUAT:true}}});
    } else if (msg.id === 4) {
      done({wiki:wikiResult,document:msg,toolNames:tools.map(t=>t.name)}, msg.result?.isError || msg.error ? 1 : 0);
    }
  }
});
proc.on('error', error => done({error:error.stack ?? error.message},1));
send({jsonrpc:'2.0',id:1,method:'initialize',params:{protocolVersion:'2025-03-26',capabilities:{},clientInfo:{name:'feishu-readonly-check',version:'1.0.0'}}});
