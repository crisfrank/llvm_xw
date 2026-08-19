import { spawn } from 'node:child_process';
const proc = spawn('powershell.exe', ['-NoLogo','-NoProfile','-NonInteractive','-ExecutionPolicy','Bypass','-File','C:/Users/xuwen/plugins/feishu-docs/scripts/run-mcp.ps1'], { stdio: ['pipe','pipe','pipe'], windowsHide: true });
let buffer = '';
const timeout = setTimeout(() => { proc.kill(); process.exit(1); }, 30000);
const send = value => proc.stdin.write(JSON.stringify(value) + '\n');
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
      const wanted = (msg.result?.tools ?? []).filter(t => /wiki.*get.*node|docx.*raw.*content/i.test(t.name));
      clearTimeout(timeout);
      process.stdout.write(JSON.stringify(wanted, null, 2), () => { proc.kill(); });
    }
  }
});
send({jsonrpc:'2.0',id:1,method:'initialize',params:{protocolVersion:'2025-03-26',capabilities:{},clientInfo:{name:'feishu-readonly-check',version:'1.0.0'}}});
