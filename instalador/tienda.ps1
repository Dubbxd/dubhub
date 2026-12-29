# SPDX-License-Identifier: GPL-3.0-only
# Crea Dubhub-Tienda.msix con las funciones de Windows, sin instalar el SDK. Primero compilar.cmd.
# Nombre, Editor y Autor los da Partner Center al reservar la app. Sin ellos sale un paquete solo para probar.
param([string]$Nombre = 'DubhubPrueba', [string]$Editor = 'CN=DubhubPrueba, OID.2.25.311729368913984317654407730594956997722=1', [string]$Autor = 'Dubhub', [string]$Exe, [string]$Salida)
$ErrorActionPreference = 'Stop'; $raiz = Split-Path $PSScriptRoot
if (-not $Exe) { $Exe = "$raiz\Dubhub.exe" }; if (-not $Salida) { $Salida = "$raiz\Dubhub-Tienda.msix" }
Add-Type -AssemblyName System.Drawing
Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices; using System.Runtime.InteropServices.ComTypes;
[ComImport, Guid("9099e33b-246f-41e4-881a-008eb613f858"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IEscritor { void Agregar([MarshalAs(UnmanagedType.LPWStr)] string nombre, [MarshalAs(UnmanagedType.LPWStr)] string tipo, int compresion, IStream datos); void Cerrar(IStream manifiesto); }
[ComImport, Guid("beb94909-e451-438b-b5a7-d79e767b75d8"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IFabrica { void Escritor(IStream salida, ref Ajustes a, out IEscritor e); void Lector(IStream entrada, [MarshalAs(UnmanagedType.IUnknown)] out object l); }
[StructLayout(LayoutKind.Sequential)] struct Ajustes { public int zip32; public IntPtr resumen; }
public static class Paquete {
    [DllImport("shlwapi.dll", CharSet = CharSet.Unicode, PreserveSig = false)] static extern void SHCreateStreamOnFileEx(string f, uint modo, uint atr, bool crear, IStream p, out IStream s);
    [DllImport("urlmon.dll", CharSet = CharSet.Unicode, PreserveSig = false)] static extern void CreateUri(string u, uint f, IntPtr r, out IntPtr uri);
    static IStream Abrir(string f, bool nuevo) { IStream s; SHCreateStreamOnFileEx(f, nuevo ? 0x1011u : 0x20u, 0x80, nuevo, null, out s); return s; }
    static IFabrica Fabrica() { return (IFabrica)Activator.CreateInstance(Type.GetTypeFromCLSID(new Guid("5842a140-ff9f-4166-8f5c-62f5b7b0c781"))); }
    public static void Crear(string salida, string manifiesto, string[] nombres, string[] tipos, string[] archivos) {
        Ajustes a = new Ajustes(); a.zip32 = 1; CreateUri("http://www.w3.org/2001/04/xmlenc#sha256", 1, IntPtr.Zero, out a.resumen); IStream s = Abrir(salida, true), m = Abrir(manifiesto, false); IEscritor e; Fabrica().Escritor(s, ref a, out e);
        for (int i = 0; i < nombres.Length; i++) { IStream d = Abrir(archivos[i], false); e.Agregar(nombres[i], tipos[i], 1, d); Marshal.ReleaseComObject(d); }
        e.Cerrar(m); Marshal.ReleaseComObject(e); Marshal.ReleaseComObject(m); Marshal.ReleaseComObject(s); Marshal.Release(a.resumen); }
    public static void Revisar(string f) { IStream s = Abrir(f, false); object l; Fabrica().Lector(s, out l); Marshal.ReleaseComObject(l); Marshal.ReleaseComObject(s); }
}
'@
$t = Join-Path ([IO.Path]::GetTempPath()) ('dubhub-' + [guid]::NewGuid()); New-Item -ItemType Directory "$t\logos" | Out-Null
try {
    # La Store reserva el cuarto número, así que 1.14.2 pasa a ser 1.14.2000.0
    $v = (Get-Item $Exe).VersionInfo; $version = '{0}.{1}.{2}.0' -f $v.FileMajorPart, $v.FileMinorPart, ($v.FileBuildPart * 1000 + $v.FilePrivatePart)
    $x = [IO.File]::ReadAllText("$PSScriptRoot\tienda.xml"); foreach ($c in @(('NOMBRE', $Nombre), ('EDITOR', $Editor), ('AUTOR', $Autor), ('VERSION', $version))) { $x = $x.Replace('{' + $c[0] + '}', [Security.SecurityElement]::Escape($c[1])) }
    [IO.File]::WriteAllText("$t\AppxManifest.xml", $x, (New-Object Text.UTF8Encoding $false))
    $img = [Drawing.Image]::FromFile("$raiz\logo\dubhub-icono.png")
    foreach ($l in @(('Chico', 44, 44), ('Tienda', 50, 50), ('Mediano', 150, 96))) { $b = New-Object Drawing.Bitmap $l[1], $l[1]; $g = [Drawing.Graphics]::FromImage($b); $g.InterpolationMode = 'HighQualityBicubic'; $g.PixelOffsetMode = 'HighQuality'; $o = ($l[1] - $l[2]) / 2; $g.DrawImage($img, [int]$o, [int]$o, [int]$l[2], [int]$l[2]); $g.Dispose(); $b.Save("$t\logos\$($l[0]).png", 'Png'); $b.Dispose() }
    # Sin el filtro de voz: necesita permiso de administrador y la Store no lo admite
    $a = [ordered]@{ 'Dubhub.exe' = $Exe; 'licencias\LICENSE.txt' = "$raiz\LICENSE"; 'licencias\THIRD-PARTY.txt' = "$raiz\THIRD-PARTY.md"; 'licencias\RNNoise.txt' = "$raiz\src\rnnoise\COPYING"; 'licencias\Figtree.txt' = "$raiz\src\res\OFL.txt" }
    foreach ($l in 'Chico', 'Tienda', 'Mediano') { $a["logos\$l.png"] = "$t\logos\$l.png" }; Get-ChildItem "$raiz\dispositivos\*.txt" | ForEach-Object { $a["dispositivos\$($_.Name)"] = $_.FullName }
    $tipo = @{ '.exe' = 'application/x-msdownload'; '.png' = 'image/png'; '.txt' = 'text/plain' }; $n = [string[]]$a.Keys
    $img.Dispose()
    [Paquete]::Crear($Salida, "$t\AppxManifest.xml", $n, [string[]]($n | ForEach-Object { $tipo[[IO.Path]::GetExtension($_)] }), [string[]]$a.Values)
    [Paquete]::Revisar($Salida); "Listo: $Salida, versión $version, $($n.Count) archivos"
} finally { Remove-Item -Recurse -Force $t }
