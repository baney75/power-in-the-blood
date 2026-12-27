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
function Hash($file) {
    $sha = [Security.Cryptography.SHA256]::Create()
    $stream = [IO.File]::OpenRead($file)
    try { [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','') }
    finally { $stream.Dispose(); $sha.Dispose() }
}
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$old = Hash $exe
if ($env:PIB_CHECK -eq '0') {
    $ready = [Threading.EventWaitHandle]::OpenExisting('Local\pib-update-'+$env:PIB_PARENT)
    [void]$ready.Set()
    $ready.Dispose()
}
$meta = [Text.Encoding]::ASCII.GetString((Fetch ($target+'.release') 256))
if ($meta -cnotmatch '^([1-9][0-9]{0,11}) ([a-z0-9.-]+) ([a-f0-9]{64})\n?\z' -or $Matches[2] -cne $target) { throw 'Invalid release' }
$build = [long]$Matches[1]
$want = $Matches[3]
if ($build -lt [long]$env:PIB_BUILD) { throw 'Refusing older build' }
if ($build -eq [long]$env:PIB_BUILD) {
    if ($want -ne $old) { throw 'Conflicting builds' }
    [Console]::WriteLine('Already up to date.'); exit 0
}
[Console]::WriteLine('Update available: '+$build)
if ($env:PIB_CHECK -eq '1') { exit 0 }
try { $parent = [Diagnostics.Process]::GetProcessById([int]$env:PIB_PARENT) }
catch [ArgumentException] { $parent = $null }
if ($parent -and !$parent.WaitForExit(10000)) { throw 'Close pib and retry' }
$lock = $exe+'.update-lock'
$stage = $exe+'.'+[guid]::NewGuid().ToString('N')+'.exe'
$handle = [IO.FileStream]::new($lock,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None,4096,[IO.FileOptions]::DeleteOnClose)
try {
    if ((Hash $exe) -ne $old) { throw 'Installation changed' }
    $identity = @(& $exe --build)
    if ($LASTEXITCODE -or $identity.Count -ne 1 -or $identity[0] -cne ($env:PIB_BUILD+' '+$target)) { throw 'Installation changed' }
    [IO.File]::WriteAllBytes($stage,(Fetch $target 8388608))
    if ((Hash $stage) -ne $want) { throw 'Download checksum mismatch' }
    $identity = @(& $stage --build)
    if ($identity.Count -ne 1 -or $identity[0] -cne ($build.ToString()+' '+$target) -or $LASTEXITCODE) { throw 'Wrong reader' }
    $verse = & $stage john 3:16
    if ($LASTEXITCODE -or ($verse -join ' ') -notlike '*For God so loved the world*' -or (Hash $stage) -ne $want -or (Hash $exe) -ne $old) { throw 'Reader test failed or files changed' }
    [IO.File]::Replace($stage,$exe,($exe+'.previous'))
    [Console]::WriteLine('Installed build '+$build)
} finally {
    try { [IO.File]::Delete($stage) } finally { $handle.Dispose() }
}
