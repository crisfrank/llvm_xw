[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')

$credentials = Import-FeishuCredentials
Enable-BundledNode
Set-FeishuEnvironment -Credentials $credentials
$larkMcp = Get-LarkMcpCommand

$scope = 'offline_access wiki:node:read docs:document.content:read docx:document:readonly'
Write-Host 'Starting Feishu user authorization. Confirm the requested read-only scopes in your browser.' -ForegroundColor Cyan
Write-Host 'Callback: http://127.0.0.1:8765/callback'

& $larkMcp login `
    --host 127.0.0.1 `
    --port 8765 `
    --scope $scope

if ($LASTEXITCODE -ne 0) {
    throw "Feishu OAuth login failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Feishu user authorization completed.' -ForegroundColor Green
