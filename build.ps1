param([switch]$Dependencies)
$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$true
Push-Location $PSScriptRoot
try {
    xmake f -y -p windows -a x64 -m releasedbg --runtimes=MT
    if ($Dependencies) { xmake -y -j 8 commonlibf4; return }
    xmake -y -j 8 ZX1AutoCraft
    $dll=Join-Path $PSScriptRoot 'dist/F4SE/Plugins/ZX1AutoCraft.dll'
    # Preserve length and header suffix offsets in MSVC diagnostics.
    $bytes=[IO.File]::ReadAllBytes($dll)
    $prefix=[Text.Encoding]::Latin1.GetString([Text.Encoding]::UTF8.GetBytes("$PSScriptRoot\"))
    $image=[Text.Encoding]::Latin1.GetString($bytes)
    $replacement=[Text.Encoding]::ASCII.GetBytes('ZX1AutoCraft/'.PadRight($prefix.Length,'/'))
    if ($replacement.Length -ne $prefix.Length) {throw 'Invalid diagnostic prefix length'}
    $start=0
    while (($pos=$image.IndexOf($prefix+'vendor\commonlibf4\include\',$start,[StringComparison]::Ordinal)) -ge 0) {
        $replacement.CopyTo($bytes,$pos)
        $start=$pos+$prefix.Length
    }
    [IO.File]::WriteAllBytes($dll,$bytes)
    Get-FileHash $dll
} finally { Pop-Location }
