# Build only. Run in the Python environment containing PlatformIO and Pillow.
# Arguments: -LocalArt, -PrepareOnly, -Work <path> or the Python CLI flags.
$ErrorActionPreference = 'Stop'
$scriptPath = Join-Path $PSScriptRoot 'tools/build.py'
[string[]]$buildArgs = foreach ($argument in $args) {
    switch ($argument) {
        '-LocalArt'    { '--local-art' }
        '-PrepareOnly' { '--prepare-only' }
        '-Work'        { '--work' }
        default        { $argument }
    }
}
& python $scriptPath @buildArgs
if ($LASTEXITCODE -ne 0) { throw "Build failed with code $LASTEXITCODE." }
