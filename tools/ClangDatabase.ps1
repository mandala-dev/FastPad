# Generate clangd's database for the FastPad editor project from evaluated MSBuild metadata.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$project = Join-Path $root 'src\FastPad.vcxproj'
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$msbuild = & $vswhere -latest -products '*' -requires Microsoft.Component.MSBuild -find 'MSBuild\Current\Bin\MSBuild.exe' | Select-Object -First 1
if (!$msbuild) { throw 'MSBuild from Visual Studio 2022 is required.' }
$metadata = & $msbuild $project /nologo /p:Platform=x64 /p:Configuration=Release /getProperty:IncludePath /getItem:ClCompile
if ($LASTEXITCODE) { throw 'Unable to evaluate FastPad.vcxproj.' }
$metadata = ($metadata -join "`n") | ConvertFrom-Json
$commands = foreach ($source in $metadata.Items.ClCompile) {
    $arguments = @('clang-cl', '--target=x86_64-pc-windows-msvc', '/c', '/MT', '/EHsc')
    if ($source.Extension -ne '.c') { $arguments += '/std:c++latest' }
    foreach ($define in ($source.PreprocessorDefinitions -split ';')) {
        if ($define) { $arguments += "/D$define" }
    }
    foreach ($include in (("$($source.AdditionalIncludeDirectories);$($metadata.Properties.IncludePath)") -split ';')) {
        if ($include) { $arguments += "/I$include" }
    }
    foreach ($header in ($source.ForcedIncludeFiles -split ';')) {
        if ($header) { $arguments += "/FI$header" }
    }
    [ordered]@{ directory = (Split-Path $project); file = $source.FullPath; arguments = $arguments + $source.FullPath }
}
$target = Join-Path $root 'compile_commands.json'
[IO.File]::WriteAllText($target, (ConvertTo-Json -InputObject @($commands) -Depth 4))
Write-Host "Wrote $($commands.Count) compile commands to $target."
