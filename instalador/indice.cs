// SPDX-License-Identifier: GPL-3.0-only
// Crea resources.pri: le dice a Windows qué tamaño de cada logo usar y cuáles van sin la placa de color detrás.
// Formato descrito por chausner/PriTools (Apache-2.0); aquí solo se escribe, con código propio.
using System; using System.Collections.Generic; using System.IO; using System.Linq; using System.Text;
public static class Indice {
    class Nodo { public string Nombre, Ruta; public Nodo Padre; public List<Nodo> Hijos; public int Num, Indice, Letra; }
    static readonly Dictionary<string, int[]> Tipos = new Dictionary<string, int[]> { { "scale", new[] { 2, 200, 750 } }, { "targetsize", new[] { 4, 300, 500 } }, { "altform", new[] { 7, 100, 0 } } };   // tipo, prioridad y nota de reserva
    static BinaryWriter Nuevo() { return new BinaryWriter(new MemoryStream()); }
    static byte[] Datos(BinaryWriter w) { while (w.BaseStream.Position % 8 != 0) w.Write((byte)0); w.Flush(); return ((MemoryStream)w.BaseStream).ToArray(); }
    static void H(BinaryWriter w, params int[] v) { foreach (int x in v) w.Write((ushort)x); }
    static void Texto(BinaryWriter w, string s) { w.Write(Encoding.Unicode.GetBytes(s + "\0")); }
    static uint crc;
    static void Suma(byte[] b) { foreach (byte x in b) { crc ^= x; for (int k = 0; k < 8; k++) crc = (crc & 1) != 0 ? crc >> 1 ^ 0xEDB88320 : crc >> 1; } }
    static void Suma(int v) { Suma(BitConverter.GetBytes(v)); }
    static void Suma(string s) { byte[] b = Encoding.Unicode.GetBytes(s.ToLowerInvariant() + "\0"); Suma(b.Length); Suma(b); }
    public static uint Control(string unico, string nombre, string[] ambitos, string[] items) {
        crc = 0xFFFFFFFF; Suma(unico); Suma(nombre); Suma(new byte[] { 1, 0, 0, 0 });
        foreach (string[] l in new[] { ambitos, items }) { Suma(0); Suma(0); Suma(1); Suma(l.Length); foreach (string s in l) Suma(s); } return ~crc; }
    // archivos: rutas como logos\Chico.targetsize-24_altform-unplated.png, todas dentro de la carpeta «logos»
    public static byte[] Crear(string paquete, string[] archivos) {
        const string carpeta = "logos"; var logos = new SortedDictionary<string, List<string[]>>(StringComparer.OrdinalIgnoreCase);   // logo → variantes: ruta y calificadores
        foreach (string a in archivos) { string[] p = Path.GetFileName(a).Split('.'); if (p.Length < 2 || p.Length > 3 || Path.GetDirectoryName(a) != carpeta) throw new ArgumentException(a); string n = p[0] + "." + p.Last(); if (!logos.ContainsKey(n)) logos[n] = new List<string[]>(); logos[n].Add(new[] { a, p.Length == 3 ? p[1].ToLowerInvariant() : "" }); }
        // Calificadores, conjuntos y decisiones
        var valores = new List<string> { "" }; var conjuntos = new List<string> { "" }; Func<string, int> peso = q => q == "" ? 0 : q.Split('_').Sum(x => Tipos[x.Split('-')[0]][1]);
        foreach (var l in logos.Values) { l.Sort((x, y) => { int d = peso(y[1]) - peso(x[1]); return d != 0 ? d : string.CompareOrdinal(x[1], y[1]); }); foreach (var v in l) if (!conjuntos.Contains(v[1])) { conjuntos.Add(v[1]); foreach (string q in v[1].Split('_')) if (!valores.Contains(q)) valores.Add(q); } }
        var tabla = new List<int> { 0 }; var tc = new List<int[]> { new[] { 0, 0 } }; var td = new List<int[]> { new[] { 0, 0 }, new[] { 0, 1 } }; var decision = new List<int>();
        foreach (string c in conjuntos.Skip(1)) { var q = c.Split('_'); tc.Add(new[] { tabla.Count, q.Length }); tabla.AddRange(q.Select(x => valores.IndexOf(x))); }
        foreach (var l in logos.Values) { decision.Add(td.Count); td.Add(new[] { tabla.Count, l.Count }); tabla.AddRange(l.Select(v => conjuntos.IndexOf(v[1]))); }
        var w = Nuevo(); string letras = "\0"; var donde = new List<int> { 0 }; foreach (string v in valores.Skip(1)) { donde.Add(letras.Length); letras += v.Substring(v.IndexOf('-') + 1).ToUpperInvariant() + "\0"; }
        H(w, valores.Count, valores.Count, tc.Count, td.Count, tabla.Count, letras.Length); foreach (var x in td.Concat(tc)) H(w, x);
        for (int i = 0; i < valores.Count; i++) { int[] t = i == 0 ? null : Tipos[valores[i].Split('-')[0]]; H(w, i, i == 0 ? 0 : t[1], i == 0 ? 0 : t[2], 0); }
        for (int i = 0; i < valores.Count; i++) { if (i == 0) H(w, 0, 0, 0, 1); else H(w, 2, Tipos[valores[i].Split('-')[0]][0], 0, 10); w.Write(donde[i]); }
        H(w, tabla.ToArray()); w.Write(Encoding.Unicode.GetBytes(letras)); byte[] decisiones = Datos(w);
        // Árbol de nombres: raíz, Files, la carpeta y sus logos
        var raiz = new Nodo { Nombre = "", Ruta = "", Hijos = new List<Nodo>() }; var files = new Nodo { Nombre = "Files", Ruta = "Files", Padre = raiz, Hijos = new List<Nodo>() }; var dir = new Nodo { Nombre = carpeta, Ruta = "Files/" + carpeta, Padre = files, Hijos = new List<Nodo>() }; raiz.Hijos.Add(files); files.Hijos.Add(dir);
        foreach (string n in logos.Keys) dir.Hijos.Add(new Nodo { Nombre = n, Ruta = dir.Ruta + "/" + n, Padre = dir, Indice = dir.Hijos.Count });
        var ambitos = new[] { raiz, files, dir }; var todos = ambitos.Concat(dir.Hijos).ToArray(); for (int i = 0; i < todos.Length; i++) { todos[i].Num = i; if (i < 3) todos[i].Indice = i; }
        string unico = "ms-appx://" + paquete + "/", nombres = "\0"; foreach (var n in todos.Skip(1)) { n.Letra = nombres.Length; nombres += n.Nombre + "\0"; }
        w = Nuevo(); H(w, 1, unico.Length + 1, paquete.Length + 1, 0); w.Write(Encoding.ASCII.GetBytes("[def_hnamesx]  \0")); H(w, 1, 0); w.Write(0); w.Write(Control(unico, paquete, ambitos.Select(n => n.Ruta).ToArray(), dir.Hijos.Select(n => n.Ruta).ToArray())); w.Write(ambitos.Length); w.Write(dir.Hijos.Count); Texto(w, unico); Texto(w, paquete); H(w, 0);
        int largo = 28 + 12 * todos.Length + 8 * ambitos.Length + 2 * dir.Hijos.Count + nombres.Length; H(w, todos.Max(n => n.Ruta.Length), 0); foreach (int x in new[] { todos.Length, ambitos.Length, dir.Hijos.Count, 0, (largo + 7) / 8 * 8, nombres.Length }) w.Write(x);
        foreach (var n in todos) { H(w, n.Padre == null ? 0 : n.Padre.Num, n.Ruta.Length, n.Nombre == "" ? 0 : char.ToUpperInvariant(n.Nombre[0])); w.Write((byte)n.Nombre.Length); w.Write((byte)(n.Nombre == "" ? 16 : n.Hijos == null ? 32 : 48)); H(w, n.Letra, n.Indice); }
        foreach (var n in ambitos) H(w, n.Num, n.Hijos.Count, n.Hijos[0].Num, 0); H(w, dir.Hijos.Select(n => n.Num).ToArray()); w.Write(Encoding.ASCII.GetBytes(nombres)); byte[] esquema = Datos(w);
        // Qué archivo toca en cada caso
        int total = logos.Values.Sum(l => l.Count), k = 0; w = Nuevo(); H(w, 0, 0, 2, 0, 0, 7, 1, 1); w.Write(logos.Count); w.Write(total); w.Write(0L); for (int i = 0; i < 7; i++) { w.Write(4); w.Write(i); } H(w, 0, 0, logos.Count, 0);
        foreach (var l in logos.Values) { H(w, decision[k], logos.Values.Take(k).Sum(x => x.Count)); k++; } for (int i = 0; i < total; i++) { w.Write((byte)1); w.Write((byte)5); H(w, 0, i, 4); } byte[] mapa = Datos(w);
        var rutas = Nuevo(); w = Nuevo(); w.Write(0); H(w, total, 0); var pos = new List<int[]>(); foreach (var v in logos.Values.SelectMany(l => l)) { while (rutas.BaseStream.Position % 4 != 0) rutas.Write((byte)0); byte[] b = Encoding.ASCII.GetBytes(v[0] + "\0"); pos.Add(new[] { (int)rutas.BaseStream.Position, b.Length }); rutas.Write(b); }
        while (rutas.BaseStream.Position % 4 != 0) rutas.Write((byte)0); rutas.Flush(); byte[] r = ((MemoryStream)rutas.BaseStream).ToArray(); w.Write(r.Length); foreach (var x in pos) H(w, x); w.Write(r); byte[] lista = Datos(w);
        w = Nuevo(); H(w, 1, 0xFFFF, 0, 1, 1, 1, 3, 0, 1, 0, 2, 0, 3, 4); byte[] portada = Datos(w);
        // Todo junto
        var partes = new[] { new KeyValuePair<string, byte[]>("[mrm_decn_info]\0", decisiones), new KeyValuePair<string, byte[]>("[mrm_pridescex]\0", portada), new KeyValuePair<string, byte[]>("[mrm_hschemaex] ", esquema), new KeyValuePair<string, byte[]>("[mrm_res_map2_]\0", mapa), new KeyValuePair<string, byte[]>("[mrm_dataitem] \0", lista) };
        int inicio = 32 + 32 * partes.Length, fin = inicio + partes.Sum(p => p.Value.Length + 40) + 16, en = 0; w = Nuevo(); byte[] marca = Encoding.ASCII.GetBytes("mrm_pri2"); w.Write(marca); H(w, 0, 1); w.Write(fin); w.Write(32); w.Write(inicio); H(w, partes.Length, 0xFFFF); w.Write(0);
        foreach (var p in partes) { w.Write(Encoding.ASCII.GetBytes(p.Key)); w.Write(0L); w.Write(en); w.Write(p.Value.Length + 40); en += p.Value.Length + 40; }
        foreach (var p in partes) { int n = p.Value.Length + 40; w.Write(Encoding.ASCII.GetBytes(p.Key)); w.Write(0L); w.Write(n); w.Write(0); w.Write(p.Value); w.Write(0xDEF5FADE); w.Write(n); }
        w.Write(0xDEFFFADE); w.Write(fin); w.Write(marca); return Datos(w);
    }
}
