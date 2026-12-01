param([Parameter(Mandatory)][string]$Destination)
# Keep LLVM's complete distribution, including resource headers and license.
$ErrorActionPreference = 'Stop'
$name = 'clangd-windows-23.1.0.zip'
$url = "https://github.com/clangd/clangd/releases/download/23.1.0/$name"
$digest = '23412A240756A162E7B98A282F36AA2A23A88DB5CE16A0CBC4FEF7253768C810'
New-Item -ItemType Directory -Force -Path $Destination | Out-Null
$archive = Join-Path (Resolve-Path $Destination) $name
if (!(Test-Path -LiteralPath $archive) -or (Get-FileHash -LiteralPath $archive).Hash -ne $digest) {
    $download = "$archive.$([guid]::NewGuid()).tmp"
    try {
        Invoke-WebRequest -UseBasicParsing $url -OutFile $download
        if ((Get-FileHash -LiteralPath $download).Hash -ne $digest) { throw 'clangd archive checksum mismatch.' }
        Move-Item -LiteralPath $download -Destination $archive -Force
    } finally {
        if (Test-Path -LiteralPath $download) { Remove-Item -LiteralPath $download }
    }
}
$archive
