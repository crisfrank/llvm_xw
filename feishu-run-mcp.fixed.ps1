[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')

$credentials = Import-FeishuCredentials
Enable-BundledNode
Set-FeishuEnvironment -Credentials $credentials
$larkMcp = Get-LarkMcpCommand

& $larkMcp mcp `
    --oauth `
    --token-mode user_access_token `
    --language zh `
    --tool-name-case snake `
    --tools preset.doc.default `
    --scope 'offline_access wiki:node:read docs:document.content:read docx:document:readonly'

exit $LASTEXITCODE
