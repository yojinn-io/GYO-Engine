# Object_FPS_PVP field kit smoke check (Windows PowerShell 5.1): one player through the Gateway with HTTP only
# (protocol v1), then the started Match must be told to players at ADVERTISE and listen on UDP on every interface.
#
#   powershell -File smoke.ps1 ADVERTISE MAP [GATEWAY_HOST]
#
# The steps go to stderr; the last line on stdout is SMOKE OK or SMOKE FAILED: why. The Match ends by itself once
# nobody has come for 60 s. GATEWAY_HOST (default ADVERTISE): 127.0.0.1 checks this machine alone.
param(
    [Parameter(Mandatory = $true, Position = 0)][string]$Advertise,
    [Parameter(Mandatory = $true, Position = 1)][string]$Map,
    [Parameter(Position = 2)][string]$GatewayHost = ''
)
$ErrorActionPreference = 'Stop'
if ($GatewayHost -eq '') { $GatewayHost = $Advertise }
$base = "http://${GatewayHost}:7700"
$script:token = ''

function Invoke-Call([string]$Method, [string]$Target, $Body) {
    $request = [System.Net.HttpWebRequest]::Create($base + $Target)
    $request.Method = $Method
    $request.Timeout = 15000
    $request.Proxy = $null
    $request.ContentType = 'application/json'
    if ($script:token -ne '') { $request.Headers['Authorization'] = "Bearer $($script:token)" }
    if ($Method -eq 'POST' -and $Target -ne '/v1/session') { $request.Headers['Idempotency-Key'] = [guid]::NewGuid().ToString('N') }
    if ($Method -eq 'POST') {
        $text = ''
        if ($Body -ne $null) { $text = ($Body | ConvertTo-Json -Compress) }
        $bytes = [System.Text.Encoding]::UTF8.GetBytes($text)
        $request.ContentLength = $bytes.Length
        $stream = $request.GetRequestStream()
        $stream.Write($bytes, 0, $bytes.Length)
        $stream.Close()
    }
    $response = $null
    try {
        $response = $request.GetResponse()
    } catch {
        $exception = $_.Exception
        while ($exception -ne $null -and -not ($exception -is [System.Net.WebException])) { $exception = $exception.InnerException }
        if ($exception -eq $null -or $exception.Response -eq $null) {
            Write-Output "SMOKE FAILED: $Method $Target -> $($_.Exception.Message)"
            exit 1
        }
        $reader = New-Object System.IO.StreamReader($exception.Response.GetResponseStream())
        Write-Output "SMOKE FAILED: $Method $Target -> HTTP $([int]$exception.Response.StatusCode) $($reader.ReadToEnd())"
        exit 1
    }
    $reader = New-Object System.IO.StreamReader($response.GetResponseStream())
    $answer = $reader.ReadToEnd()
    $response.Close()
    [Console]::Error.WriteLine("$Method $Target -> $answer")
    return ($answer | ConvertFrom-Json)
}

$session = Invoke-Call 'POST' '/v1/session' @{ deviceId = "field-kit-smoke-$([guid]::NewGuid().ToString('N'))" }
$script:token = $session.sessionToken
$room = Invoke-Call 'POST' '/v1/rooms' @{ team_rules = 'survival'; map = $Map }
$target = "/v1/rooms/$($room.id)"
$null = Invoke-Call 'POST' "$target/ready" @{ ready = $true }
$started = Invoke-Call 'POST' "$target/start" $null
$connect = $started.connect
if ($connect -eq $null) { $connect = (Invoke-Call 'GET' $target $null).connect }
if ($connect -eq $null) { Write-Output 'SMOKE FAILED: the started room has no connect'; exit 1 }
$null = Invoke-Call 'POST' "$target/leave" $null
$server = [string]$connect.server
$port = [int]$server.Substring($server.LastIndexOf(':') + 1)
$host_ = $server.Substring(0, $server.LastIndexOf(':'))
if ($host_ -ne $Advertise) { Write-Output "SMOKE FAILED: players are told $server, not $Advertise (the services' --advertise)"; exit 1 }
$endpoints = @()
for ($i = 0; $i -lt 60; $i++) {
    $endpoints = @(Get-NetUDPEndpoint -LocalPort $port -ErrorAction SilentlyContinue)
    if ($endpoints.Count -gt 0) { break }
    Start-Sleep -Milliseconds 500
}
$endpoints | ForEach-Object { [Console]::Error.WriteLine("UDP $($_.LocalAddress):$($_.LocalPort) process $($_.OwningProcess)") }
if ($endpoints.Count -eq 0) { Write-Output "SMOKE FAILED: nothing listens on UDP $port"; exit 1 }
if (@($endpoints | Where-Object { $_.LocalAddress -eq '0.0.0.0' -or $_.LocalAddress -eq '::' }).Count -eq 0) {
    Write-Output "SMOKE FAILED: the Match on UDP $port does not listen on every interface"
    exit 1
}
Write-Output "SMOKE OK: connect $server, the Match listens on UDP *:$port"
exit 0
