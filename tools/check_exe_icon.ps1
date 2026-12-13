param([string]$Path, [string]$Out)

Add-Type -AssemblyName System.Drawing
if ([string]::IsNullOrWhiteSpace($Path)) {
    $Path = Join-Path $PSScriptRoot '..\build\fallout2-dialogue-editor.exe'
}
if ([string]::IsNullOrWhiteSpace($Out)) {
    $Out = Join-Path $PSScriptRoot '..\build\exe-icon-check.png'
}
$exe = (Resolve-Path $Path).Path
$ico = [System.Drawing.Icon]::ExtractAssociatedIcon($exe)
if ($null -eq $ico) { Write-Output 'NO_ICON'; exit 1 }
$bmp = $ico.ToBitmap()
$bmp.Save($Out, [System.Drawing.Imaging.ImageFormat]::Png)
Write-Output ("icon size: {0}x{1}" -f $bmp.Width, $bmp.Height)
Write-Output $Out
