<#
  make-package.ps1 - builds the portable SHARK package folder (and optionally the zip).

  Needs: Windows PowerShell 5.1, MSYS2 UCRT64 (for objdump and the GTK runtime files),
  a finished (PGO) gnubg.exe, and the installed data folder share\gnubg (including help).
  Nothing is downloaded or installed; the script only copies files.

  Example:
    powershell -ExecutionPolicy Bypass -File make-package.ps1 -Zip

  Switches for experiments (the release uses none of them):
    -WithAdwaita $false  leave out the Adwaita icons      -WithSvg $false  leave out the SVG loader + librsvg (NOT recommended: GTK theme assets are SVG)
    -AllLoaders   copy every gdk-pixbuf loader       -WithLocale  copy share\locale
#>
param(
  [string]$Root     = 'C:\TavlaProjesi',
  [string]$Msys     = 'C:\msys64\ucrt64',
  [string]$Exe      = 'C:\TavlaProjesi\speedtest\pgo_final\stage_final\c\TavlaProjesi\install\bin\gnubg.exe',
  [string]$DataDir  = 'C:\TavlaProjesi\install\share\gnubg',
  [string]$Out      = 'C:\TavlaProjesi\release\Shark-1.1',
  [string]$ZipPath  = '',
  [switch]$Zip,
  [bool]$WithAdwaita = $true, [bool]$WithSvg = $true, [switch]$AllLoaders, [switch]$WithLocale
)
$ErrorActionPreference = 'Stop'
function Say($m) { Write-Host $m }

if (-not (Test-Path $Exe))     { throw "exe not found: $Exe" }
if (-not (Test-Path "$DataDir\gnubg.wd")) { throw "data folder has no gnubg.wd: $DataDir" }
if (Test-Path $Out) { Remove-Item -Recurse -Force $Out }
New-Item -ItemType Directory -Force "$Out\bin", "$Out\share", "$Out\lib" | Out-Null

# 1. program + data + bots -----------------------------------------------------------------
Copy-Item $Exe "$Out\bin\gnubg.exe"
Copy-Item $DataDir "$Out\share\gnubg" -Recurse
Copy-Item "$Root\bots" "$Out\bots" -Recurse
Copy-Item "$Root\shark_bite.ini" "$Out\shark_bite.ini"

# 2. gdk-pixbuf loaders + cache ---------------------------------------------------------------
$keep = @('png', 'jpeg', 'gif', 'bmp', 'ico')            # what Shark and GTK really load
if ($WithSvg)    { $keep += 'svg' }
$ldSrc = "$Msys\lib\gdk-pixbuf-2.0\2.10.0"
$ldDst = "$Out\lib\gdk-pixbuf-2.0\2.10.0\loaders"
New-Item -ItemType Directory -Force $ldDst | Out-Null
$loaderFiles = @()
foreach ($f in Get-ChildItem "$ldSrc\loaders\*.dll") {
  $short = $f.BaseName -replace '^libpixbufloader-', '' -replace '^pixbufloader_', ''
  if ($AllLoaders -or $keep -contains $short) { Copy-Item $f.FullName $ldDst; $loaderFiles += $f.Name }
}
# loaders.cache: keep only the blocks of the copied loaders (paths in the MSYS2 cache are relative)
$cache = New-Object System.Collections.Generic.List[string]
foreach ($l in 0..5) { }  # header lines are comments; rewrite them below
$cache.Add('# GdkPixbuf Image Loader Modules file (SHARK package, reduced set of loaders)')
$block = @()
$emit = {
  param($b)
  if ($b.Count -gt 0 -and $b[0] -match 'loaders\\\\([^"\\]+\.dll)"') {
    if ($loaderFiles -contains $Matches[1]) { $cache.AddRange([string[]]$b); $cache.Add('') }
  }
}
foreach ($line in (Get-Content "$ldSrc\loaders.cache" | Select-Object -Skip 6)) {
  if ($line -eq '') { & $emit $block; $block = @() } else { $block += $line }
}
& $emit $block
[IO.File]::WriteAllLines("$Out\lib\gdk-pixbuf-2.0\2.10.0\loaders.cache", $cache, (New-Object Text.UTF8Encoding $false))
Say "loaders: $($loaderFiles -join ', ')"

# 3. GLib schemas (GTK file chooser etc.) -----------------------------------------------------
New-Item -ItemType Directory -Force "$Out\share\glib-2.0\schemas" | Out-Null
Copy-Item "$Msys\share\glib-2.0\schemas\gschemas.compiled" "$Out\share\glib-2.0\schemas"

# 4. icons / locale (optional, see header) ----------------------------------------------------
New-Item -ItemType Directory -Force "$Out\share\icons\hicolor" | Out-Null
Copy-Item "$Msys\share\icons\hicolor\index.theme" "$Out\share\icons\hicolor"
if ($WithAdwaita) { Copy-Item "$Msys\share\icons\Adwaita" "$Out\share\icons\Adwaita" -Recurse }
if ($WithLocale)  { Copy-Item "$Root\install\share\locale" "$Out\share\locale" -Recurse }

# 5. DLL closure (objdump) ----------------------------------------------------------------------
$env:PATH = "$Msys\bin;" + $env:PATH
function Get-Imports($f) {
  & objdump -p $f | Select-String 'DLL Name:' | ForEach-Object { ($_ -split 'DLL Name:')[1].Trim() }
}
$seen = @{}
$queue = New-Object System.Collections.Queue
$queue.Enqueue($Exe)
foreach ($l in $loaderFiles) { $queue.Enqueue("$ldDst\$l") }
if ($WithSvg) { $queue.Enqueue("$Msys\bin\librsvg-2-2.dll") }
while ($queue.Count) {
  $f = $queue.Dequeue()
  foreach ($d in (Get-Imports $f)) {
    $k = $d.ToLowerInvariant()
    if ($seen.ContainsKey($k)) { continue }
    $p = Join-Path "$Msys\bin" $d
    if (Test-Path $p) { $seen[$k] = $p; $queue.Enqueue($p) } else { $seen[$k] = $null }  # null = Windows system DLL
  }
}
# libgdk_pixbuf imports libtiff directly (the program does not start without these three)
foreach ($n in 'libtiff-6.dll', 'libjbig-0.dll', 'libLerc.dll') {
  if (-not $seen.ContainsKey($n.ToLowerInvariant())) { $seen[$n.ToLowerInvariant()] = "$Msys\bin\$n" }
}
$n = 0
foreach ($k in $seen.Keys) {
  if ($seen[$k]) { Copy-Item $seen[$k] "$Out\bin\$(Split-Path $seen[$k] -Leaf)"; $n++ }
}
Say "DLLs copied: $n"
$sys = ($seen.GetEnumerator() | Where-Object { -not $_.Value } | ForEach-Object { $_.Key } | Sort-Object) -join ' '
Say "Windows system DLLs used (not shipped): $sys"

# 6. licence files, README, launcher ----------------------------------------------------------
foreach ($f in 'COPYING', 'THIRD-PARTY-NOTICES.txt', 'SHARK-NOTICE.txt') { Copy-Item "$Root\docs\package\$f" "$Out\$f" }
Copy-Item "$PSScriptRoot\README.txt" "$Out\README.txt"
Copy-Item "$PSScriptRoot\Start Shark.bat" "$Out\Start Shark.bat"

# 7. report + zip -------------------------------------------------------------------------------
$size = (Get-ChildItem $Out -Recurse -File | Measure-Object Length -Sum).Sum
Say ("package: {0} ({1:N1} MB, {2} files)" -f $Out, ($size / 1MB), (Get-ChildItem $Out -Recurse -File).Count)
if ($Zip) {
  if (-not $ZipPath) { $ZipPath = (Split-Path $Out -Parent) + '\' + (Split-Path $Out -Leaf) + '-portable.zip' }
  if (Test-Path $ZipPath) { Remove-Item $ZipPath }
  Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
  # written by hand so that the entry names use "/" (ZipFile.CreateFromDirectory of .NET Framework uses "\")
  $top = Split-Path $Out -Leaf
  $fs = [IO.File]::Open($ZipPath, 'Create')
  $za = New-Object IO.Compression.ZipArchive($fs, [IO.Compression.ZipArchiveMode]::Create)
  $base = (Resolve-Path $Out).Path.TrimEnd('\')
  foreach ($f in Get-ChildItem $Out -Recurse -File) {
    $rel = $top + '/' + $f.FullName.Substring($base.Length + 1).Replace('\', '/')
    [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($za, $f.FullName, $rel, [IO.Compression.CompressionLevel]::Optimal)
  }
  $za.Dispose(); $fs.Dispose()
  Say ("zip: {0} ({1:N1} MB)" -f $ZipPath, ((Get-Item $ZipPath).Length / 1MB))
}





