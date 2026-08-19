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

$tools = @(
    'preset.doc.default'
    'preset.base.default'
    'preset.base.batch'
    'drive.v1.permissionMember.auth'
    'docx.v1.document.get'
    'docx.v1.document.create'
    'docx.v1.documentBlock.list'
    'docx.v1.documentBlock.get'
    'docx.v1.documentBlockChildren.get'
    'docx.v1.documentBlockChildren.create'
    'docx.v1.documentBlockDescendant.create'
    'docx.v1.documentBlock.patch'
    'docx.v1.documentBlock.batchUpdate'
) -join ','

& $larkMcp mcp `
    --oauth `
    --token-mode user_access_token `
    --language zh `
    --tool-name-case snake `
    --tools $tools `
    --scope $scope

exit $LASTEXITCODE
