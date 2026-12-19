param([Parameter(Mandatory)][string]$Build)
$ErrorActionPreference = 'Stop'
$program = (Resolve-Path (Join-Path $Build 'n5_store.exe')).Path
$root = Join-Path $env:TEMP ("sr5-" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $root | Out-Null
# Hai tien trinh rieng biet cung dung thu muc moi, khong ghi vao kho nguoi dung.
function Invoke-StorePair([string]$action) {
    $jobs = foreach ($i in 1,2) {
        $dest = Join-Path $root "result$i.txt"
        Start-Process -FilePath $program -ArgumentList @('drafttest',$action) -WorkingDirectory $root -WindowStyle Hidden -RedirectStandardOutput $dest -PassThru
    }
    foreach ($job in $jobs) {
        if (!$job.WaitForExit(15000) -or $job.ExitCode -ne 0) { throw "worker failed" }
    }
    foreach ($i in 1,2) { Get-Content -LiteralPath (Join-Path $root "result$i.txt") }
}
$ids = @(Invoke-StorePair 'allocate' | Sort-Object)
if (($ids -join ',') -ne 'D000001,D000002') { throw "duplicate allocation $ids" }
$result = @(Invoke-StorePair 'D000001' | Sort-Object)
if (($result -join ',') -ne 'ALREADY_SAVED,SAVED') { throw "unexpected status $result" }
$snapshot = Get-Content -Raw -LiteralPath (Join-Path $root 'drafttest/drafts/D000001.json') | ConvertFrom-Json
if ($snapshot.revision -ne 1 -or $snapshot.id -ne 'D000001') { throw "invalid file" }
Write-Output "PASS M51 concurrent allocation and save $result"

# Tien trinh thu ba doc tep khong cho thay ten. Mo lai tu tien trinh moi sau khi luu.
$path = Join-Path $root 'drafttest/drafts/D000002.json'
$handle = [System.IO.File]::Open($path,'Open','Read','ReadWrite')
try {
    $out = Join-Path $root 'delayed.txt'
    $job = Start-Process -FilePath $program -ArgumentList @('drafttest','D000002') -WorkingDirectory $root -WindowStyle Hidden -RedirectStandardOutput $out -PassThru
    Start-Sleep -Milliseconds 75
} finally {
    $handle.Dispose()
}
if (!$job.WaitForExit(15000) -or $job.ExitCode -ne 0 -or (Get-Content $out) -ne 'SAVED') { throw "delayed replace failed" }
$again = & $program (Join-Path $root 'drafttest') D000002
if ($LASTEXITCODE -ne 0 -or $again -ne "ALREADY_SAVED") { throw "restart failed" }
Write-Output "PASS delayed replace and process restart"
