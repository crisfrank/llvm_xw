$ErrorActionPreference = 'Stop'
$script:FeishuPluginScriptRoot = $PSScriptRoot

function Get-FeishuCredentialPath {
    $dataRoot = Join-Path $env:LOCALAPPDATA 'Codex\feishu-docs'
    return Join-Path $dataRoot 'credentials.json'
}

function Import-FeishuCredentials {
    $credentialPath = Get-FeishuCredentialPath
    if (-not (Test-Path -LiteralPath $credentialPath)) {
        throw 'Feishu credentials are not configured. Run scripts\setup-credentials.ps1 first.'
    }

    $stored = Get-Content -Raw -LiteralPath $credentialPath | ConvertFrom-Json
    if ([string]::IsNullOrWhiteSpace($stored.appId) -or
        [string]::IsNullOrWhiteSpace($stored.appSecretCipher)) {
        throw 'The Feishu credentials file is incomplete. Run scripts\setup-credentials.ps1 again.'
    }

    $secureSecret = ConvertTo-SecureString $stored.appSecretCipher
    $plainSecret = [System.Net.NetworkCredential]::new('', $secureSecret).Password
    if ([string]::IsNullOrWhiteSpace($plainSecret)) {
        throw 'Unable to decrypt the Feishu App Secret. Run setup using the same Windows account.'
    }

    return [pscustomobject]@{
        AppId = [string]$stored.appId
        AppSecret = $plainSecret
    }
}

function Get-LarkMcpCommand {
    $pluginRoot = Split-Path -Parent $script:FeishuPluginScriptRoot
    $commandPath = Join-Path $pluginRoot 'node_modules\.bin\lark-mcp.cmd'
    if (-not (Test-Path -LiteralPath $commandPath)) {
        throw 'The Feishu MCP dependency is missing. Reinstall the feishu-docs plugin.'
    }
    return $commandPath
}

function Enable-BundledNode {
    $nodeBin = Join-Path $env:USERPROFILE '.cache\codex-runtimes\codex-primary-runtime\dependencies\node\bin'
    $nodePath = Join-Path $nodeBin 'node.exe'
    if (-not (Test-Path -LiteralPath $nodePath)) {
        throw "Codex bundled Node.js runtime not found: $nodePath"
    }
    $env:PATH = "$nodeBin;$env:PATH"

    $keytarShim = Join-Path $script:FeishuPluginScriptRoot 'keytar-shim.cjs'
    if (-not (Test-Path -LiteralPath $keytarShim)) {
        throw "Feishu token storage compatibility layer not found: $keytarShim"
    }
    $env:NODE_OPTIONS = "--require=$keytarShim"
}

function Set-FeishuEnvironment {
    param(
        [Parameter(Mandatory)]
        [pscustomobject]$Credentials
    )

    $env:APP_ID = $Credentials.AppId
    $env:APP_SECRET = $Credentials.AppSecret
    $env:LARK_DOMAIN = 'https://open.feishu.cn'
    $env:LARK_TOKEN_MODE = 'user_access_token'
}
