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
        return $response.StatusCode -eq 200 -and $response.Content -match '上海地铁规划与管理系统'
    } catch {
        return $false
    }
}

if (-not (Test-Path $indexFile)) {
    Write-Host "[错误] 未找到前端入口: $indexFile" -ForegroundColor Red
    Read-Host '按回车键退出'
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
        Write-Host '[错误] 未找到 py 或 python，无法启动前端服务。' -ForegroundColor Red
        Read-Host '按回车键退出'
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
    Write-Host "[错误] 前端服务已尝试启动，但网页暂时不可访问: $url" -ForegroundColor Red
    Read-Host '按回车键退出'
    exit 1
}

Start-Process $url
