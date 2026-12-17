<#
.SYNOPSIS
    NovaFX - devuelve en JSON la última versión publicada de cada plugin.

.DESCRIPTION
    Lo usa el Centro NovaFX dentro de OBS. Solo escribe JSON por la salida estándar:
    [ { "id": "move", "version": "3.2.2", "asset": "...zip", "error": "" }, ... ]
    No instala ni cambia nada.
#>
[CmdletBinding()]
param(
    [string[]]$Plugins
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
try { [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12 } catch { }
try { [Console]::OutputEncoding = [Text.UTF8Encoding]::new($false) } catch { }

. (Join-Path $PSScriptRoot 'NovaFX.Common.ps1')
$raiz = Split-Path -Parent $PSScriptRoot
$manifest = Get-NovaManifest -Ruta (Join-Path $raiz 'plugins.json')

$ids = @()
if ($Plugins) { $ids = @($Plugins | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }

$salida = foreach ($p in $manifest.plugins) {
    if ($ids.Count -gt 0 -and $ids -notcontains $p.id) { continue }
    try {
        $tag = if ($p.PSObject.Properties['tag']) { $p.tag } else { $null }
        $patron = if ($p.PSObject.Properties['asset']) { $p.asset } else { $null }
        $r = Get-NovaRelease -Repo $p.repo -Tag $tag
        $a = Select-NovaAsset -Release $r -Patron $patron
        $nombreAsset = if ($a) { $a.name } else { '' }
        $avisoAsset = if ($a) { '' } else { 'sin zip de Windows' }
        [pscustomobject]@{ id = $p.id; version = [string]$r.tag_name; asset = $nombreAsset; error = $avisoAsset }
    } catch {
        [pscustomobject]@{ id = $p.id; version = ''; asset = ''; error = $_.Exception.Message }
        # Si GitHub nos limitó, no tiene sentido seguir consultando.
        if ($_.Exception.Message -match 'limitó') { break }
    }
}

$json = ConvertTo-Json -InputObject @($salida) -Depth 3 -Compress
[Console]::Out.Write($json)
