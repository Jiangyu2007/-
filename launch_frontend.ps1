$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$frontend = Join-Path $root 'frontend'
$indexFile = Join-Path $frontend 'index.html'
$url = 'http://127.0.0.1:8000/index.html'

function Test-FrontendReady {
    param(
        [string]$TargetUrl
    )

    try {
        $response = Invoke-WebRequest $TargetUrl -UseBasicParsing -TimeoutSec 2
        return $response.StatusCode -eq 200 -and $response.Content -match 'tab-dashboard'
    } catch {
        return $false
    }
}

if (-not (Test-Path $indexFile)) {
    Write-Host "[ERROR] Frontend entry not found: $indexFile" -ForegroundColor Red
    Read-Host 'Press Enter to exit'
    exit 1
}

$ready = Test-FrontendReady -TargetUrl $url
if (-not $ready) {
    $python = Get-Command py -ErrorAction SilentlyContinue
    $args = @()

    if ($python) {
        $args = @('-3', '-m', 'http.server', '8000')
    } else {
        $python = Get-Command python -ErrorAction SilentlyContinue
        if ($python) {
            $args = @('-m', 'http.server', '8000')
        }
    }

    if (-not $python) {
        Write-Host '[ERROR] Neither py nor python was found.' -ForegroundColor Red
        Read-Host 'Press Enter to exit'
        exit 1
    }

    Start-Process $python.Source -ArgumentList $args -WorkingDirectory $frontend | Out-Null

    for ($i = 0; $i -lt 10; $i++) {
        Start-Sleep -Milliseconds 500
        if (Test-FrontendReady -TargetUrl $url) {
            $ready = $true
            break
        }
    }
}

if (-not $ready) {
    Write-Host "[ERROR] Frontend server was started, but page is still unreachable: $url" -ForegroundColor Red
    Read-Host 'Press Enter to exit'
    exit 1
}

Start-Process $url
