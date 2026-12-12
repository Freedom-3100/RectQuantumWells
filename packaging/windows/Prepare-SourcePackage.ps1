param(
    [Parameter(Mandatory)][string]$SourceDirectory,
    [Parameter(Mandatory)][string]$LicenseDirectory,
    [Parameter(Mandatory)][string]$QtVersion,
    [Parameter(Mandatory)][string]$QCustomPlotDirectory
)

$ErrorActionPreference = 'Stop'

New-Item -ItemType Directory -Path $SourceDirectory, $LicenseDirectory | Out-Null
$projectArchive = Join-Path $SourceDirectory 'RectQuantumWells.zip'
git archive --format=zip --prefix=RectQuantumWells/ -o $projectArchive HEAD
if ($LASTEXITCODE -ne 0) { throw 'Could not archive RectQuantumWells sources' }
Copy-Item -LiteralPath $QCustomPlotDirectory -Destination (Join-Path $SourceDirectory 'QCustomPlot') -Recurse
Copy-Item -LiteralPath (Join-Path $QCustomPlotDirectory 'GPL.txt') -Destination (Join-Path $LicenseDirectory 'QCustomPlot-GPL.txt')

# SHA-256 values published on the Qt download pages for the matching SDK release.
$qtSourceHashes = [ordered]@{
    qtbase = '5b2e00eccaf5a4d8c14134ffa0ea8dfd0a35ae1ffc7f8d87fa4305a1ed23cf22'
    qtsvg = 'd594337feca84c26fb67fe87b85e6a5c12fda404b611d905f9d138210c311876'
    qttranslations = '021684c1a7937a9fabc3b056a6698ad5978794caf9ac190fd6cc11399e67c014'
}
$qtSeries = ([version]$QtVersion).ToString(2)
$qtPath = "archive/qt/$qtSeries/$QtVersion/submodules"

foreach ($module in $qtSourceHashes.Keys) {
    $archiveStem = "$module-everywhere-src-$QtVersion"
    $archive = Join-Path $SourceDirectory "$archiveStem.tar.xz"
    $relativeUrl = "$qtPath/$archiveStem.tar.xz"
    curl.exe --fail --location --silent --show-error --connect-timeout 10 --max-time 75 `
        "https://qt.mirror.constant.com/$relativeUrl" --output $archive
    if ($LASTEXITCODE -ne 0) {
        curl.exe --fail --location --silent --show-error --connect-timeout 10 --max-time 75 `
            "https://download.qt.io/$relativeUrl" --output $archive
    }
    if ($LASTEXITCODE -ne 0) { throw "Could not download $archiveStem" }
    if ((Get-FileHash -LiteralPath $archive).Hash -ine $qtSourceHashes[$module]) {
        throw "Qt source checksum mismatch for $archiveStem"
    }

    $moduleLicenses = Join-Path $LicenseDirectory $module
    New-Item -ItemType Directory -Path $moduleLicenses | Out-Null
    tar.exe -xf $archive -C $moduleLicenses --strip-components 2 "$archiveStem/LICENSES"
    if ($LASTEXITCODE -ne 0) { throw "Could not extract licenses from $archiveStem" }
}
