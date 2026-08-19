[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')

$credentials = Import-FeishuCredentials
Enable-BundledNode
Set-FeishuEnvironment -Credentials $credentials
$larkMcp = Get-LarkMcpCommand

$scope = @(
    'offline_access'
    'wiki:wiki'
    'docx:document'
    'docs:document.content:read'
    'docs:permission.member:auth'
    'bitable:app'
    'base:app:read'
    'base:table:read'
    'base:field:read'
    'base:record:read'
    'base:record:create'
    'base:record:update'
) -join ' '

Write-Host 'Starting Feishu authorization for document and Bitable read/write access.' -ForegroundColor Cyan
Write-Host 'Callback: http://127.0.0.1:8765/callback'

& $larkMcp login `
    --host 127.0.0.1 `
    --port 8765 `
    --scope $scope

if ($LASTEXITCODE -ne 0) {
    throw "Feishu OAuth login failed with exit code $LASTEXITCODE"
}

Write-Host 'Feishu user authorization completed.' -ForegroundColor Green
