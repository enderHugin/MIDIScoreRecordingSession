:: install-windows.cmd
@echo off
rem Instalador de MIDI Score Recording Session para Windows (no necesita administrador).
rem Este archivo es un .cmd con un script de PowerShell dentro: lo extrae y lo ejecuta.
rem Es una plantilla: tools/make_site.py rellena la configuracion y lo publica como midi-score-recording-session-instalar.cmd.
title MIDI Score Recording Session - instalador
set "SS_SELF=%~f0"
powershell -NoProfile -ExecutionPolicy Bypass -Command "$t=[IO.File]::ReadAllText($env:SS_SELF); $i=$t.IndexOf('#'+'#PS##'); $p=Join-Path $env:TEMP 'midi-score-recording-session-setup.ps1'; [IO.File]::WriteAllText($p,$t.Substring($i),(New-Object Text.UTF8Encoding $true)); & powershell -NoProfile -ExecutionPolicy Bypass -File $p %*; exit $LASTEXITCODE"
set "SS_RC=%ERRORLEVEL%"
if not "%SS_RC%"=="0" if not defined MSRS_NO_PAUSE pause
exit /b %SS_RC%
##PS##
# ---------------------------------------------------------------------------------------------
# Instalador de MIDI Score Recording Session para Windows.
# Todo va a carpetas del usuario (sin administrador): descarga el programa ya compilado, comprueba
# que llega entero (huella sha256) y lo deja instalado con sus accesos directos, su icono, su
# entrada en "Aplicaciones instaladas" y los tipos de archivo (.session y "Abrir con" para .mid).
# Volver a ejecutarlo actualiza. Para quitarlo: desde "Aplicaciones instaladas" de Windows, o
# ejecutando este archivo con "desinstalar".
# Variables opcionales (se ponen con "set" en una ventana de comandos y se ejecuta el instalador desde ahi):
#   MSRS_INSTALL_DIR=D:\carpeta   instalar en otra carpeta/unidad
#   MSRS_NO_LAUNCH=1              no abrir el programa al terminar ni mostrar ventanas
#   MSRS_BASE_URL=https://...     descargar de otra direccion (pruebas)
# ---------------------------------------------------------------------------------------------
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
try { [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12 } catch { }

# @@CONFIG@@

function EnvOpt([string]$suffix) { return [Environment]::GetEnvironmentVariable('MSRS_' + $suffix) }
if (EnvOpt 'BASE_URL') { $Base = (EnvOpt 'BASE_URL').TrimEnd('/') }
$Dl = $Base + '/dl'
if (EnvOpt 'INSTALL_DIR') {
    $Root = Join-Path (EnvOpt 'INSTALL_DIR') 'data'
    $Prog = Join-Path (EnvOpt 'INSTALL_DIR') 'app'
} else {
    $Root = Join-Path $env:LOCALAPPDATA $Folder
    $Prog = Join-Path $env:LOCALAPPDATA ('Programs\' + $Folder)
}
$Stage   = Join-Path $Root 'stage'
$RegKey  = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\' + $AppId
$Settings = Join-Path $env:APPDATA $Folder   # ajustes del programa (dispositivos, plugins, ventanas)
$ExePath = Join-Path $Prog $Exe
$Total   = 4
$LogDir  = Join-Path $Root 'logs'
$LogFile = Join-Path $LogDir 'instalacion.log'
try { New-Item -ItemType Directory -Force -Path $LogDir | Out-Null; Start-Transcript -Path $LogFile -Append -Force | Out-Null } catch { }

function Step([int]$n, [string]$text) {
    Write-Host ''
    Write-Host ("[{0}/{1}] {2}" -f $n, $Total, $text) -ForegroundColor Cyan
}
function Say([string]$text) { Write-Host ('      ' + $text) }

function Get-File([string]$url, [string]$dest, [int]$timeoutSec = 300) {
    # La descarga va en un job con limite de tiempo real (3 intentos, espera creciente) y se va
    # avisando de lo descargado para que no parezca colgado mientras avanza.
    $last = $null
    $dir = Split-Path -Parent $dest
    if ($dir) { New-Item -ItemType Directory -Force -Path $dir | Out-Null }
    for ($try = 1; $try -le 3; $try++) {
        if (Test-Path $dest) { Remove-Item $dest -Force -ErrorAction SilentlyContinue }
        $job = $null
        try {
            $job = Start-Job -ScriptBlock {
                param($u, $d)
                $ProgressPreference = 'SilentlyContinue'
                try { [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12 } catch { }
                Invoke-WebRequest -UseBasicParsing -Uri $u -OutFile $d
            } -ArgumentList $url, $dest
            $deadline = (Get-Date).AddSeconds($timeoutSec)
            $lastMb = -1
            while ($job.State -eq 'Running' -and (Get-Date) -lt $deadline) {
                Start-Sleep -Milliseconds 500
                if (Test-Path $dest) {
                    $mb = [math]::Floor((Get-Item $dest).Length / 1MB)
                    if ($mb -gt $lastMb -and $mb -gt 0) { Say ('... ' + $mb + ' MB'); $lastMb = $mb }
                }
            }
            if ($job.State -eq 'Running') {
                Stop-Job -Job $job -ErrorAction SilentlyContinue
                throw ('la descarga no termino en ' + $timeoutSec + 's (conexion muy lenta o atascada)')
            }
            Receive-Job -Job $job -ErrorAction Stop | Out-Null
            if ((Get-Item $dest -ErrorAction SilentlyContinue).Length -gt 0) { return }
            throw 'el archivo descargado esta vacio'
        } catch {
            $last = $_
        } finally {
            if ($job) { Remove-Job -Job $job -Force -ErrorAction SilentlyContinue }
        }
        Start-Sleep -Seconds (2 * $try)
    }
    throw ("No se pudo descargar " + $url + " (" + $last + "). Comprueba tu conexion a internet.")
}

function Stop-Running {
    # Cierra MIDI Score Recording Session si esta abierto desde la carpeta de instalacion (para poder reemplazarlo).
    try {
        Get-Process -Name ([IO.Path]::GetFileNameWithoutExtension($Exe)) -ErrorAction SilentlyContinue |
            Where-Object { $_.Path -and $_.Path -like ($Prog + '*') } |
            ForEach-Object {
                Say 'cerrando MIDI Score Recording Session, que estaba abierto...'
                $_.CloseMainWindow() | Out-Null
                if (-not $_.WaitForExit(5000)) { Stop-Process -Id $_.Id -Force -ErrorAction SilentlyContinue }
            }
    } catch { }
}

function Show-Box([string]$text, [string]$icon) {
    if (EnvOpt 'NO_LAUNCH') { return }   # instalacion desatendida: sin ventanas que esperen un clic
    try {
        Add-Type -AssemblyName System.Windows.Forms
        [void][Windows.Forms.MessageBox]::Show($text, $AppName, 'OK', $icon)
    } catch { }
}

# ---- "desinstalar" directo (sin pasar por el Panel de control) --------------------------------
if ($args.Count -ge 1 -and $args[0] -eq 'desinstalar') {
    $u = Join-Path $Root 'uninstall.ps1'
    if (Test-Path $u) { & powershell -NoProfile -ExecutionPolicy Bypass -File $u @($args | Select-Object -Skip 1) }
    else { Write-Host ('  ' + $AppName + ' no parece estar instalado.') }
    try { Stop-Transcript | Out-Null } catch { }
    exit 0
}

try {
    Write-Host ''
    Write-Host '  ==============================' -ForegroundColor Yellow
    Write-Host ('        ' + $AppName + ' ' + $Version) -ForegroundColor Yellow
    Write-Host '  ==============================' -ForegroundColor Yellow
    Write-Host '  Se instala solo para tu usuario. No hacen falta permisos de administrador.'

    Say ('registro de esta instalacion: ' + $LogFile)
    Say ('Windows ' + [Environment]::OSVersion.Version + ' | PowerShell ' + $PSVersionTable.PSVersion + ' | procesador ' + $env:PROCESSOR_ARCHITECTURE + ' | usuario ' + $env:USERNAME)
    Say ('programa en ' + $Prog)
    if (-not [Environment]::Is64BitOperatingSystem) { throw ($AppName + ' necesita un Windows de 64 bits.') }
    # Una desinstalacion todavia en marcha (p. ej. con su pregunta de si borrar tambien los ajustes sin
    # contestar, quiza detras de otra ventana) borraria lo que se instala ahora: se espera a que acabe.
    $unPath = Join-Path $Root 'uninstall.ps1'
    $waited = $false
    for ($i = 0; $i -lt 600; $i++) {
        $busy = $null
        try {
            $busy = Get-CimInstance Win32_Process -Filter "Name='powershell.exe' OR Name='pwsh.exe'" -ErrorAction Stop |
                Where-Object { $_.CommandLine -and $_.CommandLine -like ('*' + $unPath + '*') }
        } catch { $busy = $null }
        # Ademas de buscar el proceso (puede fallar si Windows no deja consultarlo), la marca que deja
        # el desinstalador mientras trabaja (si es reciente)
        $lock = Join-Path $Root '.desinstalando-ahora'
        if (-not $busy -and (Test-Path -LiteralPath $lock)) {
            try { if (((Get-Date) - (Get-Item -LiteralPath $lock).LastWriteTime).TotalMinutes -lt 10) { $busy = $true } } catch { }
        }
        if (-not $busy) { break }
        if (-not $waited) { Say 'esperando a que termine la desinstalacion anterior (contesta a su ventana si te pregunta algo)...'; $waited = $true }
        Start-Sleep -Milliseconds 500
    }
    # ...y lo que dejo programado para borrar unos segundos despues, se anula
    Remove-Item -LiteralPath (Join-Path $Root '.desinstalando') -Force -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath (Join-Path $Root '.desinstalando-ahora') -Force -ErrorAction SilentlyContinue
    if ($waited) { Start-Sleep -Seconds 1 }
    New-Item -ItemType Directory -Force -Path $Root, $Stage, $Prog | Out-Null

    try {
        $drive = (Get-Item $Root).PSDrive.Name
        $free = [math]::Floor((Get-PSDrive -Name $drive).Free / 1MB)
        if ($free -lt 200) { Say ('aviso: solo unos ' + $free + ' MB libres en la unidad ' + $drive + ':. Para instalar en otra unidad: cierra esto, ejecuta "set MSRS_INSTALL_DIR=D:\' + $Folder + '" en una ventana de comandos y luego el instalador desde ahi.') }
    } catch { }

    # --- 1) descargar el programa y comprobar que llega entero ------------------------------------------------------
    Step 1 ('Descargando ' + $AppName + ' ' + $Version)
    $zip = Join-Path $Stage $ZipName
    Get-File ($Dl + '/' + $ZipName) $zip
    $hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $zip).Hash.ToLowerInvariant()
    if ($hash -ne $ZipSha256) {
        throw ('El archivo descargado no coincide con el publicado (huella ' + $hash + ', se esperaba ' + $ZipSha256 + '). Puede que se haya publicado una version nueva mientras descargabas: vuelve a bajar el instalador de ' + $Base)
    }
    Say 'descarga correcta (huella sha256 comprobada)'

    # La carpeta del programa, que sea una carpeta: si la carpeta no existía al copiar (la borraba una
    # desinstalación a la vez), Copy-Item creaba un ARCHIVO con su nombre (el primero que copiaba,
    # VERSION) y desde entonces nada cabía «dentro»
    function Ensure-ProgFolder {
        if (Test-Path -LiteralPath $Prog -PathType Leaf) {
            Say 'habia un archivo con el nombre de la carpeta del programa: se quita'
            Remove-Item -LiteralPath $Prog -Force
        }
        New-Item -ItemType Directory -Force -Path $Prog | Out-Null
    }

    # --- 2) instalar los archivos ------------------------------------------------------------------------------------
    Step 2 'Instalando el programa'
    $unpacked = Join-Path $Stage 'files'
    if (Test-Path $unpacked) { Remove-Item -LiteralPath $unpacked -Recurse -Force }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [System.IO.Compression.ZipFile]::ExtractToDirectory($zip, $unpacked)
    if (-not (Test-Path (Join-Path $unpacked $Exe))) { throw ('El archivo descargado no contiene ' + $Exe + '.') }
    Stop-Running
    $copied = $false
    for ($try = 1; $try -le 5 -and -not $copied; $try++) {
        try {
            Ensure-ProgFolder
            Get-ChildItem -LiteralPath $unpacked -Force | ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $Prog $_.Name) -Recurse -Force }
            $copied = $true
        } catch {
            if ($try -eq 5) { throw ('No se pudo reemplazar el programa (quiza esta abierto o el antivirus lo esta revisando): ' + $_.Exception.Message) }
            Say 'el archivo esta en uso; reintentando...'
            Stop-Running
            Start-Sleep -Seconds 2
        }
    }
    try { Get-ChildItem -LiteralPath $Prog -Recurse -File | Unblock-File -ErrorAction SilentlyContinue } catch { }
    Say ('version ' + $Version + ' instalada')

    # Sonidos realistas (GeneralUser GS, 32 MB): aparte, y solo si faltan o han cambiado
    if ($SoundsSha256) {
        $sf = Join-Path $Prog 'sonidos\GeneralUser-GS.sf2'
        $have = ''
        try { if (Test-Path -LiteralPath $sf) { $have = (Get-FileHash -Algorithm SHA256 -LiteralPath $sf).Hash.ToLowerInvariant() } } catch { $have = '' }
        if ($have -ne $SoundsSha256) {
            try {
                Say 'descargando los sonidos realistas (32 MB)...'
                $tmp = Join-Path $Stage 'GeneralUser-GS.sf2'
                Get-File ($Dl + '/sonidos/GeneralUser-GS.sf2') $tmp 600
                if ((Get-FileHash -Algorithm SHA256 -LiteralPath $tmp).Hash.ToLowerInvariant() -ne $SoundsSha256) { throw 'no coincide la huella' }
                New-Item -ItemType Directory -Force -Path (Split-Path -Parent $sf) | Out-Null
                Copy-Item -LiteralPath $tmp -Destination $sf -Force
                try { Get-File ($Dl + '/sonidos/LICENCIA-GeneralUser-GS.txt') (Join-Path $Prog 'sonidos\LICENCIA-GeneralUser-GS.txt') 60 } catch { }
                Say 'sonidos realistas instalados'
            } catch {
                Say ('aviso: no se pudieron bajar los sonidos realistas (' + $_.Exception.Message + '); el programa los ofrece en Configuracion > Sonidos General MIDI')
            }
        } else { Say 'sonidos realistas: ya estaban' }
    }

    # Nombres anteriores del programa: si esa version esta instalada, se quita (se conservan los ajustes).
    foreach ($oldId in 'ScoreSession', 'ScoreRecordingSession') {
        $oldUn = Join-Path $env:LOCALAPPDATA ($oldId + '\uninstall.ps1')
        if (Test-Path -LiteralPath $oldUn) {
            Say ('quitando la version anterior (' + $oldId + '); tus ajustes se conservan')
            try { & powershell -NoProfile -ExecutionPolicy Bypass -File $oldUn -Si | Out-Null } catch { Say ('aviso: no se pudo quitar ' + $oldId + ': ' + $_.Exception.Message) }
        }
    }

    # --- 3) accesos directos y tipos de archivo ----------------------------------------------------------------------
    Step 3 'Accesos directos y tipos de archivo'
    $dirs = @([Environment]::GetFolderPath('Programs'))
    if ($Desktop) { $dirs += [Environment]::GetFolderPath('Desktop') }
    $sh = New-Object -ComObject WScript.Shell
    foreach ($dir in $dirs) {
        $s = $sh.CreateShortcut((Join-Path $dir ($AppName + '.lnk')))
        $s.TargetPath = $ExePath
        $s.WorkingDirectory = $Prog
        $s.Description = $Description
        $s.IconLocation = $ExePath + ',0'
        $s.Save()
    }
    Say ('menu Inicio' + $(if ($Desktop) { ' y escritorio' } else { '' }))

    # Tipos de archivo: el programa aparece en "Abrir con" (con su nombre e icono) y, si ningun otro
    # programa abre ese tipo, queda como el de siempre (doble clic). Si ya hay otro elegido, Windows no
    # deja cambiarlo por su cuenta: se explica al final como hacerlo.
    $needChoice = @()
    # Las obras .sesion (de antes de la 0.12) ya no se asocian: se quita lo que pusieron versiones anteriores
    try {
        $old = 'MIDIScoreRecordingSession.sesion'
        Remove-Item -LiteralPath ('HKCU:\Software\Classes\' + $old) -Recurse -Force -ErrorAction SilentlyContinue
        Remove-ItemProperty -LiteralPath 'HKCU:\Software\Classes\.sesion\OpenWithProgids' -Name $old -ErrorAction SilentlyContinue
        Remove-ItemProperty -LiteralPath 'HKCU:\Software\MIDIScoreRecordingSession\Capabilities\FileAssociations' -Name '.sesion' -ErrorAction SilentlyContinue
        $k = Get-Item -LiteralPath 'HKCU:\Software\Classes\.sesion' -ErrorAction SilentlyContinue
        if ($k -and $k.GetValue('') -eq $old) { Remove-Item -LiteralPath 'HKCU:\Software\Classes\.sesion' -Recurse -Force -ErrorAction SilentlyContinue }
    } catch { }
    foreach ($a in $Assoc) {
        try {
            $pk = 'HKCU:\Software\Classes\' + $a.progid
            New-Item -Path ($pk + '\shell\open\command') -Force | Out-Null
            New-Item -Path ($pk + '\DefaultIcon') -Force | Out-Null
            Set-ItemProperty -Path $pk -Name '(default)' -Value $a.desc
            Set-ItemProperty -Path ($pk + '\shell\open') -Name 'FriendlyAppName' -Value $AppName
            Set-ItemProperty -Path ($pk + '\shell\open\command') -Name '(default)' -Value ('"' + $ExePath + '" "%1"')
            Set-ItemProperty -Path ($pk + '\DefaultIcon') -Name '(default)' -Value ($ExePath + ',0')
            foreach ($e in $a.exts) {
                $ek = 'HKCU:\Software\Classes\' + $e
                New-Item -Path ($ek + '\OpenWithProgids') -Force | Out-Null
                New-ItemProperty -Path ($ek + '\OpenWithProgids') -Name $a.progid -Value ([byte[]]@()) -PropertyType None -Force | Out-Null
                $cur = $null
                try { $cur = (Get-Item -LiteralPath ('Registry::HKEY_CLASSES_ROOT\' + $e) -ErrorAction Stop).GetValue('') } catch { }
                $uc = $null
                try { $uc = (Get-ItemProperty -LiteralPath ('HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\' + $e + '\UserChoice') -ErrorAction Stop).ProgId } catch { }
                if ((-not $cur -or $cur -eq $a.progid) -and (-not $uc -or $uc -eq $a.progid)) {
                    Set-ItemProperty -Path $ek -Name '(default)' -Value $a.progid
                } elseif ($a.own -and $uc -ne $a.progid) {
                    $needChoice += $e
                }
            }
        } catch { Say ('no se pudo asociar ' + ($a.exts -join ', ') + ': ' + $_.Exception.Message) }
    }
    try {
        $sig = '[DllImport("shell32.dll")] public static extern void SHChangeNotify(int e, int f, IntPtr a, IntPtr b);'
        (Add-Type -MemberDefinition $sig -Name ShN -Namespace MIDIScoreRecordingSessionSetup -PassThru)::SHChangeNotify(0x08000000, 0, [IntPtr]::Zero, [IntPtr]::Zero)
    } catch { }
    Say ('tipos de archivo: ' + ((@($Assoc | ForEach-Object { $_.exts }) | ForEach-Object { $_ }) -join ', '))

    # --- 4) desinstalador, "Aplicaciones instaladas" y comprobacion --------------------------------------------------
    Step 4 'Terminando: desinstalador y comprobacion'
    # Si algo ha borrado el programa mientras tanto (una desinstalacion que seguia abierta), se vuelve a
    # copiar; si lo sigue borrando, se espera un poco y se prueba otra vez
    for ($again = 1; $again -le 6 -and -not (Test-Path -LiteralPath $ExePath); $again++) {
        Say ('el programa habia desaparecido (otra desinstalacion?): se vuelve a copiar (' + $again + ')')
        Start-Sleep -Seconds ([math]::Min(10, 2 * $again))
        try {
            Ensure-ProgFolder
            Get-ChildItem -LiteralPath $unpacked -Force | ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $Prog $_.Name) -Recurse -Force }
            if ($SoundsSha256 -and (Test-Path -LiteralPath (Join-Path $Stage 'GeneralUser-GS.sf2'))) {
                New-Item -ItemType Directory -Force -Path (Join-Path $Prog 'sonidos') | Out-Null
                Copy-Item -LiteralPath (Join-Path $Stage 'GeneralUser-GS.sf2') -Destination (Join-Path $Prog 'sonidos\GeneralUser-GS.sf2') -Force
            }
        } catch { Say ('aviso al volver a copiar: ' + $_.Exception.Message) }
    }
    if (-not (Test-Path -LiteralPath $ExePath)) { throw 'Algo borra la carpeta del programa mientras se instala (otra desinstalacion o el antivirus). Espera un minuto y vuelve a ejecutar el instalador.' }
    $info = [ordered]@{ id = $AppId; name = $AppName; version = $Version; base_url = $Base; program_dir = $Prog; data_dir = $Root; settings_dir = $Settings; installed_at = (Get-Date).ToString('s') }
    [IO.File]::WriteAllText((Join-Path $Prog 'install_info.json'), ($info | ConvertTo-Json), (New-Object Text.UTF8Encoding $false))

    # el desinstalador se guarda en $Root, no en $Prog: tiene que seguir ahi aunque se borre el programa
    $un = @'
# uninstall.ps1
# uso: uninstall.ps1 [-Si] [-BorrarDatos]   (-Si: sin preguntar; sin -BorrarDatos se conservan tus ajustes)
param([switch]$Si, [switch]$BorrarDatos)
Add-Type -AssemblyName System.Windows.Forms
$name = '__NAME__'
$d = if ($BorrarDatos) { 'Yes' } else { 'No' }
if (-not $Si) {
    $r = [Windows.Forms.MessageBox]::Show("¿Desinstalar $name?", $name, 'YesNo', 'Question')
    if ($r -ne 'Yes') { exit 0 }
    if (-not $BorrarDatos) { $d = [Windows.Forms.MessageBox]::Show("¿Borrar tambien tus ajustes (dispositivos de audio, lista de plugins, posicion de las ventanas)?`n`nTus canciones no se tocan.", $name, 'YesNo', 'Question') }
}
try {
    Get-Process -Name '__PROCNAME__' -ErrorAction SilentlyContinue |
        Where-Object { $_.Path -and $_.Path -like '__PROGPAT__' } |
        ForEach-Object { $_.CloseMainWindow() | Out-Null; if (-not $_.WaitForExit(5000)) { Stop-Process -Id $_.Id -Force -ErrorAction SilentlyContinue } }
} catch { }
# Marca de «desinstalando ahora»: una instalacion que empiece mientras tanto espera a que se quite
try { [IO.File]::WriteAllText('__ROOT__\.desinstalando-ahora', '') } catch { }
Start-Sleep -Milliseconds 800
foreach ($k in @('Programs', 'Desktop')) { try { Remove-Item -LiteralPath (Join-Path ([Environment]::GetFolderPath($k)) '__NAME__.lnk') -Force -ErrorAction SilentlyContinue } catch { } }
Remove-Item -LiteralPath '__PROG__' -Recurse -Force -ErrorAction SilentlyContinue
if ($d -eq 'Yes') { Remove-Item -LiteralPath '__SETTINGS__' -Recurse -Force -ErrorAction SilentlyContinue }
Remove-Item -Path '__REGKEY__' -Recurse -Force -ErrorAction SilentlyContinue
__ASSOC_UNDO__
# La carpeta de datos (con este desinstalador) se borra unos segundos despues, cuando ya no se usa. Si
# entretanto empieza una instalacion nueva, quita la marca y no se borra nada.
try { [IO.File]::WriteAllText('__ROOT__\.desinstalando', '') } catch { }
Remove-Item -LiteralPath '__ROOT__\.desinstalando-ahora' -Force -ErrorAction SilentlyContinue
Start-Process -WindowStyle Hidden -FilePath cmd.exe -ArgumentList '/c ping -n 4 127.0.0.1 >nul & if exist "__ROOT__\.desinstalando" rmdir /s /q "__ROOT__"'
if ($Si) { Write-Host "$name se ha desinstalado." } else { [void][Windows.Forms.MessageBox]::Show("$name se ha desinstalado.", $name, 'OK', 'Information') }
'@
    $sq = { param($s) ([string]$s).Replace("'", "''") }
    $undo = @()
    foreach ($a in $Assoc) {
        $p = & $sq $a.progid
        $undo += "Remove-Item -LiteralPath 'HKCU:\Software\Classes\$p' -Recurse -Force -ErrorAction SilentlyContinue"
        foreach ($e in $a.exts) {
            $k = 'HKCU:\Software\Classes\' + (& $sq $e)
            $undo += "Remove-ItemProperty -LiteralPath '$k\OpenWithProgids' -Name '$p' -ErrorAction SilentlyContinue"
            # el valor predeterminado se borra con .NET (Remove-ItemProperty '(default)' no lo quita en PowerShell 5.1)
            $sub = 'Software\Classes\' + (& $sq $e)
            $undo += "try { `$rk = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey('$sub', `$true); if (`$rk) { if (`$rk.GetValue('') -eq '$p') { `$rk.DeleteValue('', `$false) }; `$rk.Close() } } catch { }"
        }
    }
    $un = $un.Replace('__ASSOC_UNDO__', ($undo -join "`r`n"))
    $progPat = [Management.Automation.WildcardPattern]::Escape($Prog) + '*'
    $un = $un.Replace('__NAME__', (& $sq $AppName)).Replace('__PROCNAME__', (& $sq ([IO.Path]::GetFileNameWithoutExtension($Exe)))).Replace('__PROGPAT__', (& $sq $progPat)).Replace('__PROG__', (& $sq $Prog)).Replace('__SETTINGS__', (& $sq $Settings)).Replace('__REGKEY__', (& $sq $RegKey)).Replace('__ROOT__', $Root)
    [IO.File]::WriteAllText((Join-Path $Root 'uninstall.ps1'), $un, (New-Object Text.UTF8Encoding $true))

    New-Item -Path $RegKey -Force | Out-Null
    $vals = @{
        DisplayName     = $AppName
        DisplayVersion  = $Version
        Publisher       = $Publisher
        InstallLocation = $Prog
        DisplayIcon     = $ExePath
        UninstallString = ('powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File "' + (Join-Path $Root 'uninstall.ps1') + '"')
        URLInfoAbout    = $Base
    }
    foreach ($k in $vals.Keys) { New-ItemProperty -Path $RegKey -Name $k -Value $vals[$k] -PropertyType String -Force | Out-Null }
    try {
        $kb = [int][math]::Ceiling(((Get-ChildItem -LiteralPath $Prog -Recurse -File | Measure-Object -Property Length -Sum).Sum) / 1KB)
        New-ItemProperty -Path $RegKey -Name EstimatedSize -Value $kb -PropertyType DWord -Force | Out-Null
    } catch { }
    New-ItemProperty -Path $RegKey -Name NoModify -Value 1 -PropertyType DWord -Force | Out-Null
    New-ItemProperty -Path $RegKey -Name NoRepair -Value 1 -PropertyType DWord -Force | Out-Null

    Remove-Item -Recurse -Force $Stage -ErrorAction SilentlyContinue

    # comprobacion final: el .exe es el de esta version
    $fv = (Get-Item -LiteralPath $ExePath).VersionInfo.ProductVersion
    if ($fv -and -not ([string]$fv).StartsWith($Version)) { Say ('aviso: el programa dice ser la version ' + $fv) } else { Say 'programa comprobado' }

    Write-Host ''
    Write-Host ('  Listo. ' + $AppName + ' ' + $Version + ' esta instalado.') -ForegroundColor Green
    Write-Host '  Lo encuentras en el menu Inicio' -NoNewline; if ($Desktop) { Write-Host ' y en el escritorio.' } else { Write-Host '.' }
    if ($needChoice.Count -gt 0) {
        Write-Host ('  Para abrir siempre los ' + ($needChoice -join ', ') + ' con ' + $AppName + ': clic derecho en uno > Abrir con > Elegir otra aplicacion > ' + $AppName + ' > "Usar siempre esta aplicacion".') -ForegroundColor Yellow
    }
    if (-not (EnvOpt 'NO_LAUNCH')) {
        Write-Host '  Se abre ahora.'
        Start-Process -FilePath $ExePath -WorkingDirectory $Prog
    }
    try { Stop-Transcript | Out-Null } catch { }
    exit 0
}
catch {
    Write-Host ''
    Write-Host ('  ERROR: ' + $_.Exception.Message) -ForegroundColor Red
    Write-Host ('  ' + $_.ScriptStackTrace) -ForegroundColor DarkGray
    Show-Box ("No se pudo completar la instalacion:`n`n" + $_.Exception.Message + "`n`nPuedes volver a ejecutar el instalador.`n`nRegistro: " + $LogFile) 'Error'
    try { Stop-Transcript | Out-Null } catch { }
    exit 1
}
