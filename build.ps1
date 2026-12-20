param([string]$Compiler='clang++.exe',[switch]$ReuseNative,[switch]$RefreshIcon)
$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try {
    New-Item -ItemType Directory -Force -Path out | Out-Null
    if (!$ReuseNative) { & ./native.ps1 -Compiler $Compiler }
    $sdk=dotnet --list-sdks | Select-Object -Last 1
    if ($sdk -notmatch '^([\d.]+)[^ ]* \[(.*)\]') { throw "Install .NET SDK 8 or newer" }
    $csc = Join-Path $Matches[2] "$($Matches[1])\Roslyn\bincore\csc.dll"
    $fx = Join-Path $env:windir 'Microsoft.NET\Framework64\v4.0.30319'
    $common = @($csc, '/nologo','/noconfig','/nostdlib+','/langversion:latest','/utf8output','/optimize+','/deterministic+','/platform:x64','/win32manifest:app.manifest')
    foreach ($lib in 'mscorlib','System','System.Core','System.Drawing','System.Windows.Forms') { $common += "/r:$fx\$lib.dll" }
    if ($RefreshIcon) {
        dotnet @common /target:exe /main:Monogram /out:out/Monogram.exe Monogram.cs
        if ($LASTEXITCODE) { throw "Icon generator compilation failed" }
        & ./out/Monogram.exe
        if ($LASTEXITCODE) { throw "Icon generation failed" }
    }
    $files=Get-ChildItem -File | Where-Object { $_.Extension -in '.cpp','.inl','.cs','.manifest','.ps1','.ico','.def','.txt','.md' -or $_.Name -eq 'COPYING' }
    Compress-Archive -LiteralPath $files.FullName -DestinationPath out/sources.zip -Force
    dotnet @common /target:winexe /main:Program /win32icon:app.ico /resource:out/SmartTaskbar.Xaml.dll,SmartTaskbar.Xaml.dll /resource:out/sources.zip,sources.zip /out:out/SmartTaskbar.exe Bridge.cs Program.cs SettingsPanel.cs
    if ($LASTEXITCODE) { throw "App compilation failed" }
    dotnet @common /target:exe /out:out/ClockTest.exe ClockTest.cs
    if ($LASTEXITCODE) { throw "Test compilation failed" }
    dotnet @common /target:exe /out:out/Check.exe /resource:out/SmartTaskbar.Xaml.dll,SmartTaskbar.Xaml.dll Bridge.cs Check.cs
    if ($LASTEXITCODE) { throw "Smoke test compilation failed" }
    dotnet @common /target:exe /main:Preview /win32icon:app.ico /out:out/Preview.exe Bridge.cs SettingsPanel.cs Program.cs Preview.cs
    if ($LASTEXITCODE) { throw "Preview compilation failed" }
    Get-Item out/SmartTaskbar.exe | Select-Object FullName,Length
} finally { Pop-Location }
