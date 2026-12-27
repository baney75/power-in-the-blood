$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$exe = $env:PIB_EXE
$target = $env:PIB_TARGET
$url = 'https://baney75.github.io/power-in-the-blood/get/'
function Fetch($name, $limit) {
    $r = [Net.HttpWebRequest]::Create($url + $name)
    $r.AllowAutoRedirect = $false
    $r.Timeout = $r.ReadWriteTimeout = 30000
    $response = $r.GetResponse()
    try {
        if ($response.StatusCode -ne 200 -or
            $response.ContentLength -gt $limit) { throw 'Invalid download length' }
        $reader = [IO.BinaryReader]::new($response.GetResponseStream())
        $data = $reader.ReadBytes($limit + 1)
        if (!$data.Length -or $data.Length -gt $limit -or ($response.ContentLength -ge 0 -and $data.Length -ne $response.ContentLength)) { throw 'Incomplete download' }
        return ,$data
    } finally { $response.Dispose() }
}
function Hash($file) { (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash }
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$old = Hash $exe
$meta = [Text.Encoding]::ASCII.GetString((Fetch ($target+'.release') 256))
if ($meta -cnotmatch '^([1-9][0-9]{0,11}) ([a-z0-9.-]+) ([a-f0-9]{64})\n?\z' -or $Matches[2] -cne $target) { throw 'Invalid release' }
$build = [long]$Matches[1]
$want = $Matches[3]
if ($build -lt [long]$env:PIB_BUILD) { throw 'Refusing older build' }
if ($build -eq [long]$env:PIB_BUILD) {
    if ($want -ne $old) { throw 'Conflicting builds' }
    Write-Host 'Already up to date.'; exit 0
}
Write-Host 'Update available:' $build
if ($env:PIB_CHECK -eq '1') { exit 0 }
$parent = Get-Process -Id $env:PIB_PARENT -ErrorAction SilentlyContinue
if ($parent -and !$parent.WaitForExit(10000)) { throw 'Close pib and retry' }
$lock = $exe+'.update-lock'
$stage = Join-Path $lock 'new.exe'
New-Item -Path $lock -ItemType Directory | Out-Null
try {
    if ((Hash $exe) -ne $old -or (& $exe --build) -cne ($env:PIB_BUILD+' '+$target)) { throw 'Installation changed' }
    [IO.File]::WriteAllBytes($stage,(Fetch $target 8388608))
    if ((Hash $stage) -ne $want) { throw 'Download checksum mismatch' }
    if ((& $stage --build) -cne ($build.ToString()+' '+$target) -or $LASTEXITCODE) { throw 'Wrong reader' }
    & $stage john 3:16 | Out-Null
    if ($LASTEXITCODE -or (Hash $exe) -ne $old -or (Hash $stage) -ne $want) { throw 'Reader test failed or files changed' }
    [IO.File]::Replace($stage,$exe,($exe+'.previous'))
    Write-Host 'Installed build' $build
} finally {
    if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage }
    [IO.Directory]::Delete($lock)
}
