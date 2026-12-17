<#
.SYNOPSIS
    NovaFX Pack - instala los mejores plugins gratis de OBS en un solo paso.

.DESCRIPTION
    Descarga cada plugin desde la release oficial de su autor en GitHub y lo instala en OBS.
    NovaFX no redistribuye binarios de terceros: todo viene de la fuente original.

.PARAMETER Perfil
    'esencial' o 'completo' (ver plugins.json).

.PARAMETER Plugins
    Lista de ids a instalar, por ejemplo: -Plugins move,composite-blur

.PARAMETER Actualizar
    Actualiza los plugins que NovaFX ya instaló.

.PARAMETER Forzar
    Reinstala aunque la versión instalada sea la última.

.PARAMETER SinPreguntas
    No muestra el menú ni pide confirmación (usa el perfil esencial si no indicas otro).

.PARAMETER SoloSimular
    Muestra qué descargaría e instalaría sin tocar nada.

.PARAMETER PausaAlFinal
    Espera un Enter antes de cerrar (lo usa el Centro NovaFX para que se alcance a leer el resumen).

.EXAMPLE
    .\install.ps1 -Perfil esencial
.EXAMPLE
    .\install.ps1 -Plugins move,waveform -SinPreguntas
#>
[CmdletBinding()]
param(
    [ValidateSet('esencial', 'completo')][string]$Perfil,
    [string[]]$Plugins,
    [switch]$Actualizar,
    [switch]$Forzar,
    [switch]$SinPreguntas,
    [switch]$SoloSimular,
    [switch]$PausaAlFinal,
    [string]$ObsPath
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'   # Invoke-WebRequest es muchísimo más rápido sin barra de progreso.
try { [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12 } catch { }

. (Join-Path $PSScriptRoot 'NovaFX.Common.ps1')
$raizRepo = Split-Path -Parent $PSScriptRoot
$manifest = Get-NovaManifest -Ruta (Join-Path $raizRepo 'plugins.json')

# --- Permisos de administrador (OBS vive en Program Files) -----------------------------------
if (-not $SoloSimular -and -not (Test-NovaAdmin)) {
    Write-Nova 'Pidiendo permisos de administrador para instalar en la carpeta de OBS...' aviso
    $argumentos = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$PSCommandPath`"")
    foreach ($p in $PSBoundParameters.GetEnumerator()) {
        if ($p.Value -is [switch]) { if ($p.Value) { $argumentos += "-$($p.Key)" } }
        elseif ($p.Value -is [array]) { $argumentos += "-$($p.Key)"; $argumentos += ($p.Value -join ',') }
        else { $argumentos += "-$($p.Key)"; $argumentos += "`"$($p.Value)`"" }
    }
    Start-Process -FilePath 'powershell.exe' -ArgumentList $argumentos -Verb RunAs
    return
}

# Guarda todo lo que pasa en un log, para poder revisar cualquier error después.
$log = $null
if (-not $SoloSimular) {
    try {
        $dirLog = Join-Path $env:ProgramData 'NovaFX'
        if (-not (Test-Path -LiteralPath $dirLog)) { New-Item -ItemType Directory -Path $dirLog -Force | Out-Null }
        $log = Join-Path $dirLog 'instalador.log'
        Start-Transcript -LiteralPath $log -Force | Out-Null
    } catch { $log = $null }
}

Write-Host ''
Write-Nova "=== $($manifest.nombre) v$($manifest.version) ===" titulo
Write-Nova 'Plugins gratis de la comunidad, descargados desde sus autores.' info
Write-Host ''

# --- OBS ---------------------------------------------------------------------------------------
if (-not $ObsPath) { $ObsPath = Get-NovaObsPath }
if (-not $ObsPath) {
    if ($SoloSimular) {
        $ObsPath = 'C:\Program Files\obs-studio'
        Write-Nova "No encontré OBS; en la simulación uso $ObsPath" aviso
    } else {
        throw 'No encontré OBS Studio. Instálalo desde https://obsproject.com o indica la carpeta con -ObsPath.'
    }
} else {
    $versionObs = Get-NovaObsVersion -ObsPath $ObsPath
    $textoVersion = if ($versionObs) { " (versión $versionObs)" } else { '' }
    Write-Nova "OBS encontrado en $ObsPath$textoVersion" ok
    if ($versionObs -and $versionObs -lt [version]$manifest.obsMinimo) {
        Write-Nova "Tu OBS es más antiguo que $($manifest.obsMinimo). Actualízalo: los plugins nuevos pueden no cargar." aviso
    }
}
$carpetaPluginsNueva = Join-Path $env:ProgramData 'obs-studio/plugins'
$obsMayor = 0
if ((Get-Variable -Name versionObs -ErrorAction SilentlyContinue) -and $versionObs) { $obsMayor = $versionObs.Major }

# --- Qué instalar ------------------------------------------------------------------------------
$registro = Read-NovaRegistro
$porId = @{}
foreach ($p in $manifest.plugins) { $porId[$p.id] = $p }

$seleccion = @()
if ($Actualizar) {
    $seleccion = @($registro.Keys | Where-Object { $porId.ContainsKey($_) })
    if ($seleccion.Count -eq 0) { Write-Nova 'NovaFX todavía no ha instalado nada. Usa un perfil primero.' aviso; return }
} elseif ($Plugins) {
    $seleccion = @($Plugins | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ })
} elseif ($Perfil) {
    $seleccion = @($manifest.perfiles.$Perfil.plugins)
} elseif ($SinPreguntas) {
    $seleccion = @($manifest.perfiles.esencial.plugins)
} else {
    Write-Nova '¿Qué quieres instalar?' titulo
    Write-Host "   1) Esencial  - $($manifest.perfiles.esencial.descripcion)"
    Write-Host "   2) Completo  - $($manifest.perfiles.completo.descripcion)"
    Write-Host '   3) Elegir uno por uno'
    Write-Host '   4) Actualizar lo que ya instalé'
    Write-Host '   0) Salir'
    $op = Read-Host '   Opción'
    switch ($op) {
        '1' { $seleccion = @($manifest.perfiles.esencial.plugins) }
        '2' { $seleccion = @($manifest.perfiles.completo.plugins) }
        '3' {
            $i = 1
            $lista = @($manifest.plugins)
            $categoria = ''
            foreach ($p in $lista) {
                if ($p.categoria -ne $categoria) { $categoria = $p.categoria; Write-Nova $categoria titulo }
                $marca = if ($registro.ContainsKey($p.id)) { ' [instalado]' } else { '' }
                Write-Host ("   {0,2}) {1}{2} - {3}" -f $i, $p.nombre, $marca, $p.descripcion)
                $i++
            }
            $resp = Read-Host '   Escribe los números separados por coma (ej: 1,4,5)'
            foreach ($n in ($resp -split '[,\s]+' | Where-Object { $_ -match '^\d+$' })) {
                $k = [int]$n - 1
                if ($k -ge 0 -and $k -lt $lista.Count) { $seleccion += $lista[$k].id }
            }
        }
        '4' { $seleccion = @($registro.Keys | Where-Object { $porId.ContainsKey($_) }); $Actualizar = $true }
        default { return }
    }
}

$desconocidos = @($seleccion | Where-Object { -not $porId.ContainsKey($_) })
if ($desconocidos.Count -gt 0) { throw "Plugins desconocidos: $($desconocidos -join ', '). Mira la lista en plugins.json." }
$seleccion = @($seleccion | Select-Object -Unique)
if ($seleccion.Count -eq 0) { Write-Nova 'No elegiste ningún plugin.' aviso; return }

Write-Host ''
Write-Nova ("Se van a procesar {0} plugins: {1}" -f $seleccion.Count, (($seleccion | ForEach-Object { $porId[$_].nombre }) -join ', ')) info
if (-not $SinPreguntas -and -not $SoloSimular) {
    $ok = Read-Host '   ¿Continuar? (S/n)'
    if ($ok -match '^[nN]') { return }
}
if (-not $SoloSimular) { Wait-NovaObsCerrado }

# --- Instalación -------------------------------------------------------------------------------
$temporal = Join-Path ([IO.Path]::GetTempPath()) ("NovaFX-" + [guid]::NewGuid().ToString('N').Substring(0, 8))
New-Item -ItemType Directory -Path $temporal -Force | Out-Null
$resultados = New-Object System.Collections.Generic.List[object]

try {
    foreach ($id in $seleccion) {
        $plugin = $porId[$id]
        Write-Host ''
        Write-Nova "$($plugin.nombre)  ($($plugin.repo))" titulo
        try {
            $tag = if ($plugin.PSObject.Properties['tag']) { $plugin.tag } else { $null }
            $patron = if ($plugin.PSObject.Properties['asset']) { $plugin.asset } else { $null }
            $release = Get-NovaRelease -Repo $plugin.repo -Tag $tag
            $version = $release.tag_name

            if (-not $Forzar -and $registro.ContainsKey($id) -and $registro[$id].version -eq $version) {
                Write-Nova "Ya tienes la última versión ($version)." ok
                $resultados.Add([pscustomobject]@{ Plugin = $plugin.nombre; Version = $version; Estado = 'Al día' })
                continue
            }

            $asset = Select-NovaAsset -Release $release -Patron $patron -ObsMayor $obsMayor
            if (-not $asset) {
                Write-Nova "La versión $version no trae un .zip para Windows. Descárgalo a mano: https://github.com/$($plugin.repo)/releases" aviso
                $resultados.Add([pscustomobject]@{ Plugin = $plugin.nombre; Version = $version; Estado = 'Sin zip de Windows' })
                continue
            }
            $mb = [Math]::Round($asset.size / 1MB, 1)
            Write-Nova "Versión $version - $($asset.name) ($mb MB)" info

            if ($SoloSimular) {
                $resultados.Add([pscustomobject]@{ Plugin = $plugin.nombre; Version = $version; Estado = "Simulado: $($asset.name)" })
                continue
            }

            $zip = Join-Path $temporal "$id.zip"
            $carpeta = Join-Path $temporal $id
            Invoke-WebRequest -Uri $asset.browser_download_url -OutFile $zip -UseBasicParsing -Headers @{ 'User-Agent' = 'NovaFX-Pack' }
            Expand-Archive -LiteralPath $zip -DestinationPath $carpeta -Force

            $layout = Get-NovaPluginLayout -Carpeta $carpeta -IdPorDefecto $id
            if (-not $layout) { throw "El zip no trae una DLL de 64 bits reconocible ($($asset.name))." }

            # Si es una actualización, borro primero los archivos que instaló NovaFX antes.
            if ($registro.ContainsKey($id)) {
                [void](Remove-NovaArchivos -Archivos @($registro[$id].archivos) -RutasObs @($ObsPath))
            }

            $archivos = New-Object System.Collections.Generic.List[string]
            $dllNombres = @(Get-ChildItem -LiteralPath $layout.Base -Recurse -File -Filter '*.dll' |
                Where-Object { $_.Directory.Name -eq '64bit' -or $layout.Tipo -eq 'plana' } | ForEach-Object { $_.Name })

            if ($layout.Tipo -eq 'plana') {
                $destino = Join-Path $carpetaPluginsNueva $layout.Nombre
                $bin = Join-Path $destino 'bin/64bit'
                foreach ($item in Get-ChildItem -LiteralPath $layout.Base) {
                    if ($item.PSIsContainer -and $item.Name -eq 'data') {
                        foreach ($f in (Copy-NovaTree -Origen $item.FullName -Destino (Join-Path $destino 'data'))) { $archivos.Add($f) }
                    } elseif ($item.PSIsContainer) {
                        foreach ($f in (Copy-NovaTree -Origen $item.FullName -Destino (Join-Path $destino $item.Name))) { $archivos.Add($f) }
                    } else {
                        if (-not (Test-Path -LiteralPath $bin)) { New-Item -ItemType Directory -Path $bin -Force | Out-Null }
                        $final = Join-Path $bin $item.Name
                        Copy-Item -LiteralPath $item.FullName -Destination $final -Force
                        $archivos.Add($final)
                    }
                }
                Write-Nova "Instalado en $destino" ok
            } elseif ($layout.Tipo -eq 'carpeta') {
                $destino = Join-Path $carpetaPluginsNueva $layout.Nombre
                foreach ($f in (Copy-NovaTree -Origen $layout.Base -Destino $destino)) { $archivos.Add($f) }
                foreach ($dll in $dllNombres) {
                    if (Test-Path -LiteralPath (Join-Path $ObsPath "obs-plugins/64bit/$dll")) {
                        Write-Nova "Ojo: también hay una copia antigua de $dll en la carpeta de OBS. Si OBS avisa de un plugin duplicado, desinstala la versión vieja." aviso
                    }
                }
                Write-Nova "Instalado en $destino" ok
            } else {
                foreach ($f in (Copy-NovaTree -Origen (Join-Path $layout.Base 'obs-plugins') -Destino (Join-Path $ObsPath 'obs-plugins'))) { $archivos.Add($f) }
                foreach ($f in (Copy-NovaTree -Origen (Join-Path $layout.Base 'data') -Destino (Join-Path $ObsPath 'data'))) { $archivos.Add($f) }
                foreach ($dll in $dllNombres) {
                    $copias = @(Get-ChildItem -Path (Join-Path $carpetaPluginsNueva "*/bin/64bit/$dll") -ErrorAction SilentlyContinue)
                    if ($copias.Count -gt 0) {
                        Write-Nova "Ojo: también hay una copia de $dll en $($copias[0].Directory.Parent.Parent.FullName). Si OBS avisa de un plugin duplicado, borra una." aviso
                    }
                }
                Write-Nova "Instalado en la carpeta de OBS" ok
            }

            $registro[$id] = [pscustomobject]@{
                version   = $version
                asset     = $asset.name
                obs       = $ObsPath
                fecha     = (Get-Date).ToString('yyyy-MM-dd HH:mm')
                archivos  = @($archivos)
            }
            Save-NovaRegistro -Registro $registro
            $estado = if ($Actualizar) { 'Actualizado' } else { 'Instalado' }
            $resultados.Add([pscustomobject]@{ Plugin = $plugin.nombre; Version = $version; Estado = $estado })
        } catch {
            Write-Nova $_.Exception.Message error
            Write-Nova ("Detalle: " + ($_.InvocationInfo.PositionMessage -replace '\s+', ' ')) info
            $resultados.Add([pscustomobject]@{ Plugin = $plugin.nombre; Version = '-'; Estado = 'Error' })
        }
    }
} finally {
    Remove-Item -LiteralPath $temporal -Recurse -Force -ErrorAction SilentlyContinue
}

Write-Host ''
Write-Nova 'Resumen' titulo
$resultados | Format-Table -AutoSize | Out-String -Width 200 | Write-Host
$errores = @($resultados | Where-Object { $_.Estado -eq 'Error' }).Count
if ($errores -gt 0) {
    Write-Nova "$errores plugin(s) fallaron. Puedes volver a ejecutar el instalador para reintentarlos." aviso
} elseif (-not $SoloSimular) {
    Write-Nova 'Listo. Abre OBS y busca los efectos nuevos en Filtros, Fuentes y Transiciones.' ok
}
if ($log) {
    Write-Nova "Registro completo guardado en $log" info
    try { Stop-Transcript | Out-Null } catch { }
}
if ($PausaAlFinal) { Read-Host '   Presiona Enter para cerrar' | Out-Null }
