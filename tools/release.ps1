# Usage: tools\release.cmd [-Version X.Y.Z] [-Draft] [-DryRun]
#
# Publishes a FastRoute release on GitHub in one go:
#   1. checks: on main, working tree clean, gh logged in, CHANGELOG.md has entries under [Unreleased]
#   2. sets project(VERSION) in CMakeLists.txt (when -Version is given) and turns the
#      [Unreleased] section of CHANGELOG.md into "## [X.Y.Z] - <date>" with a fresh empty [Unreleased]
#   3. builds the installer and the portable ZIP (tools\package.cmd)
#   4. commits "Release X.Y.Z", tags vX.Y.Z, pushes main and the tag
#   5. creates the GitHub release vX.Y.Z with both files; its notes are that changelog section,
#      which the in-app update dialog shows as "what's new"
#
#   -Draft   create the release as a draft (the in-app update check ignores drafts until published)
#   -DryRun  do steps 1-3 only, then print what would be published; undo with: git checkout -- CMakeLists.txt CHANGELOG.md
#
# One-time setup: gh auth login   (GitHub CLI; winget install GitHub.cli)
param(
    [string]$Version,
    [switch]$Draft,
    [switch]$DryRun
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')

function Fail($msg) { Write-Host "release: $msg" -ForegroundColor Red; exit 1 }
function Run($exe) {
    & $exe @args
    if ($LASTEXITCODE -ne 0) { Fail "$exe $($args -join ' ') failed ($LASTEXITCODE)" }
}

# --- 1. checks ---------------------------------------------------------------------------------
$branch = (git rev-parse --abbrev-ref HEAD).Trim()
if ($branch -ne 'main') { Fail "on branch '$branch'; releases are made from main" }
if (git status --porcelain) { Fail 'working tree has uncommitted changes; commit or stash them first' }
if (-not $DryRun) {
    gh auth status *> $null
    if ($LASTEXITCODE -ne 0) { Fail 'GitHub CLI is not logged in: run  gh auth login' }
}

$cmake = Get-Content CMakeLists.txt -Raw
$m = [regex]::Match($cmake, 'project\(FastRoute VERSION ([0-9]+\.[0-9]+\.[0-9]+)')
if (-not $m.Success) { Fail 'could not read project(VERSION) from CMakeLists.txt' }
$current = $m.Groups[1].Value
if (-not $Version) { $Version = $current }
if ($Version -notmatch '^[0-9]+\.[0-9]+\.[0-9]+$') { Fail "version '$Version' is not X.Y.Z" }
$tag = "v$Version"

git fetch --tags --quiet origin
if (git tag --list $tag) { Fail "tag $tag already exists; pass a new -Version" }

$changelog = Get-Content CHANGELOG.md -Raw
$um = [regex]::Match($changelog, '(?ms)^## \[Unreleased\][^\n]*\n(.*?)(?=^## \[|\z)')
if (-not $um.Success) { Fail 'CHANGELOG.md has no "## [Unreleased]" section' }
$notes = $um.Groups[1].Value.Trim()
if (-not ($notes -match '(?m)^\s*[-*] ')) { Fail 'the [Unreleased] section of CHANGELOG.md has no entries' }

Write-Host "=== FastRoute $Version ($tag)" -ForegroundColor Cyan
Write-Host $notes
Write-Host ''

# --- 2. version + changelog --------------------------------------------------------------------
$utf8 = New-Object System.Text.UTF8Encoding $false
if ($Version -ne $current) {
    $cmake = $cmake.Substring(0, $m.Groups[1].Index) + $Version + $cmake.Substring($m.Groups[1].Index + $m.Groups[1].Length)
    [IO.File]::WriteAllText((Resolve-Path CMakeLists.txt), $cmake, $utf8)
}
$date = Get-Date -Format 'yyyy-MM-dd'
$section = "## [Unreleased]`n`n## [$Version] - $date`n`n$notes`n`n"
$changelog = $changelog.Substring(0, $um.Index) + $section + $changelog.Substring($um.Index + $um.Length)
[IO.File]::WriteAllText((Resolve-Path CHANGELOG.md), $changelog, $utf8)

# --- 3. build ----------------------------------------------------------------------------------
Run cmd /c tools\package.cmd
$setup = "dist\FastRoute-$Version-windows-Setup.exe"
$zip = "dist\FastRoute-$Version-windows-portable.zip"
foreach ($f in $setup, $zip) { if (-not (Test-Path $f)) { Fail "$f was not produced" } }

$notesFile = Join-Path $env:TEMP "FastRoute-$Version-notes.md"
[IO.File]::WriteAllText($notesFile, $notes, $utf8)

if ($DryRun) {
    Write-Host "`n=== Dry run: would commit, tag $tag, push, and publish $setup + $zip" -ForegroundColor Yellow
    Write-Host "Undo the version/changelog edits with: git checkout -- CMakeLists.txt CHANGELOG.md"
    exit 0
}

# --- 4. commit, tag, push ----------------------------------------------------------------------
Run git add CMakeLists.txt CHANGELOG.md
Run git commit -m "Release $Version"
Run git tag -a $tag -m "FastRoute $Version"
Run git push origin main
Run git push origin $tag

# --- 5. GitHub release ---------------------------------------------------------------------------
$ghArgs = @('release', 'create', $tag, $setup, $zip, '--title', "FastRoute $Version", '--notes-file', $notesFile, '--verify-tag')
if ($Draft) { $ghArgs += '--draft' }
Run gh @ghArgs
Remove-Item $notesFile -ErrorAction SilentlyContinue

Write-Host "`n=== Released $tag" -ForegroundColor Green
gh release view $tag --json url --jq .url
