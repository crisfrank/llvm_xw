[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
. 'C:\Users\xuwen\plugins\feishu-docs\scripts\common.ps1'
$credentials = Import-FeishuCredentials
Enable-BundledNode
Set-FeishuEnvironment -Credentials $credentials
$larkMcp = Get-LarkMcpCommand

& $larkMcp mcp `
    --token-mode tenant_access_token `
    --language zh `
    --tool-name-case snake `
    --tools 'application.v6.scope.list,drive.v1.permissionMember.auth'

exit $LASTEXITCODE
