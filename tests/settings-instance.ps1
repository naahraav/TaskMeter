# Run in a desktop session with the monitor running and Settings closed.
param([string]$AppFolder=(Join-Path (Split-Path $PSScriptRoot) 'bin'))
$ErrorActionPreference='Stop'
$exe=(Resolve-Path (Join-Path $AppFolder 'TaskMeter.Settings.exe')).Path
$session=(Get-Process -Id $PID).SessionId
function Get-SettingsWindows {
    Get-Process -Name TaskMeter.Settings -ErrorAction SilentlyContinue |
        Where-Object { $_.SessionId -eq $session -and $_.MainWindowHandle -ne 0 }
}
if(!(Get-Process -Name TaskMeter -ErrorAction SilentlyContinue | Where-Object SessionId -eq $session)){
    throw 'Start the TaskMeter monitor before testing Settings.'
}
if(Get-Process -Name TaskMeter.Settings -ErrorAction SilentlyContinue | Where-Object SessionId -eq $session){
    throw 'Close Settings before running this test.'
}
$started=@()
try {
    foreach($round in 1,2){
        foreach($i in 1..8){
            $started+=Start-Process -FilePath $exe -ArgumentList '1' -WindowStyle Hidden -PassThru
        }
        $timeout=[DateTime]::UtcNow.AddSeconds(15)
        do {
            Start-Sleep -Milliseconds 80
            $windows=@(Get-SettingsWindows)
            if($windows.Count -gt 1){throw 'Multiple Settings windows appeared.'}
            $running=@($started | Where-Object { !$_.HasExited })
            if([DateTime]::UtcNow -gt $timeout){throw 'Expected one Settings process with one window.'}
        } until ($windows.Count -eq 1 -and $running.Count -eq 1)
        if($windows[0].Id -ne $running[0].Id){throw 'An unrelated window appeared.'}
        if($round -eq 1){$owner=$windows[0].Id}
        if($windows[0].Id -ne $owner){throw 'The second burst replaced the original window.'}
        if($started | Where-Object { $_.HasExited -and $_.ExitCode -ne 0 }){throw 'Settings failed during activation.'}
    }
    Write-Output 'TaskMeter kept one Settings window across two bursts of eight requests.'
} finally {
    foreach($item in $started){
        if(!$item.HasExited){
            $item.Refresh()
            if($item.CloseMainWindow()){[void]$item.WaitForExit(5000)}
        }
        $item.Dispose()
    }
}
