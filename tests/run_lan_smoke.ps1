param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Debug',
    [ValidateSet('Handshake', 'Battle', 'Disconnect')]
    [string]$Scenario = 'Handshake'
)

$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot "../bin/$Configuration/tests.exe")).Path
$hostOut = New-TemporaryFile
$hostErr = New-TemporaryFile
$hostProcess = $null

try {
    $mode = @{
        Handshake = '--lan'
        Battle = '--lan-battle'
        Disconnect = '--lan-drop'
    }[$Scenario]
    $processOptions = @{
        FilePath = $exe
        ArgumentList = "$mode-host", '0'
        PassThru = $true
        WindowStyle = 'Hidden'
        RedirectStandardOutput = $hostOut.FullName
        RedirectStandardError = $hostErr.FullName
    }
    $hostProcess = Start-Process @processOptions
    $deadline = [Diagnostics.Stopwatch]::StartNew()
    $port = $null
    while ($deadline.Elapsed.TotalSeconds -lt 5 -and -not $hostProcess.HasExited) {
        $line = Get-Content -LiteralPath $hostOut.FullName -TotalCount 1
        if ($line -match '^listening=(\d+)$') {
            $port = $Matches[1]
            break
        }
        Start-Sleep -Milliseconds 50
    }
    if (-not $port) {
        throw 'Host did not report a port.'
    }

    $guestState = @(& $exe "$mode-guest" 127.0.0.1 $port)
    if ($LASTEXITCODE -ne 0 -or -not $hostProcess.WaitForExit(5000) -or $hostProcess.ExitCode -ne 0) {
        throw 'The guest or host process failed the LAN smoke test.'
    }
    $hostLog = @(Get-Content -LiteralPath $hostOut.FullName | Select-Object -Skip 1)
    if ($Scenario -ne 'Handshake') {
        if (($hostLog -join [Environment]::NewLine) -cne ($guestState -join [Environment]::NewLine)) {
            throw 'The host and guest traces differ.'
        }
        if ($Scenario -eq 'Battle') {
            Write-Output "Matched $($hostLog.Count - 1) serialized snapshots."
        }
        Write-Output $hostLog[-1]
        return
    }
    $hostState = @($hostLog | Where-Object { $_ -like 'round=*' })
    if ($hostState.Count -ne 2 -or $guestState.Count -ne 2 -or
        $hostState[0] -ne $guestState[0] -or $hostState[1] -ne $guestState[1] -or
        $hostState[0] -eq $hostState[1]) {
        throw 'The host and guest snapshots differ or the battle state did not change.'
    }
    Write-Output "Host / guest opening state: $($hostState[0])"
    Write-Output "Host / guest after request: $($hostState[1])"
    Write-Output 'LAN smoke passed.'
} catch {
    Get-Content -LiteralPath $hostOut.FullName, $hostErr.FullName | Write-Host
    throw
} finally {
    if ($null -ne $hostProcess -and -not $hostProcess.HasExited) {
        Stop-Process -InputObject $hostProcess
    }
    Remove-Item -LiteralPath $hostOut.FullName, $hostErr.FullName
}
