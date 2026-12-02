param([string]$Platform,[string]$Output)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$Output = [IO.Path]::GetFullPath($Output)
New-Item -ItemType Directory -Force $Output | Out-Null
$src = "$root\third-party\cppcheck-2.22.0"
if (!(Test-Path "$src\CMakeLists.txt")) {
    $src = "$root\obj\review-source-$Platform"
    if (!(Test-Path "$src\.git")) {
        git clone --quiet --depth 1 --branch 2.22.0 https://github.com/cppcheck-opensource/cppcheck.git $src
        if ($LASTEXITCODE) { throw 'Could not fetch Cppcheck 2.22.0.' }
    }
    if ((git -C $src rev-parse HEAD) -ne 'a436ca35ed1887bee789765122b65ed2d7a7e045') { throw 'Unexpected Cppcheck revision.' }
}
$build = "$root\obj\review-engine-$Platform"
if ($Platform -eq 'x64') { $build = "$root\obj\review-engine" }
cmake -S $src -B $build -G 'Visual Studio 17 2022' -A $Platform -DUSE_MATCHCOMPILER=Off -DDISABLE_DMAKE=ON
if ($LASTEXITCODE) { throw 'Cppcheck configuration failed.' }
cmake --build $build --config Release --target cppcheck -- /m:3 "/p:ForceImportBeforeCppTargets=$PSScriptRoot\CppcheckRuntime.props"
if ($LASTEXITCODE) { throw 'Cppcheck build failed.' }
$review = "$root\obj\review-window-$Platform"
cmake -S "$root\src\Review" -B $review -G 'Visual Studio 17 2022' -A $Platform "-DCPPCHECK_SOURCE:PATH=$src"
if ($LASTEXITCODE) { throw 'Review window configuration failed.' }
cmake --build $review --config Release --target FastPadReview
if ($LASTEXITCODE) { throw 'Review window compilation failed.' }
Copy-Item "$review\Release\FastPadReview.exe" $Output -Force
$dest = "$Output\cppcheck"
New-Item -Force -ItemType Directory "$dest\cfg" | Out-Null
Copy-Item "$build\bin\Release\cppcheck.exe","$src\COPYING" $dest -Force
Copy-Item "$src\cfg\std.cfg" "$dest\cfg" -Force
$notices = @('Cppcheck 2.22.0', 'Source: https://github.com/cppcheck-opensource/cppcheck/tree/2.22.0')
foreach ($lib in 'simplecpp','tinyxml2','picojson') {
    $notices += $lib
    $notices += Get-Content "$src\externals\$lib\LICENSE" -Raw
}
$notices | Set-Content -Encoding UTF8 "$dest\NOTICES.txt"

