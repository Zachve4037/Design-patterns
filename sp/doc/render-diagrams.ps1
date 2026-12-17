param(
    [Parameter(Mandatory = $true)]
    [string]$PlantUmlJar,
    [string]$Java = 'java',
    [string]$PdfLaTex = 'pdflatex'
)

$ErrorActionPreference = 'Stop'
$sourceDirectory = Split-Path -Parent $PSScriptRoot
$imageDirectory = Join-Path $PSScriptRoot 'img'
$temporaryDirectory = Join-Path ([System.IO.Path]::GetTempPath()) ('nv-uml-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $temporaryDirectory | Out-Null
$sources = @(Get-ChildItem -LiteralPath $sourceDirectory -Filter '*.puml' |
    Where-Object Name -ne 'matching-engine-astah.puml' |
    Select-Object -ExpandProperty FullName)

# Keep the PNG previews and the vector PDF assets in sync with the same sources.
& $Java -jar $PlantUmlJar --check-before-run --png -charset UTF-8 --output-dir $imageDirectory @sources
if ($LASTEXITCODE -ne 0) { throw 'PlantUML PNG export failed.' }
& $Java -jar $PlantUmlJar --check-before-run -tlatex -charset UTF-8 --output-dir $temporaryDirectory @sources
if ($LASTEXITCODE -ne 0) { throw 'PlantUML LaTeX export failed.' }

foreach ($diagram in Get-ChildItem -LiteralPath $temporaryDirectory -Filter '*.tex') {
    $tex = [System.IO.File]::ReadAllText($diagram.FullName)
    $tex = $tex.Replace('\documentclass[tikz]{standalone}', '\documentclass[tikz,border=2pt]{standalone}')
    $tex = $tex.Replace('\usepackage[T1]{fontenc}', "\usepackage[T1]{fontenc}`n\usepackage{lmodern}`n\renewcommand{\familydefault}{\sfdefault}")
    [System.IO.File]::WriteAllText($diagram.FullName, $tex, [System.Text.UTF8Encoding]::new($false))
    $compileOutput = & $PdfLaTex -interaction=nonstopmode -halt-on-error "-output-directory=$temporaryDirectory" $diagram.FullName 2>&1
    if ($LASTEXITCODE -ne 0) {
        $compileOutput | Select-Object -Last 35 | Write-Output
        throw "LaTeX export failed for $($diagram.Name). Diagnostics: $temporaryDirectory"
    }
    Copy-Item -LiteralPath (Join-Path $temporaryDirectory ($diagram.BaseName + '.pdf')) -Destination $imageDirectory
    Write-Output "Rendered $($diagram.BaseName)"
}

# The build directory is retained under the system temp directory for diagnostics.
Write-Output "Diagram build files: $temporaryDirectory"
