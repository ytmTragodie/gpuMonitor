param([switch]$ConfigureMail,[switch]$Demo,[switch]$Open)
$ErrorActionPreference = 'Stop'
$folder = Join-Path $env:LOCALAPPDATA 'GPUMonitor'
$settings = Join-Path $folder 'smtp.xml'
if ($ConfigureMail) {
    New-Item -ItemType Directory -Force -Path $folder | Out-Null
    $server = Read-Host 'SMTP host (smtp.163.com or smtp.gmail.com, TLS port 465)'
    $from = Read-Host 'Sender email'
    $to = Read-Host 'Recipient email'
    $secret = Read-Host 'App password (no spaces)' -AsSecureString
    [PSCustomObject]@{server=$server;from=$from;to=$to;secret=$secret} | Export-Clixml -Path $settings
}
$exe = Join-Path $PSScriptRoot 'gpumonitor.exe'
$arguments = @()
if ($Demo) { $arguments += '--demo' }
try {
    if (!$Demo -and (Test-Path -LiteralPath $settings)) {
        $cfg = Import-Clixml -LiteralPath $settings
        $env:GPU_SMTP = $cfg.server
        $env:GPU_FROM = $cfg.from
        $env:GPU_TO = $cfg.to
        $env:GPU_PASSWORD = [System.Net.NetworkCredential]::new('', $cfg.secret).Password
    }
    & $exe @arguments | ForEach-Object {
        Write-Host $_
        if ($Open -and $_ -match '^http://127\.0\.0\.1:876[56]/#[a-f0-9]{48}$') {
            Start-Process -FilePath $_ -WindowStyle Hidden
        }
    }
} finally {
    $env:GPU_PASSWORD = $null
}
