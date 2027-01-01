# probar.ps1
# Firma el paquete de la tienda con un certificado de prueba, lo instala en este Windows y comprueba que MIDI Score
# Recording Session vive bien dentro: cumple lo que pide la tienda (no se actualiza solo, no apunta en el registro,
# lleva dentro los sonidos y la transcripcion), se abre, abre una obra con doble clic, busca plugins y transcribe un
# piano; y que en la carpeta del programa no se escribe nada.
#
# Desde la raiz del repositorio, en Windows PowerShell:   . tools\store\probar.ps1
# Necesita: MIDIScoreRecordingSession.msix ya hecho y $env:KIT = carpeta de signtool.exe (Windows Kits).
# Opcional: la carpeta pruebavst con un plugin que se cierra al cargarlo (lo hace la integracion continua).
# (Los textos van sin acentos: Windows PowerShell lee este archivo con la tabla de caracteres antigua.)
$ErrorActionPreference = 'Continue'
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
function Foto($n) { try { $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds; $i = New-Object System.Drawing.Bitmap $b.Width, $b.Height; [System.Drawing.Graphics]::FromImage($i).CopyFromScreen(0, 0, 0, 0, $i.Size); $i.Save("$pwd\$n.png") } catch { "sin foto: $_" } }
function Bien($c, $t) { if ($c) { "ok    $t" } else { "FALLO $t"; $script:mal++ } }
$script:mal = 0
$id = Get-Content tools\store\identidad.json -Raw -Encoding UTF8 | ConvertFrom-Json          # la misma identidad que el paquete

# 1. Firmar (con un certificado de prueba del mismo editor) e instalar
$c = New-SelfSignedCertificate -Type Custom -Subject $id.editor -KeyUsage DigitalSignature -CertStoreLocation Cert:\CurrentUser\My -TextExtension @('2.5.29.37={text}1.3.6.1.5.5.7.3.3', '2.5.29.19={text}')
Export-Certificate -Cert $c -FilePath prueba.cer | Out-Null; Import-Certificate -FilePath prueba.cer -CertStoreLocation Cert:\LocalMachine\TrustedPeople | Out-Null
Copy-Item MIDIScoreRecordingSession.msix firmado.msix; & "$env:KIT\signtool.exe" sign /fd SHA256 /sha1 $c.Thumbprint firmado.msix | Select-Object -Last 2
$t = Get-Date; Add-AppxPackage firmado.msix; $p = Get-AppxPackage $id.nombre
Bien ($null -ne $p) "instalado en $([int]((Get-Date) - $t).TotalSeconds) s: $($p.PackageFullName)"
if (-not $p) { Get-AppxLastError; exit 1 }
$exe = Join-Path $p.InstallLocation 'MIDIScoreRecordingSession.exe'
function Lista { (Get-ChildItem $p.InstallLocation -Recurse -File | Sort-Object FullName | ForEach-Object { "$($_.FullName.Substring($p.InstallLocation.Length)) $($_.Length)" }) -join "`n" }
$antes = Lista
# (siempre con @(...): una funcion que devuelve un solo proceso lo entrega suelto, y entonces .Count no vale)
function Nuestros { Get-CimInstance Win32_Process | Where-Object { $_.ExecutablePath -like "$($p.InstallLocation)*" } }
function Cerrar { Nuestros | ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }; Start-Sleep 2 }
# Una orden del programa DENTRO del paquete (con su identidad), sin ventanas: se lanza y se espera a que el programa
# termine. Lo que escribe en pantalla va a $salida (si llega: por eso cada prueba mira ademas los archivos que deja).
function Texto($f) { if (Test-Path $f) { [string](Get-Content $f -Raw -Encoding UTF8) } else { '' } }
function Dentro([string]$orden, [string]$salida, [int]$segundos = 180, [string]$fin = '') {
    # $fin: un archivo que la orden deja al acabar (si se da, se espera a que exista y a que el programa se cierre)
    Remove-Item $salida -Force -ErrorAction SilentlyContinue
    if ($fin) { Remove-Item $fin -Force -ErrorAction SilentlyContinue }
    Invoke-CommandInDesktopPackage -PackageFamilyName $p.PackageFamilyName -AppId App -Command cmd.exe -Args "/c `"`"$exe`" $orden > `"$salida`" 2>&1`""
    $visto = $false
    for ($i = 0; $i -lt $segundos * 2; $i++) {
        Start-Sleep -Milliseconds 500
        $n = @(Nuestros).Count
        if ($n -gt 0) { $visto = $true }
        if ($n -eq 0 -and $fin -and (Test-Path $fin)) { break }       # dejo su resultado y se cerro
        if ($n -eq 0 -and $visto) { break }                           # arranco y ya ha terminado
        if ($n -eq 0 -and -not $fin -and $i -ge 40) { break }         # 20 s sin verlo: o no arranco o fue muy rapido
    }
    if (@(Nuestros).Count -gt 0) { "(no ha terminado en $segundos s: se cierra)"; Cerrar }
    Start-Sleep 1; Texto $salida
}

# 2. La autoprueba del programa: lo que pide la tienda (src/Main.cpp, --probar-tienda)
if ($env:TIENDA_PROGRAMA_ANTERIOR -eq '1') { 'autoprueba: se salta (programa publicado, anterior a la version de la tienda)' }
else {
    Remove-Item "$pwd\tienda.txt" -Force -ErrorAction SilentlyContinue
    Dentro "--probar-tienda `"$pwd\tienda.txt`"" "$pwd\tienda-salida.log" 90 "$pwd\tienda.txt" | Out-Null
    $r = Texto "$pwd\tienda.txt"
    $r
    Bien ($r -match 'fallos 0') 'autoprueba de la tienda sin fallos'
    Bien ($r -match [regex]::Escape("paquete $($p.PackageFullName)")) 'el programa se ve dentro de este paquete'
}

# 3. Abrirlo como lo abre el usuario (menu Inicio)
Start-Process "shell:AppsFolder\$($p.PackageFamilyName)!App"
Start-Sleep 20; Foto 'tienda-1-abierto'
$pr = @(Nuestros)
$pr | Select-Object ProcessId, Name, CommandLine | Format-Table -Wrap | Out-String -Width 220
Bien ($pr.Count -ge 1) 'el programa se abre y sigue abierto'
$w = Get-Process -Id ($pr | Select-Object -First 1).ProcessId -ErrorAction SilentlyContinue; if ($w) { "ventana: $($w.MainWindowTitle)" }
Cerrar

# 4. Una obra con doble clic (el tipo .session lo declara el paquete, no el registro)
$obra = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'prueba de la tienda.session'
Copy-Item tools\store\prueba.session $obra -Force
Start-Process $obra; Start-Sleep 20; Foto 'tienda-2-obra'
$pr = @(Nuestros)
$pr | Select-Object ProcessId, Name, CommandLine | Format-Table -Wrap | Out-String -Width 220
Bien (@($pr | Where-Object { $_.CommandLine -like '*prueba de la tienda.session*' }).Count -ge 1) 'la obra se abre con doble clic en este programa'
$w = Get-Process -Id ($pr | Select-Object -First 1).ProcessId -ErrorAction SilentlyContinue; if ($w) { "ventana: $($w.MainWindowTitle)" }
Cerrar

# 5. Plugins: la busqueda (cada plugin en un proceso aparte) funciona desde dentro del paquete
if (Test-Path pruebavst) {
    $dir = (Resolve-Path pruebavst).Path
    $r = Dentro "--probar-busqueda `"$dir`"" "$pwd\tienda-plugins.log" 180
    $r
    # (por si lo escrito en pantalla no llega al archivo: el registro que deja la busqueda, este donde este)
    $reg = @("$env:TEMP\prueba-busqueda\plugins-registro.txt", "$env:LOCALAPPDATA\Packages\$($p.PackageFamilyName)\LocalCache\Local\Temp\prueba-busqueda\plugins-registro.txt") | Where-Object { Test-Path $_ } | Select-Object -First 1
    if ($reg) { "registro: $reg"; Get-Content $reg | Select-Object -Last 12 }
    Bien (($r -match 'desactivado \(fallo\)') -or ($reg -and (Select-String -Path $reg -Pattern 'FALLO' -Quiet))) 'un plugin que se cierra no tumba el programa (tambien dentro del paquete)'
} else { 'plugins: se salta (no hay carpeta pruebavst)' }

# 6. Transcripcion de piano con lo que lleva dentro el paquete (sin descargar nada)
$tk = Join-Path $p.InstallLocation 'transkun'
$audio = (Resolve-Path tools\transkun\prueba\prueba_piano.flac).Path
Remove-Item "$pwd\tk-tienda*" -Force -ErrorAction SilentlyContinue
$t = Get-Date
Dentro "--probar-transcripcion `"$tk`" `"$tk\onnxruntime.dll`" `"$audio`" `"$pwd\tk-tienda`" Bm 3/4" "$pwd\tienda-transcripcion.log" 600 "$pwd\tk-tienda_crudo.mid"
"segundos: $([int]((Get-Date) - $t).TotalSeconds)"
Bien ((Test-Path "$pwd\tk-tienda.mid") -and (Test-Path "$pwd\tk-tienda_partitura.mid") -and (Test-Path "$pwd\tk-tienda_crudo.mid")) 'transcribe un piano con el modelo que va dentro del paquete'

# 7. En la carpeta del programa no ha cambiado nada, y los datos estan en la del usuario
Bien ((Lista) -eq $antes) 'en la carpeta del programa no se ha escrito nada'
$real = Join-Path $env:APPDATA 'MIDIScoreRecordingSession'
$aparte = Join-Path $env:LOCALAPPDATA "Packages\$($p.PackageFamilyName)\LocalCache\Roaming\MIDIScoreRecordingSession"
"datos en AppData: $(Test-Path $real) | datos en la carpeta privada del paquete: $(Test-Path $aparte)"
Bien ((Test-Path $real) -or (Test-Path $aparte)) 'los datos del programa estan en la carpeta del usuario'
Get-ChildItem $(if (Test-Path $aparte) { $aparte } else { $real }) -ErrorAction SilentlyContinue | Select-Object -First 12 Name, Length | Format-Table | Out-String

# 8. Desinstalar
Remove-AppxPackage $p.PackageFullName
Bien ($null -eq (Get-AppxPackage $id.nombre)) 'se desinstala'
Bien (-not (Test-Path $exe)) 'al desinstalar no queda el programa'
Remove-Item $obra -Force -ErrorAction SilentlyContinue
"fallos: $script:mal"; if ($script:mal) { exit 1 }
exit 0
