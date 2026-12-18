# NovaFX Pack - funciones compartidas por el instalador, el desinstalador y las pruebas.
# Licencia MIT. Este archivo no contiene código de ningún plugin: solo los descarga de sus autores.

Set-StrictMode -Version 3.0

# En Windows es C:\ProgramData. En Linux/macOS solo se usa para las pruebas.
if (-not $env:ProgramData) { $env:ProgramData = Join-Path ([IO.Path]::GetTempPath()) 'ProgramData' }
$script:NovaFXDataDir = Join-Path $env:ProgramData 'NovaFX'
$script:NovaFXRegistro = Join-Path $script:NovaFXDataDir 'instalado.json'

function Write-Nova {
    param(
        [Parameter(Mandatory)][string]$Mensaje,
        [ValidateSet('info', 'ok', 'aviso', 'error', 'titulo')][string]$Tipo = 'info'
    )
    $colores = @{ info = 'Gray'; ok = 'Green'; aviso = 'Yellow'; error = 'Red'; titulo = 'Cyan' }
    $prefijo = @{ info = '   '; ok = ' + '; aviso = ' ! '; error = ' x '; titulo = '' }
    Write-Host ($prefijo[$Tipo] + $Mensaje) -ForegroundColor $colores[$Tipo]
}

function Get-NovaManifest {
    param([Parameter(Mandatory)][string]$Ruta)
    if (-not (Test-Path -LiteralPath $Ruta)) { throw "No encontré el manifiesto: $Ruta" }
    $m = Get-Content -LiteralPath $Ruta -Raw -Encoding UTF8 | ConvertFrom-Json
    $ids = @{}
    foreach ($p in $m.plugins) {
        if ($ids.ContainsKey($p.id)) { throw "Plugin repetido en el manifiesto: $($p.id)" }
        $ids[$p.id] = $true
        if ($p.repo -notmatch '^[\w.-]+/[\w.-]+$') { throw "Repo inválido para $($p.id): $($p.repo)" }
    }
    foreach ($nombre in $m.perfiles.PSObject.Properties.Name) {
        foreach ($id in $m.perfiles.$nombre.plugins) {
            if (-not $ids.ContainsKey($id)) { throw "El perfil '$nombre' usa un plugin que no existe: $id" }
        }
    }
    return $m
}

function Get-NovaUrlFinal {
    <# URL final después de seguir redirecciones (funciona en PowerShell 5.1 y 7). #>
    param([Parameter(Mandatory)]$Respuesta)
    $br = $Respuesta.BaseResponse
    if ($br.PSObject.Properties['ResponseUri'] -and $br.ResponseUri) { return $br.ResponseUri.AbsoluteUri }
    if ($br.PSObject.Properties['RequestMessage'] -and $br.RequestMessage) { return $br.RequestMessage.RequestUri.AbsoluteUri }
    return $null
}

function Get-NovaReleaseWeb {
    <#
      Lee la release desde las páginas normales de GitHub (sin la API, que limita a 60 consultas
      por hora y por conexión). /releases/latest redirige a /releases/tag/<tag>, y
      /releases/expanded_assets/<tag> lista los archivos de esa versión.
    #>
    param(
        [Parameter(Mandatory)][string]$Repo,
        [string]$Tag
    )
    $web = if ($env:NOVAFX_WEB_BASE) { $env:NOVAFX_WEB_BASE.TrimEnd('/') } else { 'https://github.com' }
    $headers = @{ 'User-Agent' = 'NovaFX-Pack' }
    if (-not $Tag) {
        $r = Invoke-WebRequest -Uri "$web/$Repo/releases/latest" -Headers $headers -UseBasicParsing -ErrorAction Stop
        $final = Get-NovaUrlFinal -Respuesta $r
        if (-not $final -or $final -notmatch '/releases/tag/([^/?#]+)') { throw "No encontré la última versión de $Repo" }
        $Tag = [Uri]::UnescapeDataString($Matches[1])
    }
    $lista = Invoke-WebRequest -Uri "$web/$Repo/releases/expanded_assets/$([Uri]::EscapeDataString($Tag))" -Headers $headers -UseBasicParsing -ErrorAction Stop
    $assets = New-Object System.Collections.Generic.List[object]
    $vistos = @{}
    foreach ($m in [regex]::Matches([string]$lista.Content, 'href="(?:https://github\.com)?(/[^"/]+/[^"/]+/releases/download/[^"]+)"', 'IgnoreCase')) {
        $href = $m.Groups[1].Value -replace '&amp;', '&'
        $nombre = [Uri]::UnescapeDataString(($href -split '/')[-1])
        if ($vistos.ContainsKey($nombre)) { continue }
        $vistos[$nombre] = $true
        $assets.Add([pscustomobject]@{ name = $nombre; size = 0; browser_download_url = "$web$href" })
    }
    return [pscustomobject]@{ tag_name = $Tag; assets = $assets.ToArray() }
}

function Get-NovaReleaseApi {
    <# Respaldo: la API de GitHub (60 consultas por hora sin cuenta, o más con GITHUB_TOKEN). #>
    param(
        [Parameter(Mandatory)][string]$Repo,
        [string]$Tag
    )
    # NOVAFX_API_BASE solo existe para las pruebas automáticas (servidor falso local).
    $api = if ($env:NOVAFX_API_BASE) { $env:NOVAFX_API_BASE.TrimEnd('/') } else { 'https://api.github.com' }
    $url = if ($Tag) { "$api/repos/$Repo/releases/tags/$Tag" }
           else { "$api/repos/$Repo/releases/latest" }
    $headers = @{ 'User-Agent' = 'NovaFX-Pack'; 'Accept' = 'application/vnd.github+json' }
    if ($env:GITHUB_TOKEN) { $headers['Authorization'] = "Bearer $($env:GITHUB_TOKEN)" }
    try {
        return Invoke-RestMethod -Uri $url -Headers $headers -UseBasicParsing -ErrorAction Stop
    } catch {
        $codigo = $null
        if ($_.Exception.PSObject.Properties['Response'] -and $_.Exception.Response) {
            $codigo = [int]$_.Exception.Response.StatusCode
        }
        if ($codigo -eq 403 -or $codigo -eq 429) {
            throw "GitHub limitó las consultas (máx. 60 por hora sin cuenta). Espera un rato o define la variable GITHUB_TOKEN."
        }
        throw "No pude leer la release de $Repo : $($_.Exception.Message)"
    }
}

function Get-NovaRelease {
    <# Última release (o la del tag fijado). Primero las páginas web de GitHub; si fallan, la API. #>
    param(
        [Parameter(Mandatory)][string]$Repo,
        [string]$Tag
    )
    # NOVAFX_SOLO_WEB: solo las páginas web, sin respaldo (lo usan las pruebas en GitHub Actions).
    if ($env:NOVAFX_SOLO_WEB) { return Get-NovaReleaseWeb -Repo $Repo -Tag $Tag }
    # Con GITHUB_TOKEN (GitHub Actions) la API es confiable y no tiene problema de límite.
    if (-not $env:GITHUB_TOKEN -and -not $env:NOVAFX_SOLO_API) {
        try {
            $r = Get-NovaReleaseWeb -Repo $Repo -Tag $Tag
            if (@($r.assets).Count -gt 0) { return $r }
        } catch { }
    }
    return Get-NovaReleaseApi -Repo $Repo -Tag $Tag
}

function Get-NovaAssetScore {
    <# Puntúa un archivo de la release: más alto = mejor candidato para Windows x64. 0 = descartado. #>
    param(
        [Parameter(Mandatory)][string]$Nombre,
        [int]$ObsMayor = 0
    )
    $n = $Nombre.ToLowerInvariant()
    if ($n -notmatch '\.zip$') { return 0 }
    if ($n -notmatch 'win') { return 0 }
    if ($n -match 'darwin|macos|linux|ubuntu') { return 0 }
    if ($n -match 'portable|pdb|dbgsym|debug|arm64|x86(?!_64)|32bit|win32') { return 0 }
    # "legacy" = compilado para OBS anteriores a 32. Solo lo usamos si sabemos que tu OBS es viejo.
    $esLegacy = $n -match 'legacy'
    if ($esLegacy -and $ObsMayor -ge 32) { return 0 }
    $score = 10
    if ($n -match 'x64|x86_64|amd64|64') { $score += 5 }
    if ($n -match 'windows') { $score += 3 }
    if ($n -match 'installer|setup') { $score -= 8 }
    if ($esLegacy) { if ($ObsMayor -gt 0) { $score += 6 } else { $score -= 5 } }
    # Background Removal publica variantes CPU/CUDA: la CPU funciona en cualquier PC.
    if ($n -match 'cuda|tensorrt|directml') { $score -= 4 }
    # Algunos autores publican una versión para un OBS específico (ej. "windows-OBS33.zip").
    if ($n -match 'obs[-_ ]?(\d{2})') {
        $paraObs = [int]$Matches[1]
        if ($ObsMayor -eq 0) { $score -= 2 }               # no sé qué OBS tienes: prefiero el zip general
        elseif ($ObsMayor -ge $paraObs) { $score += 4 }    # hecho para tu OBS (o uno anterior compatible)
        else { return 0 }                                  # pide un OBS más nuevo que el tuyo
    }
    return [Math]::Max($score, 0)
}

function Select-NovaAsset {
    <# Elige el .zip de Windows de una release. $Patron (regex) del manifiesto tiene prioridad. #>
    param(
        [Parameter(Mandatory)]$Release,
        [string]$Patron,
        [int]$ObsMayor = 0
    )
    $assets = @($Release.assets)
    if ($Patron) {
        $elegido = $assets | Where-Object { $_.name -match $Patron } | Select-Object -First 1
        if ($elegido) { return $elegido }
    }
    $candidatos = foreach ($a in $assets) {
        $s = Get-NovaAssetScore -Nombre $a.name -ObsMayor $ObsMayor
        if ($s -gt 0) { [pscustomobject]@{ Asset = $a; Score = $s } }
    }
    $mejor = @($candidatos) | Sort-Object -Property @{ Expression = 'Score'; Descending = $true }, @{ Expression = { $_.Asset.name.Length } } | Select-Object -First 1
    if ($mejor) { return $mejor.Asset }
    return $null
}

function Get-NovaObsPath {
    <# Busca la carpeta de instalación de OBS (registro, Program Files, Steam). #>
    $candidatos = New-Object System.Collections.Generic.List[string]
    foreach ($clave in 'HKLM:\SOFTWARE\OBS Studio', 'HKLM:\SOFTWARE\WOW6432Node\OBS Studio') {
        try {
            $v = (Get-ItemProperty -Path $clave -ErrorAction Stop).'(default)'
            if ($v) { $candidatos.Add($v) }
        } catch { }
    }
    if ($env:ProgramFiles) { $candidatos.Add((Join-Path $env:ProgramFiles 'obs-studio')) }
    if (${env:ProgramFiles(x86)}) { $candidatos.Add((Join-Path ${env:ProgramFiles(x86)} 'Steam\steamapps\common\OBS Studio')) }
    foreach ($c in $candidatos) {
        if ($c -and (Test-Path -LiteralPath (Join-Path $c 'bin\64bit\obs64.exe'))) { return (Resolve-Path -LiteralPath $c).Path }
    }
    return $null
}

function Get-NovaObsVersion {
    param([Parameter(Mandatory)][string]$ObsPath)
    $exe = Join-Path $ObsPath 'bin\64bit\obs64.exe'
    try {
        $v = (Get-Item -LiteralPath $exe).VersionInfo.ProductVersion
        if ($v -match '(\d+)\.(\d+)(?:\.(\d+))?') {
            $parche = if ($Matches[3]) { $Matches[3] } else { '0' }
            return [version]"$($Matches[1]).$($Matches[2]).$parche"
        }
    } catch { }
    return $null
}

function Get-NovaPluginLayout {
    <#
      Mira una carpeta ya descomprimida y decide cómo se instala:
        - 'carpeta'  : formato de OBS 30+ (<plugin>\bin\64bit\*.dll) -> %ProgramData%\obs-studio\plugins\<plugin>
        - 'clasico'  : obs-plugins\64bit\*.dll + data\obs-plugins\...  -> carpeta de OBS
      Devuelve $null si no encuentra ninguna DLL de 64 bits.
    #>
    param(
        [Parameter(Mandatory)][string]$Carpeta,
        [Parameter(Mandatory)][string]$IdPorDefecto
    )
    $todas = @(Get-ChildItem -LiteralPath $Carpeta -Recurse -File -Filter '*.dll' -ErrorAction SilentlyContinue)
    $dlls = @($todas | Where-Object { $_.Directory.Name -eq '64bit' })
    if ($dlls.Count -eq 0) {
        # Formato nuevo (OBS 32+): <plugin>\<plugin>.dll y <plugin>\data\ (con manifest.json).
        # Lo instalamos convertido al formato <plugin>\bin\64bit, que OBS lee desde la versión 30.
        $suelta = $todas | Where-Object { $_.Directory.Name -ne 'data' -and $_.FullName -notmatch '[\\/]data[\\/]' } |
            Sort-Object -Property { $_.FullName.Length } | Select-Object -First 1
        if (-not $suelta) { return $null }
        $raiz = $suelta.Directory
        $nombre = if ($raiz.FullName.TrimEnd('\', '/') -eq (Resolve-Path -LiteralPath $Carpeta).Path.TrimEnd('\', '/')) {
            $IdPorDefecto
        } else { $raiz.Name }
        return [pscustomobject]@{ Tipo = 'plana'; Base = $raiz.FullName; Nombre = $nombre }
    }

    foreach ($dll in $dlls) {
        $padre = $dll.Directory.Parent
        if ($padre -and $padre.Name -eq 'obs-plugins') {
            return [pscustomobject]@{ Tipo = 'clasico'; Base = $padre.Parent.FullName; Nombre = $null }
        }
    }
    foreach ($dll in $dlls) {
        $padre = $dll.Directory.Parent
        if ($padre -and $padre.Name -eq 'bin') {
            $raiz = $padre.Parent
            $nombre = if ($raiz.FullName.TrimEnd('\', '/') -eq (Resolve-Path -LiteralPath $Carpeta).Path.TrimEnd('\', '/')) {
                $IdPorDefecto
            } else { $raiz.Name }
            return [pscustomobject]@{ Tipo = 'carpeta'; Base = $raiz.FullName; Nombre = $nombre }
        }
    }
    return $null
}

function Copy-NovaTree {
    <# Copia el contenido de $Origen dentro de $Destino y devuelve la lista de archivos escritos. #>
    param(
        [Parameter(Mandatory)][string]$Origen,
        [Parameter(Mandatory)][string]$Destino
    )
    $escritos = New-Object System.Collections.Generic.List[string]
    if (-not (Test-Path -LiteralPath $Origen)) { return $escritos }
    $origenAbs = (Resolve-Path -LiteralPath $Origen).Path.TrimEnd('\', '/')
    foreach ($f in Get-ChildItem -LiteralPath $origenAbs -Recurse -File) {
        $relativo = $f.FullName.Substring($origenAbs.Length).TrimStart('\', '/')
        $final = Join-Path $Destino $relativo
        $dir = Split-Path -Parent $final
        if (-not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory -Path $dir -Force | Out-Null }
        Copy-Item -LiteralPath $f.FullName -Destination $final -Force
        $escritos.Add($final)
    }
    return $escritos
}

function Remove-NovaArchivos {
    <#
      Borra los archivos indicados y luego las carpetas que quedaron vacías, subiendo hasta
      llegar a una carpeta propia de OBS (esas nunca se borran). Devuelve cuántos archivos borró.
    #>
    param(
        [string[]]$Archivos,
        [string[]]$RutasObs
    )
    $protegidas = New-Object System.Collections.Generic.HashSet[string]([StringComparer]::OrdinalIgnoreCase)
    foreach ($obs in ($RutasObs | Where-Object { $_ } | Select-Object -Unique)) {
        [void]$protegidas.Add([IO.Path]::GetFullPath($obs).TrimEnd('\', '/'))
        foreach ($r in @('obs-plugins', 'obs-plugins/64bit', 'data', 'data/obs-plugins')) {
            [void]$protegidas.Add([IO.Path]::GetFullPath((Join-Path $obs $r)).TrimEnd('\', '/'))
        }
    }
    foreach ($r in @('obs-studio', 'obs-studio/plugins')) {
        [void]$protegidas.Add([IO.Path]::GetFullPath((Join-Path $env:ProgramData $r)).TrimEnd('\', '/'))
    }

    $borrados = 0
    $carpetas = New-Object System.Collections.Generic.HashSet[string]
    foreach ($f in @($Archivos | Where-Object { $_ })) {
        if (Test-Path -LiteralPath $f -PathType Leaf) {
            Remove-Item -LiteralPath $f -Force
            $borrados++
        }
        [void]$carpetas.Add((Split-Path -Parent $f))
    }
    foreach ($d in ($carpetas | Sort-Object -Property Length -Descending)) {
        $actual = $d
        while ($actual -and (Test-Path -LiteralPath $actual -PathType Container)) {
            $completa = [IO.Path]::GetFullPath($actual).TrimEnd('\', '/')
            if ($protegidas.Contains($completa)) { break }
            # Borra subcarpetas vacías que hayan quedado de versiones anteriores.
            Get-ChildItem -LiteralPath $actual -Recurse -Directory -Force -ErrorAction SilentlyContinue |
                Sort-Object -Property { $_.FullName.Length } -Descending |
                Where-Object { -not (Get-ChildItem -LiteralPath $_.FullName -Force | Select-Object -First 1) } |
                ForEach-Object { Remove-Item -LiteralPath $_.FullName -Force }
            if (Get-ChildItem -LiteralPath $actual -Force | Select-Object -First 1) { break }
            Remove-Item -LiteralPath $actual -Force
            $actual = Split-Path -Parent $actual
        }
    }
    return $borrados
}

function Read-NovaRegistro {
    if (Test-Path -LiteralPath $script:NovaFXRegistro) {
        $obj = Get-Content -LiteralPath $script:NovaFXRegistro -Raw -Encoding UTF8 | ConvertFrom-Json
        $tabla = @{}
        foreach ($p in $obj.PSObject.Properties) { $tabla[$p.Name] = $p.Value }
        return $tabla
    }
    return @{}
}

function Save-NovaRegistro {
    param([Parameter(Mandatory)][hashtable]$Registro)
    if (-not (Test-Path -LiteralPath $script:NovaFXDataDir)) { New-Item -ItemType Directory -Path $script:NovaFXDataDir -Force | Out-Null }
    $Registro | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $script:NovaFXRegistro -Encoding UTF8
}

function Test-NovaAdmin {
    if ($PSVersionTable.PSEdition -eq 'Core' -and -not $IsWindows) { return $true }
    $id = [Security.Principal.WindowsIdentity]::GetCurrent()
    return ([Security.Principal.WindowsPrincipal]$id).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
}

function Wait-NovaObsCerrado {
    param([switch]$SinVentana)
    $obs = Get-Process -Name 'obs64' -ErrorAction SilentlyContinue
    if (-not $obs) { return }
    # Sin ventana (instalador .exe) no se puede preguntar: el .exe revisa antes que OBS esté cerrado.
    if ($SinVentana) { throw 'OBS está abierto. Ciérralo y vuelve a ejecutar el instalador.' }
    Write-Nova 'OBS está abierto. Ciérralo para poder instalar (tus escenas no se pierden).' aviso
    while (Get-Process -Name 'obs64' -ErrorAction SilentlyContinue) {
        Read-Host '   Cuando hayas cerrado OBS, presiona Enter' | Out-Null
    }
}
