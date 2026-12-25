# Installs `pib`, the whole Bible in your terminal, with a Start menu entry. No administrator needed.
#   irm https://baney75.github.io/power-in-the-blood/install.ps1 | iex
# From a USB kit it needs no internet. To remove: delete the folder it names and the Start menu entry.
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$url = 'https://baney75.github.io/power-in-the-blood/get'
$chip = if ($env:PROCESSOR_ARCHITEW6432) { $env:PROCESSOR_ARCHITEW6432 } else { $env:PROCESSOR_ARCHITECTURE }
$name = switch ($chip) { 'ARM64' { 'power-windows-arm64.exe' } 'x86' { 'power-windows-x86.exe' } default { 'power-windows-x64.exe' } }
$dir = Join-Path $env:LOCALAPPDATA 'Power in the Blood'
$exe = Join-Path $dir 'pib.exe'
New-Item -ItemType Directory -Force $dir | Out-Null

$local = if ($PSScriptRoot) { Join-Path $PSScriptRoot "programs\$name" }
if ($local -and (Test-Path $local)) {
  Copy-Item $local $exe -Force
} else {
  [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
  $new = "$exe.new"
  Invoke-WebRequest "$url/$name" -OutFile $new -UseBasicParsing
  Invoke-WebRequest "$url/SHA256SUMS" -OutFile "$exe.sums" -UseBasicParsing
  $line = Get-Content "$exe.sums" | Where-Object { $_ -match " \*?$([regex]::Escape($name))$" }
  Remove-Item "$exe.sums"
  if (-not $line -or ($line -split ' ')[0] -ne (Get-FileHash $new -Algorithm SHA256).Hash) {
    Remove-Item $new
    throw "The download doesn't match its checksum, so nothing was installed. Try again."
  }
  Move-Item $new $exe -Force
}

# The command was called power at first.
$old = Join-Path $dir 'power.exe'
if (Test-Path $old) { Remove-Item $old }

$path = [Environment]::GetEnvironmentVariable('Path', 'User')
if (($path -split ';') -notcontains $dir) {
  [Environment]::SetEnvironmentVariable('Path', (@($path, $dir) | Where-Object { $_ }) -join ';', 'User')
}
$env:Path += ";$dir"
$link = (New-Object -ComObject WScript.Shell).CreateShortcut((Join-Path ([Environment]::GetFolderPath('Programs')) 'Power in the Blood.lnk'))
$link.TargetPath = $exe
$link.Save()

Write-Host "Installed $exe"
& $exe john 3:16
Write-Host "`nType pib to read, or open Power in the Blood from the Start menu."
