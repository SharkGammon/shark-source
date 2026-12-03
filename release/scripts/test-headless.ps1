# test-headless.ps1 - short computer-vs-computer match + analysis with the package exe on a clean PATH.
# Always uses its own scratch preferences folder (-s), never the real user profile.
param([string]$Pkg,[string]$Work)
New-Item -ItemType Directory -Force "$Work\prefs","$Work\cwd" | Out-Null
$sgf = "$Work\m.sgf"
$cmds = @('',
 'set player 0 gnubg','set player 1 gnubg',
 'set player 0 chequerplay evaluation plies 0','set player 0 cubedecision evaluation plies 0',
 'set player 1 chequerplay evaluation plies 0','set player 1 cubedecision evaluation plies 0',
 'set automatic game on','set automatic roll on',
 'new match 1','play',
 ('save match "' + $sgf + '"'),
 'set analysis chequerplay evaluation plies 2','analyse match','show statistics match','quit')
$old=$env:PATH; $env:PATH='C:\Windows\System32;C:\Windows'
Push-Location "$Work\cwd"
$o = ($cmds -join "`n") | & "$Pkg\bin\gnubg.exe" -t -q -r -s "$Work\prefs" 2>&1 | Out-String
Pop-Location; $env:PATH=$old
$o | Set-Content "$Work\headless.out"
"exit={0}; match file saved: {1}; couldn't find: {2}; statistics shown: {3}" -f $LASTEXITCODE,(Test-Path $sgf),($o -match "couldn't find"),($o -match 'Checker play statistics')
