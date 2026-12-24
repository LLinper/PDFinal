param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Debug',
    [ValidateSet('Handshake', 'Battle', 'Disconnect', 'Chapter', 'ChapterLoss', 'RewardDrop', 'ReadyDrop')]
    [string]$Scenario = 'Handshake'
)

$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot "../bin/$Configuration/tests.exe")).Path
$mode = @{
    Handshake = '--lan'
    Battle = '--lan-battle'
    ChapterLoss = '--lan-chapter-loss'
    Chapter = '--lan-chapter'
    RewardDrop = '--lan-reward-drop'
    ReadyDrop = '--lan-ready-drop'
    Disconnect = '--lan-drop'
}[$Scenario]

# Keep the process handle: Windows PowerShell 5.1 can lose the exit code
# with Start-Process -PassThru and redirected output.
$hostProcess = New-Object System.Diagnostics.Process
$started = $false
try {
    $hostProcess.StartInfo.FileName = $exe
    $hostProcess.StartInfo.Arguments = "$mode-host 0"
    $hostProcess.StartInfo.UseShellExecute = $false
    $hostProcess.StartInfo.CreateNoWindow = $true
    $hostProcess.StartInfo.RedirectStandardOutput = $true
    $hostProcess.StartInfo.RedirectStandardError = $true
    $started = $hostProcess.Start()
    if (-not $started) { throw 'Could not start the LAN host.' }

    $stderr = $hostProcess.StandardError.ReadToEndAsync()
    $ready = $hostProcess.StandardOutput.ReadLineAsync()
    if (-not $ready.Wait(5000) -or $ready.Result -cnotmatch '^listening=(\d+)$') {
        throw 'Host did not report a port.'
    }
    $port = $Matches[1]
    # Drain stdout during the guest run so a full snapshot trace cannot block the host.
    $stdout = $hostProcess.StandardOutput.ReadToEndAsync()
    $guestState = @(& $exe "$mode-guest" 127.0.0.1 $port)
    $guestExit = $LASTEXITCODE
    if (-not $hostProcess.WaitForExit(5000)) { throw 'LAN host timed out.' }
    $hostExit = $hostProcess.ExitCode
    if ($guestExit -ne 0 -or $hostExit -ne 0) {
        throw "LAN smoke failed (host=$hostExit, guest=$guestExit). $($stderr.Result)"
    }

    $hostLog = @($stdout.Result.TrimEnd([char[]]"`r`n") -split '\r?\n')
    if (($hostLog -join "`n") -cne ($guestState -join "`n")) {
        throw 'The host and guest traces differ.'
    }
    switch ($Scenario) {
        'Handshake' {
            if ($hostLog.Count -ne 2 -or $hostLog[0] -ceq $hostLog[1] -or
                @($hostLog -cnotmatch '^round=\d+ checksum=[0-9a-f]{8}$').Count -ne 0) {
                throw 'Expected two different handshake snapshots.'
            }
            Write-Output "Host / guest opening state: $($hostLog[0])"
            Write-Output "Host / guest after request: $($hostLog[1])"
            Write-Output 'LAN smoke passed.'
        }
        'Battle' {
            if ($hostLog[-1] -cnotmatch '^result=victory steps=([1-9]\d*) events=[1-9]\d*$') {
                throw 'Expected a completed battle with a victory summary.'
            }
            $steps = [int]$Matches[1]
            $snapshot = '^round=\d+ checksum=[0-9a-f]{8} payload=(?:[0-9a-f]{2})+$'
            if ($hostLog.Count -ne ($steps + 2) -or
                @($hostLog[0..$steps] -cnotmatch $snapshot).Count -ne 0) {
                throw 'Expected an opening snapshot and one snapshot per command.'
            }
            Write-Output "Matched $($steps + 1) serialized snapshots."
            Write-Output $hostLog[-1]
        }
        'ChapterLoss' {
            if ($hostLog.Count -ne 2 -or $hostLog[-1] -notmatch '^node=0 phase=4 .*hp=0,0 ') { throw 'Team defeat failed' }
            Write-Output 'Team defeat OK'
        }
        'Chapter' {
            $route = ($hostLog | ForEach-Object { $_ -replace '^node=(\d) phase=(\d) .*$', '$1.$2' }) -join ','
            if ($route -cne '0.0,0.2,0.3,1.0,1.2,1.3,2.2,2.3,3.0,3.2,3.3,4.0,4.2,4.3,5.3,6.0,6.4') {
                throw "Unexpected chapter trace: $route"
            }
            Write-Output "Matched 17 chapter stages. $($hostLog[-1])"
        }
        'RewardDrop' {
            if ($hostLog[-1] -ne 'disconnected' -or $hostLog[-2] -notmatch '^node=0 phase=2 ') { throw 'Reward disconnect failed' }
            Write-Output 'Reward disconnect OK'
        }
        'ReadyDrop' {
            if ($hostLog[-1] -ne 'disconnected' -or $hostLog[-2] -notmatch '^node=0 phase=3 ') { throw 'Ready disconnect failed' }
            Write-Output 'Ready disconnect OK'
        }
        'Disconnect' {
            if ($hostLog.Count -ne 1 -or $hostLog[0] -cne 'disconnected') {
                throw 'Expected a confirmed disconnect.'
            }
            Write-Output $hostLog[0]
        }
    }
} finally {
    if ($started -and -not $hostProcess.HasExited) {
        $hostProcess.Kill()
        $hostProcess.WaitForExit()
    }
    $hostProcess.Dispose()
}
