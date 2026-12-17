<#
.SYNOPSIS
    NovaFX - instala desde el Centro NovaFX: espera que OBS se cierre, instala y vuelve a abrir OBS.

.DESCRIPTION
    Lo lanza el plugin NovaFX justo antes de cerrar OBS. Corre sin permisos de administrador;
    solo el instalador se abre como administrador. OBS se vuelve a abrir como usuario normal.
#>
[CmdletBinding()]
param(
    [string]$Plugins,
    [switch]$Actualizar,
    [Parameter(Mandatory)][string]$ObsExe
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'NovaFX.Common.ps1')
$host.UI.RawUI.WindowTitle = 'NovaFX - Instalador'

Write-Nova 'NovaFX: esperando que OBS se cierre...' titulo
$limite = (Get-Date).AddMinutes(2)
while (Get-Process -Name 'obs64' -ErrorAction SilentlyContinue) {
    if ((Get-Date) -gt $limite) {
        Write-Nova 'OBS no se cerró. Ciérralo a mano y presiona Enter para seguir.' aviso
        Read-Host | Out-Null
        $limite = (Get-Date).AddMinutes(2)
    }
    Start-Sleep -Milliseconds 500
}

$install = Join-Path $PSScriptRoot 'install.ps1'
$argumentos = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$install`"", '-SinPreguntas', '-PausaAlFinal')
if ($Actualizar) { $argumentos += '-Actualizar' }
elseif ($Plugins) { $argumentos += @('-Plugins', $Plugins) }
$obsPath = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $ObsExe))
$argumentos += @('-ObsPath', "`"$obsPath`"")

try {
    Start-Process -FilePath 'powershell.exe' -ArgumentList $argumentos -Verb RunAs -Wait
} catch {
    Write-Nova 'No se dio permiso de administrador: no se instaló nada.' aviso
    Start-Sleep -Seconds 3
}

Write-Nova 'Abriendo OBS otra vez...' ok
Start-Process -FilePath $ObsExe -WorkingDirectory (Split-Path -Parent $ObsExe)
