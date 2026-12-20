param([string]$Compiler='clang++.exe')
$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
$prior=@($env:TEMP,$env:TMP)
try{
    New-Item -ItemType Directory -Force -Path out | Out-Null
    $env:TEMP=$env:TMP=(Resolve-Path out).Path
    $flags=@('-target','x86_64-w64-mingw32','-std=c++23','-O2','-shared','-static','-s','-DUNICODE','-D_UNICODE','-DWINVER=0x0A00','-D_WIN32_WINNT=0x0A00','-DNTDDI_VERSION=0x0A000008','-D__USE_MINGW_ANSI_STDIO=0','-Wl,--exclude-all-symbols')
    & $Compiler @flags Taskbar.cpp exports.def -o out/SmartTaskbar.Xaml.dll -lgdi32 -lole32 -loleaut32 -lruntimeobject -luuid
    if ($LASTEXITCODE) { throw 'Native compilation failed' }
    Get-Item out/SmartTaskbar.Xaml.dll | Select-Object Name,Length
}finally{
    $env:TEMP,$env:TMP=$prior
    Pop-Location
}



