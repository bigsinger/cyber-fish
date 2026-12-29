# 只编译。使用已安装 requirements.txt 中依赖的 Python 环境。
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
