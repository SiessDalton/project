@echo off
REM ============================================================
REM Fix TouchGFX wildcard texts in texts.xml
REM Designer's "Generate Assets" overwrites wildcards, this script restores them
REM ============================================================

set TEXTS_XML=%~dp0assets\texts\texts.xml

echo === Fixing wildcards in texts.xml ===

REM Use PowerShell to replace static text with wildcard markers
powershell -Command ^
  "$f = '%TEXTS_XML%';" ^
  "$c = Get-Content $f -Raw -Encoding UTF8;" ^
  "$c = $c -replace '<Text Id=\"__SingleUse_S0T8\"[^>]*>[^<]*<Translation Language=\"GB\">[^<]*</Translation>', '<Text Id=\"__SingleUse_S0T8\" Alignment=\"Left\" TypographyId=\"Typography_03\"><Translation Language=\"GB\">&lt;1&gt;</Translation>';" ^
  "$c = $c -replace '<Text Id=\"__SingleUse_5F3Y\"[^>]*>[^<]*<Translation Language=\"GB\">[^<]*</Translation>', '<Text Id=\"__SingleUse_5F3Y\" Alignment=\"Left\" TypographyId=\"Typography_02\"><Translation Language=\"GB\">&lt;1&gt;</Translation>';" ^
  "$c = $c -replace '<Text Id=\"__SingleUse_EK38\"[^>]*>[^<]*<Translation Language=\"GB\">[^<]*</Translation>', '<Text Id=\"__SingleUse_EK38\" Alignment=\"Left\" TypographyId=\"Typography_02\"><Translation Language=\"GB\">&lt;1&gt;</Translation>';" ^
  "[System.IO.File]::WriteAllText($f, $c, [System.Text.UTF8Encoding]::new($false))"

echo === Wildcards fixed ===
