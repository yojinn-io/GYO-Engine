# GYO field kit, the Windows runner (Windows PowerShell 5.1; no Python on the machine). It reads kit.json beside it,
# which make_kit.py wrote for this machine: what the product runs in each role. Nothing here knows a product.
#
#   kit.ps1 -Action server [-Ip ADDRESS]                  the server role: this machine's LAN address, then the
#                                                          server program in its own hidden console, then keys:
#                                                          m = mark, c = check, k = smoke, q = stop (at the very end)
#   kit.ps1 -Action client -Server ADDRESS [-PlayerProfile P]   the client role: one player, until the game closes
#   kit.ps1 -Action firewall-allow | firewall-remove       inbound rules for the server's programs (administrator)
#
# Every run writes a new folder beside this script and zips it when it ends: run.json (machine, revisions, times,
# exit code, the clock against the server), the programs' output, a clock per output (every second: time, bytes so
# far, because the products' log lines carry no time), memory every 10 s. The zips are what goes back.
param(
    [Parameter(Mandatory = $true)]
    [ValidateSet('server', 'client', 'firewall-allow', 'firewall-remove', 'sample')]
    [string]$Action,
    [string]$Server = '',
    [string]$Ip = '',
    [string]$PlayerProfile = '',
    # sample (started by server and client): the run folder, the process to follow, its outputs, its children's names.
    [string]$Folder = '',
    [int]$Watch = 0,
    [string]$Streams = '',
    [string]$Children = '',
    [switch]$Elevated
)
$ErrorActionPreference = 'Stop'
$Kit = $PSScriptRoot
$Description = Get-Content -Raw -Encoding UTF8 -Path (Join-Path $Kit 'kit.json') | ConvertFrom-Json

function Expand-Value([string]$Value, [hashtable]$Names) {
    $result = $Value
    foreach ($key in $Names.Keys) { $result = $result.Replace('{' + $key + '}', [string]$Names[$key]) }
    if ($Value.Contains('{kit}')) { $result = $result.Replace('/', '\') }
    return $result
}

# Start-Process joins its arguments with spaces and quotes nothing.
function Join-Arguments([string[]]$Arguments) {
    $quoted = foreach ($argument in $Arguments) {
        if ($argument -eq '' -or $argument -match '[\s"]') { '"' + $argument.Replace('"', '\"') + '"' } else { $argument }
    }
    return ($quoted -join ' ')
}

function Now { return (Get-Date -Format o) }

function Write-Json($Value, [string]$Path) {
    $Value | ConvertTo-Json -Depth 6 | Set-Content -Path $Path -Encoding UTF8
}

function Get-MachineFacts {
    $facts = [ordered]@{ computer = $env:COMPUTERNAME }
    try {
        $os = Get-CimInstance Win32_OperatingSystem
        $cpu = Get-CimInstance Win32_Processor | Select-Object -First 1
        $facts.os = "$($os.Caption) $($os.Version)"
        $facts.cpu = $cpu.Name
        $facts.logical_processors = $cpu.NumberOfLogicalProcessors
        $facts.ram_bytes = (Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory
        $facts.gpu = @(Get-CimInstance Win32_VideoController | ForEach-Object {
            "$($_.Name) driver=$($_.DriverVersion) $($_.CurrentHorizontalResolution)x$($_.CurrentVerticalResolution)@$($_.CurrentRefreshRate)Hz" })
        $facts.networks = @(Get-NetAdapter | Where-Object { $_.Status -eq 'Up' } | ForEach-Object {
            "$($_.Name): $($_.InterfaceDescription) $($_.LinkSpeed)" })
        $facts.network_profiles = @(Get-NetConnectionProfile | ForEach-Object { "$($_.InterfaceAlias): $($_.NetworkCategory)" })
        $facts.addresses = @(Get-NetIPAddress -AddressFamily IPv4 | Where-Object { $_.IPAddress -ne '127.0.0.1' } | ForEach-Object {
            "$($_.InterfaceAlias): $($_.IPAddress)/$($_.PrefixLength)" })
    } catch {
        $facts.unavailable = $_.Exception.Message
    }
    return $facts
}

function Get-Revisions {
    return [ordered]@{ source_revision = $Description.source_revision; template_revision = $Description.template_revision;
        kit = $Description.kit; machine = $Description.machine; platform = $Description.platform; product = $Description.product }
}

# One HTTP request to the server's ready address: its status, and its Date header against this machine's clock
# before and after (the clocks of the machines are aligned to the server's this way, to about a second).
function Test-Ready([string]$Address, $Ready) {
    $url = "http://${Address}:$($Ready.port)$($Ready.path)"
    $request = [System.Net.HttpWebRequest]::Create($url)
    $request.Timeout = 3000
    $request.Proxy = $null
    $before = Now
    $response = $null
    $failure = ''
    try {
        $response = $request.GetResponse()
    } catch {
        $exception = $_.Exception
        while ($exception -ne $null -and -not ($exception -is [System.Net.WebException])) { $exception = $exception.InnerException }
        if ($exception -ne $null -and $exception.Response -ne $null) { $response = $exception.Response } else { $failure = $_.Exception.Message }
    }
    $after = Now
    $result = [ordered]@{ url = $url; local_before = $before; local_after = $after; status = 0; server_date = ''; failure = $failure }
    if ($response -ne $null) {
        $result.status = [int]$response.StatusCode
        $result.server_date = [string]$response.Headers['Date']
        $response.Close()
    }
    $result.answered = ($result.status -eq [int]$Ready.status)
    return $result
}

function New-RunFolder([string]$Role, [string]$Extra) {
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
    $name = "$($Description.kit)-$($Description.machine)-$Role$Extra-$stamp"
    $path = Join-Path $Kit $name
    New-Item -ItemType Directory -Path $path | Out-Null
    return $path
}

function Start-Sampler([string]$Run, [int]$ProcessId, [string[]]$StreamFiles, [string[]]$ChildNames) {
    $arguments = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', (Join-Path $Kit 'kit.ps1'), '-Action', 'sample',
        '-Folder', $Run, '-Watch', [string]$ProcessId, '-Streams', ($StreamFiles -join ','), '-Children', ($ChildNames -join ','))
    $sampler = Start-Process -FilePath 'powershell.exe' -ArgumentList (Join-Arguments $arguments) -WindowStyle Hidden -PassThru
    return $sampler
}

function Stop-Sampler($Sampler) {
    if ($Sampler -ne $null -and -not $Sampler.HasExited) {
        if (-not $Sampler.WaitForExit(15000)) { Stop-Process -Id $Sampler.Id -Force -ErrorAction SilentlyContinue }
    }
}

function Compress-Run([string]$Run) {
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip = "$Run.zip"
    if (Test-Path $zip) { Remove-Item $zip }
    [System.IO.Compression.ZipFile]::CreateFromDirectory($Run, $zip)
    return $zip
}

function Start-Logged([string]$Program, [string[]]$Arguments, [string]$Run, [string]$Stem, [switch]$Hidden) {
    $parameters = @{
        FilePath = $Program; PassThru = $true
        RedirectStandardOutput = (Join-Path $Run "$Stem-stdout.txt"); RedirectStandardError = (Join-Path $Run "$Stem-stderr.txt")
    }
    if ($Arguments.Count -gt 0) { $parameters.ArgumentList = (Join-Arguments $Arguments) }
    if ($Hidden) { $parameters.WindowStyle = 'Hidden' }
    $process = Start-Process @parameters
    # Without -Wait, ExitCode stays empty unless the handle is taken now.
    $null = $process.Handle
    return $process
}

# The sampler: every second the size of each output; every 10 s the memory of the process and of its children.
function Invoke-Sample {
    $files = @($Streams.Split(',') | Where-Object { $_ -ne '' })
    $names = @($Children.Split(',') | Where-Object { $_ -ne '' })
    foreach ($file in $files) { 'time,bytes' | Set-Content -Path (Join-Path $Folder "$file.clock.csv") -Encoding ascii }
    $memory = Join-Path $Folder 'memory.csv'
    'time,process,pid,working_set_bytes,private_bytes' | Set-Content -Path $memory -Encoding ascii
    $tick = 0
    while ($true) {
        $alive = $null -ne (Get-Process -Id $Watch -ErrorAction SilentlyContinue)
        $now = Now
        foreach ($file in $files) {
            $path = Join-Path $Folder $file
            $bytes = 0
            if (Test-Path $path) { $bytes = (Get-Item $path).Length }
            "$now,$bytes" | Add-Content -Path (Join-Path $Folder "$file.clock.csv") -Encoding ascii
        }
        if ($tick % 10 -eq 0) {
            $processes = @(Get-Process -Id $Watch -ErrorAction SilentlyContinue)
            foreach ($name in $names) { $processes += @(Get-Process -Name $name -ErrorAction SilentlyContinue) }
            foreach ($process in $processes) {
                "$now,$($process.ProcessName),$($process.Id),$($process.WorkingSet64),$($process.PrivateMemorySize64)" |
                    Add-Content -Path $memory -Encoding ascii
            }
        }
        if (-not $alive) { break }
        $tick++
        Start-Sleep -Seconds 1
    }
}

# This machine's IPv4 addresses, the likely LAN one first: an adapter that is up with a default gateway, then any
# other real adapter, then link-local (169.254, a LAN without DHCP), virtual adapters last.
function Get-AddressCandidates {
    $virtual = 'Hyper-V|VirtualBox|VMware|WSL|Loopback|TAP-|Wintun|WireGuard|Tailscale|ZeroTier|Bluetooth'
    $candidates = @()
    foreach ($configuration in @(Get-NetIPConfiguration)) {
        $adapter = $configuration.NetAdapter
        if ($adapter -eq $null -or $adapter.Status -ne 'Up') { continue }
        foreach ($address in @($configuration.IPv4Address)) {
            if ($address -eq $null -or $address.IPAddress -eq '127.0.0.1') { continue }
            $rank = 1
            if ($configuration.IPv4DefaultGateway -ne $null) { $rank = 0 }
            if ($address.IPAddress.StartsWith('169.254.')) { $rank = 2 }
            if ("$($configuration.InterfaceDescription) $($configuration.InterfaceAlias)" -match $virtual) { $rank = 3 }
            $candidates += [pscustomobject]@{ Rank = $rank; Ip = $address.IPAddress; Alias = $configuration.InterfaceAlias;
                Description = $configuration.InterfaceDescription }
        }
    }
    return @($candidates | Sort-Object Rank, Alias)
}

function Select-Address {
    if ($Ip -ne '') { return $Ip }
    $candidates = Get-AddressCandidates
    if ($candidates.Count -eq 0) { throw 'No IPv4 address on an adapter that is up: connect to the LAN first.' }
    Write-Host 'This machine''s IPv4 addresses:'
    for ($i = 0; $i -lt $candidates.Count; $i++) {
        Write-Host ("  [{0}] {1,-15}  {2} ({3})" -f ($i + 1), $candidates[$i].Ip, $candidates[$i].Alias, $candidates[$i].Description)
    }
    $answer = Read-Answer 'Press Enter for [1], or type a number or an address'
    if ($answer -eq '') { return $candidates[0].Ip }
    if ($answer -match '^\d+$' -and [int]$answer -ge 1 -and [int]$answer -le $candidates.Count) { return $candidates[[int]$answer - 1].Ip }
    return $answer
}

function Get-RuleName($Rule) { return "GYO field kit $($Description.product) $($Rule.name)" }

function Invoke-Firewall([bool]$Allow) {
    $principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
    if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
        Write-Host 'Asking Windows for administrator rights (a UAC prompt) ...'
        $arguments = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', (Join-Path $Kit 'kit.ps1'), '-Action', $Action, '-Elevated')
        $elevated = Start-Process -FilePath 'powershell.exe' -ArgumentList (Join-Arguments $arguments) -Verb RunAs -Wait -PassThru
        exit $elevated.ExitCode
    }
    $status = 0
    try {
        Set-FirewallRules $Allow
    } catch {
        # The administrator's window closes at the end: say what failed before it does.
        Write-Host "FAILED: $($_.Exception.Message)"
        $status = 1
    }
    if ($Elevated) { Read-Host 'Press Enter to close this window' | Out-Null }
    exit $status
}

function Set-FirewallRules([bool]$Allow) {
    foreach ($rule in @($Description.server.firewall)) {
        $name = Get-RuleName $rule
        $program = Expand-Value $rule.program @{ kit = $Kit }
        Get-NetFirewallRule -DisplayName $name -ErrorAction SilentlyContinue | Remove-NetFirewallRule
        if ($Allow) {
            New-NetFirewallRule -DisplayName $name -Direction Inbound -Action Allow -Program $program -Protocol $rule.protocol `
                -LocalPort ($rule.ports -split ',') -Profile Any | Out-Null
            Write-Host "allowed: $name ($($rule.protocol) $($rule.ports) in, $program)"
            # Cancelling Windows' own question leaves block rules for the program; a block rule wins over an allow rule.
            $blocking = @(Get-NetFirewallApplicationFilter -Program $program -ErrorAction SilentlyContinue | Get-NetFirewallRule |
                Where-Object { $_.Direction -eq 'Inbound' -and $_.Action -eq 'Block' })
            foreach ($block in $blocking) {
                Write-Host "removed a block rule for the same program: $($block.DisplayName)"
                $block | Remove-NetFirewallRule
            }
        } else {
            Write-Host "removed: $name"
        }
    }
}

function Show-FirewallState {
    foreach ($rule in @($Description.server.firewall)) {
        $name = Get-RuleName $rule
        $found = @(Get-NetFirewallRule -DisplayName $name -ErrorAction SilentlyContinue)
        if ($found.Count -gt 0) { Write-Host "firewall: rule present: $name" } else { Write-Host "firewall: NO rule '$name' (run firewall-allow.cmd first)" }
    }
}

function Invoke-Smoke([string]$Run, [string]$Address) {
    $smoke = $Description.server.smoke
    if ($smoke -eq $null) { Write-Host 'This kit has no smoke check.'; return }
    $names = @{ kit = $Kit; advertise = $Address; data = (Join-Path $Run 'data') }
    $program = Expand-Value $smoke.program $names
    $arguments = @($smoke.arguments | ForEach-Object { Expand-Value $_ $names })
    $stem = Join-Path $Run "smoke-$(Get-Date -Format 'HHmmss')"
    if ($program.EndsWith('.ps1')) {
        $arguments = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $program) + $arguments
        $program = 'powershell.exe'
    }
    $process = Start-Process -FilePath $program -ArgumentList (Join-Arguments $arguments) -NoNewWindow -Wait -PassThru `
        -RedirectStandardOutput "$stem-stdout.txt" -RedirectStandardError "$stem-stderr.txt"
    Get-Content "$stem-stderr.txt", "$stem-stdout.txt" | Write-Host
    Write-Host "smoke exit $($process.ExitCode)"
}

# Keys and answers come from the console; from a pipe (a rehearsal, a test) one character, or one line, of it.
$script:Redirected = [Console]::IsInputRedirected

function Read-Key {
    if ($script:Redirected) {
        $code = [Console]::In.Read()
        if ($code -lt 0) { return 'q' }
        return [string][char]$code
    }
    if (-not [Console]::KeyAvailable) { Start-Sleep -Milliseconds 200; return '' }
    return [string][Console]::ReadKey($true).KeyChar
}

# A line of answer; the end of a pipe answers 'y', so that a rehearsal ends.
function Read-Answer([string]$Prompt) {
    if ($script:Redirected) {
        Write-Host -NoNewline "${Prompt}: "
        $line = [Console]::In.ReadLine()
        if ($line -eq $null) { return 'y' }
        return $line
    }
    return (Read-Host $Prompt)
}

function Add-Mark([string]$Marks, [string]$Text) {
    $line = "mark=$(Now) $Text"
    $line | Add-Content -Path $Marks -Encoding UTF8
    Write-Host $line
}

function Invoke-Server {
    $server = $Description.server
    $ready = $server.ready
    $busy = @(Get-NetTCPConnection -LocalPort $ready.port -State Listen -ErrorAction SilentlyContinue)
    if ($busy.Count -gt 0) {
        Write-Host "Something already listens on TCP $($ready.port) (process $($busy[0].OwningProcess)); an earlier run? Nothing was started."
        exit 2
    }
    $address = Select-Address
    $run = New-RunFolder 'server' ''
    $data = Join-Path $run 'data'
    New-Item -ItemType Directory -Path $data | Out-Null
    $names = @{ kit = $Kit; advertise = $address; data = $data }
    $program = Expand-Value $server.program $names
    $arguments = @($server.arguments | ForEach-Object { Expand-Value $_ $names })
    $marks = Join-Path $run 'marks.txt'
    $header = @("# kit=$($Description.kit) machine=$($Description.machine) role=server", "# source_revision=$($Description.source_revision)",
        "# template_revision=$($Description.template_revision)", "# server=$address",
        "# program_sha256=$((Get-FileHash -Algorithm SHA256 $program).Hash.ToLower())") +
        @($server.facts | Where-Object { $_ } | ForEach-Object { "# $_" }) + @("# start=$(Now)")
    $header | Set-Content -Path $marks -Encoding UTF8
    $header | Write-Host
    Show-FirewallState
    $run_json = Join-Path $run 'run.json'
    $record = [ordered]@{ role = 'server'; revisions = (Get-Revisions); server = $address; start = (Now); program = $program;
        arguments = $arguments; machine = (Get-MachineFacts); streams = @('server-stdout.txt', 'server-stderr.txt'); end = ''; exit_code = $null }
    Write-Json $record $run_json
    $process = Start-Logged $program $arguments $run 'server' -Hidden
    $sampler = Start-Sampler $run $process.Id @('server-stdout.txt', 'server-stderr.txt') @($server.children)
    $answer = $null
    for ($i = 0; $i -lt 20; $i++) {
        $answer = Test-Ready $address $ready
        if ($answer.answered -or $process.HasExited) { break }
        Start-Sleep -Milliseconds 500
    }
    if ($answer.answered) { Write-Host "The server answers on ${address}:$($ready.port) (HTTP $($answer.status): fine)." }
    else { Write-Host "The server does not answer on ${address}:$($ready.port) (HTTP $($answer.status) $($answer.failure)); see $run. Press q, y to stop." }
    Write-Host ''
    Write-Host '======================================================================'
    Write-Host "  On each player's machine: double-click start.cmd and type  $address"
    Write-Host '======================================================================'
    Write-Host "Output: $run"
    Write-Host 'Keys: m = mark (type what happened), c = check, k = smoke, q = stop (only at the very end). Do not close this window.'
    $exitNoted = $false
    while ($true) {
        if ($process.HasExited -and -not $exitNoted) {
            Add-Mark $marks "the server program exited by itself with $($process.ExitCode)"
            $exitNoted = $true
        }
        $key = Read-Key
        switch ($key) {
            'm' { Add-Mark $marks (Read-Answer 'mark') }
            'c' { $check = Test-Ready $address $ready; Write-Host "check: HTTP $($check.status) $($check.failure) server Date $($check.server_date)" }
            'k' { Invoke-Smoke $run $address }
            'q' {
                $left = @()
                foreach ($name in @($server.children)) { $left += @(Get-Process -Name $name -ErrorAction SilentlyContinue) }
                if ($left.Count -gt 0) { Write-Host "Still running: $(($left | ForEach-Object { "$($_.ProcessName) $($_.Id)" }) -join ', ')" }
                if ((Read-Answer 'Stop the server and everything it started now? (y/N)') -ne 'y') { continue }
                # Windows cannot send Ctrl+C to another console: the programs are ended, not asked to end.
                foreach ($child in $left) { Stop-Process -Id $child.Id -Force -ErrorAction SilentlyContinue }
                if (-not $process.HasExited) { Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue }
                $process.WaitForExit()
                Stop-Sampler $sampler
                "# end=$(Now)" | Add-Content -Path $marks -Encoding UTF8
                $record.end = Now
                $record.exit_code = $process.ExitCode
                $record.stopped_children = @($left | ForEach-Object { "$($_.ProcessName) $($_.Id)" })
                Write-Json $record $run_json
                $zip = Compress-Run $run
                Write-Host "Stopped. Collected: $zip"
                return
            }
        }
    }
}

function Invoke-Client {
    $client = $Description.client
    if ($Server -eq '') { throw '-Server is required (the address the server window shows).' }
    $profileName = $PlayerProfile
    if ($profileName -eq '') { $profileName = 'default' }
    Write-Host "source_revision=$($Description.source_revision)"
    $first = Test-Ready $Server $client.ready
    if (-not $first.answered) {
        Write-Host "The server at ${Server}:$($client.ready.port) does not answer as expected (HTTP $($first.status) $($first.failure))."
        Write-Host 'Check the address, the server machine''s firewall and that both are on the same network; nothing was started.'
        exit 2
    }
    Write-Host "Server answers: HTTP $($first.status) (fine). Server clock: $($first.server_date)"
    $names = @{ kit = $Kit; server = $Server; profile = $profileName }
    $data = Expand-Value $client.data $names
    # The package's marker file (for some products it changes where the program keeps its files).
    $marker = [string]$Description.package.marker
    $markerPresent = $null
    if ($marker -ne '') {
        $markerPresent = Test-Path (Join-Path (Join-Path $Kit $Description.package.folder) $marker)
        if ($markerPresent) { Write-Host "marker ${marker}: present" } else { Write-Host "marker ${marker}: MISSING (it was in the kit; do not delete it)" }
    }
    $run = New-RunFolder 'client' "-$profileName"
    $program = Expand-Value $client.program $names
    $arguments = @($client.arguments | ForEach-Object { Expand-Value $_ $names })
    $run_json = Join-Path $run 'run.json'
    $record = [ordered]@{ role = 'client'; profile = $profileName; revisions = (Get-Revisions); server = $Server; start = (Now);
        program = $program; program_sha256 = (Get-FileHash -Algorithm SHA256 $program).Hash.ToLower(); arguments = $arguments;
        machine = (Get-MachineFacts); data = $data; marker_present = $markerPresent; clock = @($first); streams = @('client-stdout.txt', 'client-stderr.txt');
        end = ''; exit_code = $null }
    Write-Json $record $run_json
    Write-Host "Output: $run"
    $process = Start-Logged $program $arguments $run 'client'
    $sampler = Start-Sampler $run $process.Id @('client-stdout.txt', 'client-stderr.txt') @()
    Write-Host 'Running. Do not close this window. Close the game with its Quit (or the window''s X) at the end.'
    $process.WaitForExit()
    Stop-Sampler $sampler
    Write-Host "The game exited with $($process.ExitCode)"
    $record.end = Now
    $record.exit_code = $process.ExitCode
    $record.clock += @(Test-Ready $Server $client.ready)
    # The product's own files for this player (settings, the profile's folder), as they are at the end.
    $copied = @()
    foreach ($entry in @($client.collect)) {
        $source = Join-Path $data (Expand-Value $entry $names)
        if (-not (Test-Path $source)) { continue }
        $target = Join-Path (Join-Path $run 'data') (Expand-Value $entry $names)
        New-Item -ItemType Directory -Force -Path (Split-Path $target) | Out-Null
        Copy-Item -Path $source -Destination $target -Recurse -Force
        $copied += (Expand-Value $entry $names)
    }
    $record.collected = $copied
    Write-Json $record $run_json
    $zip = Compress-Run $run
    Write-Host "Collected: $zip"
}

if (($Action -eq 'server' -or $Action -like 'firewall-*') -and @($Description.roles) -notcontains 'server') {
    Write-Host "This machine's kit has the roles $(@($Description.roles) -join ', '), not server."; exit 2
}
if ($Action -eq 'client' -and @($Description.roles) -notcontains 'client') {
    Write-Host "This machine's kit has the roles $(@($Description.roles) -join ', '), not client."; exit 2
}
switch ($Action) {
    'server' { Invoke-Server }
    'client' { Invoke-Client }
    'firewall-allow' { Invoke-Firewall $true }
    'firewall-remove' { Invoke-Firewall $false }
    'sample' { Invoke-Sample }
}
