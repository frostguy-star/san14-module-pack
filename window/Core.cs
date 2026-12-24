// 게임성 개선 모듈팩: 설정 읽고 쓰기, 설치와 제거, 내 설정, 기록 정리, 새 버전, 제보 글. 화면은 Window.cs
// 게임 폴더 안의 우리 파일만 만들고 지운다. 레지스트리는 스팀 위치를 읽기만 한다.
using System; using System.Collections.Generic; using System.Diagnostics; using System.Globalization; using System.IO; using System.IO.Compression;
using System.Linq; using System.Runtime.InteropServices; using System.Security.Cryptography; using System.Text; using System.Text.RegularExpressions;
namespace ModulePack {

class Fail : Exception { public bool Admin; public Fail(string m, bool admin = false) : base(m) { Admin = admin; } }  // 글을 그대로 사용자에게 보임

static class Txt {
  static readonly UTF8Encoding Bom = new UTF8Encoding(true);
  public static string Read(string path) {  // 메모장이 어떤 꼴로 저장했어도 읽음
    var b = File.ReadAllBytes(path); string t;
    if (b.Length >= 2 && b[0] == 0xFF && b[1] == 0xFE) return Encoding.Unicode.GetString(b, 2, b.Length - 2);
    try { t = new UTF8Encoding(false, true).GetString(b); } catch (DecoderFallbackException) { t = Encoding.GetEncoding(949).GetString(b); }
    return t.TrimStart('\uFEFF');
  }
  public static string[] Lines(string t) => t.Replace("\r\n", "\n").Split('\n');
  public static void Put(string path, byte[] bytes) {  // 다 쓴 뒤에 한 번에 바꿈: 게임이 반쯤 쓴 파일을 읽는 일이 없게
    if (File.Exists(path)) File.SetAttributes(path, FileAttributes.Normal);
    var tmp = path + ".tmp"; File.WriteAllBytes(tmp, bytes);
    try {
      if (!File.Exists(path)) File.Move(tmp, path);
      else try { File.Replace(tmp, path, null); } catch (Exception e) when (e is IOException || e is UnauthorizedAccessException || e is PlatformNotSupportedException) { File.WriteAllBytes(path, bytes); }
    } finally { if (File.Exists(tmp)) File.Delete(tmp); }
  }
  public static void Write(string path, string text) => Put(path, Bom.GetPreamble().Concat(Bom.GetBytes(string.Join("\r\n", Lines(text)))).ToArray());
  public static string Hash(byte[] b) { using (var s = SHA256.Create()) return string.Concat(s.ComputeHash(b).Select(x => x.ToString("x2"))); }
  public static string HashFile(string path) => Hash(File.ReadAllBytes(path));
  public static Dictionary<string, List<string>> Pairs(string path) {  // '이름 = 값' 줄들. 같은 이름이 여럿이면 모두 모음
    var d = new Dictionary<string, List<string>>();
    foreach (var l in Lines(Read(path))) { var m = Regex.Match(l, @"^\s*([^;=]+?)\s*=\s*(.*?)\s*$"); if (!m.Success) continue;
      if (!d.TryGetValue(m.Groups[1].Value, out var v)) d[m.Groups[1].Value] = v = new List<string>(); v.Add(m.Groups[2].Value); }
    return d;
  }
  public static string One(this Dictionary<string, List<string>> d, string k) => d.TryGetValue(k, out var v) ? v[0] : "";
  public static List<string> All(this Dictionary<string, List<string>> d, string k) => d.TryGetValue(k, out var v) ? v : new List<string>();
}

// ---- 설정 파일 (Sympathy.ini) ----
// 칸, 묶음, 설명은 모두 설정 파일의 글에서 만든다. 창이 따로 아는 이름은 늘 보이는 묶음(Front)뿐
class Line { public int D; public string X; }
class Opt {
  public string G, N, Key, D, R, Raw, T = "text", V = "", U = "", Val;  // T: sw 켬/끔, num 숫자, sel 고르기, text 글. 값은 늘 파일에 적히는 글자
  public double Lo, Hi; public List<Line> More; public List<KeyValuePair<string, string>> O = new List<KeyValuePair<string, string>>();
  static string Sq(string s) => Regex.Replace(s, @"\s", "");
  static double Num(string s) => double.Parse(s, CultureInfo.InvariantCulture);
  public static string Str(double n) => n.ToString("0.##", CultureInfo.InvariantCulture);
  public void Kind() {  // 괄호 속 글 -> 칸 종류와 기본값
    Match m; void Add(string a, string b) => O.Add(new KeyValuePair<string, string>(a, b));
    if ((m = Regex.Match(R, "기본 ([켬끔])$")).Success) { T = "sw"; V = m.Groups[1].Value; }
    else if ((m = Regex.Match(R, @"^([\d.]+)~([\d.]+) ?([^,]*), 기본 ([\d.]+)$")).Success) { T = "num"; Lo = Num(m.Groups[1].Value); Hi = Num(m.Groups[2].Value); U = m.Groups[3].Value; V = m.Groups[4].Value; }
    else if ((m = Regex.Match(R, @"^(.+?) 중 하나\. 기본 (.+)$")).Success) { T = "sel"; V = m.Groups[2].Value; foreach (var o in m.Groups[1].Value.Split(',')) Add(o.Trim(), o.Trim()); }
    else if ((m = Regex.Match(R, @"^(\d+) 또는 (\d+)(\S*), 기본 (\d+)$")).Success) { T = "num"; Lo = Num(m.Groups[1].Value); Hi = Num(m.Groups[2].Value); U = m.Groups[3].Value; V = m.Groups[4].Value; }  // '7 또는 8명'도 다른 칸 수처럼 − + 로
    else if ((m = Regex.Match(R, @"^(\d+ [^,.]+(?:, \d+ [^,.]+)+)\. 기본 (\d+)$")).Success) { T = "sel"; V = m.Groups[2].Value; foreach (var o in m.Groups[1].Value.Split(',')) { var p = o.Trim().Split(new[] { ' ' }, 2); Add(p[0], p[1]); } }
    else if ((m = Regex.Match(R, "^기본 (.+)$")).Success && m.Groups[1].Value != "비움") V = m.Groups[1].Value;
  }
  public bool IsKey => Key.Contains("단축키");
  public string Read(string raw) {  // 파일의 글자 -> 바른 값. 모드가 못 알아보는 값이면 null
    raw = raw.Trim(); Match m;
    switch (T) {
      case "sw": return Regex.IsMatch(raw, "^[끔끄0]") ? "끔" : Regex.IsMatch(raw, "^[켬켜1]") ? "켬" : null;
      case "num": if (!(m = Regex.Match(raw, @"^\+?(\d+\.?\d*|\.\d+)")).Success) return null; var n = Num(m.Groups[1].Value); return n >= Lo && n <= Hi ? Str(n) : null;
      case "sel": return O.Where(o => Sq(o.Key) == Sq(raw)).Select(o => o.Key).FirstOrDefault();
      default: return IsKey && !Hotkey(raw) ? null : raw;
    }
  }
  public static bool Hotkey(string v) {  // 모드의 parse_hotkey와 같은 규칙
    int mod = 0, key = 0;
    foreach (var p in Sq(v).ToUpperInvariant().Split('+')) {
      if (Regex.IsMatch(p, "^(CTRL|컨트롤|SHIFT|시프트|ALT|알트)$")) mod++;
      else if (key == 0 && Regex.IsMatch(p, "^[A-Z0-9]$")) key = 1; else if (key == 0 && Regex.IsMatch(p, "^F([1-9]|1[0-2])$")) key = 2; else return false;
    }
    return key == 2 || (key == 1 && mod > 0);
  }
  public string Show(string v) => T == "sel" ? O.First(o => o.Key == v).Value : T == "num" ? v + (U == "퍼센트" ? "%" : U) : v == "" ? "비움" : v;
}
class Ini {
  public static readonly string[] Front = { "주요 설정", "한 사람의 한도", "인연첩", "비우고 시작한 판" };
  public static Dictionary<string, string> Renamed = new Dictionary<string, string>();  // 옛 이름 -> 지금 이름(빈칸 없이). pack.txt에서
  public List<Opt> S = new List<Opt>(); public List<string> G = new List<string>(); public Dictionary<string, List<Line>> I = new Dictionary<string, List<Line>>();
  public List<string[]> H = new List<string[]>(), W = new List<string[]>();  // 맨 위의 '이름: 글'과 쓰는 말
  public static string Key(string name) { var k = Regex.Replace(name, @"\s", ""); return Renamed.TryGetValue(k, out var r) ? r : k; }
  public static string Name(string g) => Regex.Replace(g, @"^\d+\.\s*", "");
  static Line Cut(string l) { var b = l.Substring(1); return new Line { D = Math.Max(0, (b.Length - b.TrimStart().Length - 1) / 2), X = b.Trim() }; }
  public static Ini Parse(string text) {
    var r = new Ini(); List<Line> top = null, c = new List<Line>(); string g = null; Match m;
    foreach (var l in Txt.Lines(text)) {
      if ((m = Regex.Match(l, @"^\[(.+)\]\s*$")).Success) { g = m.Groups[1].Value.Trim(); r.G.Add(g); c = new List<Line>(); }
      else if (l.StartsWith(";=")) { if (g != null && c.Count > 0 && r.S.All(s => s.G != g)) r.I[g] = c; else if (g == null && top == null) top = c; c = new List<Line>(); }
      else if (l.StartsWith(";")) { if (l.Substring(1).Trim() != "") c.Add(Cut(l)); }
      else if (g != null && l.Contains("=")) {
        var p = l.Split(new[] { '=' }, 2); var d = c.Count > 0 ? c[0].X : ""; var o = new Opt { G = g, N = p[0].Trim(), Raw = p[1].Trim(), R = "", More = c.Skip(1).ToList() };
        if ((m = Regex.Match(d, @"\s*\(([^()]*기본[^()]*)\)")).Success) { o.R = m.Groups[1].Value; d = d.Replace(m.Value, ""); }
        o.D = d; o.Key = Key(o.N); o.Kind(); o.Val = o.Read(o.Raw) ?? o.V; r.S.Add(o); c = new List<Line>();
      }
      else if (g != null) c = new List<Line>();
    }
    foreach (var q in top ?? new List<Line>()) {
      m = Regex.Match(q.X, "^([^:.]{1,16}): (.+)$");
      if (q.D == 0) r.H.Add(m.Success ? new[] { m.Groups[1].Value, m.Groups[2].Value } : new[] { "", q.X });
      else if (r.H.Count > 0 && r.H.Last()[0].EndsWith("쓰는 말") && m.Success) r.W.Add(new[] { m.Groups[1].Value, m.Groups[2].Value });
      else if (r.H.Count > 0) r.H.Last()[1] += " " + q.X;
    }
    return r;
  }
  public static string Set(string text, IDictionary<string, string> change, out List<string> missing) {  // '=' 뒤의 값만 바꿈. 설명과 차례는 그대로
    var left = new HashSet<string>(change.Keys); var a = Txt.Lines(text); bool g = false;
    for (int i = 0; i < a.Length; i++) {
      if (a[i].StartsWith("[")) g = true; if (!g || a[i].StartsWith(";")) continue;
      var m = Regex.Match(a[i], @"^([^=]+?)\s*="); if (!m.Success) continue;
      var k = Key(m.Groups[1].Value); if (change.TryGetValue(k, out var v)) { left.Remove(k); a[i] = (m.Groups[1].Value + " = " + v).TrimEnd(); }
    }
    missing = left.ToList(); return string.Join("\r\n", a);
  }
  public Dictionary<string, string> Edits(string[] val = null) {  // 기본값과 다른 것만
    var e = new Dictionary<string, string>(); for (int i = 0; i < S.Count; i++) { var v = val == null ? S[i].Val : val[i]; if (v != S[i].V) e[S[i].Key] = v; } return e;
  }
  public Dictionary<string, string> Carry(string old) {  // 옛 설정 파일에서 사용자가 고친 값만. 옛 파일에 적힌 기본값과 견줌(기본값은 판마다 바뀌므로)
    var by = S.ToDictionary(s => s.Key); var e = new Dictionary<string, string>();
    foreach (var o in Parse(old).S) if (by.TryGetValue(o.Key, out var s) && s.Read(o.Raw) is string v && v != (o.R != "" ? s.Read(o.V) : s.V)) e[o.Key] = v;
    return e;
  }
}

// ---- 게임 폴더 ----
class State {
  public string Game = "", Slot, Ver = "", Mod = "", Build = "", Kind = "none";  // none 없음 / on 설치됨 / hand 설치 기록 없이 파일만 있음 / other 켜는 파일 이름을 둘 다 남이 씀
  public bool Ok, Running, Lost, Dll; public List<string> Ours = new List<string>();
}
static class Game {
  public const string Product = "게임성 개선 모듈팩", Exe = "SAN14CE_KO.exe", Dll = "SAN14_Sympathy.dll", Record = "SAN14_ModulePack_install.txt", LoadLog = "SAN14_ModulePack_log.txt";
  const string Dir = @"steamapps\common\Romance_of_the_Three_Kingdoms_14", OldLoader = "d71dace4b7c87472f6ea8d03b26566a7fce52451e2bc83b681b344c1359fcf42";  // 이름 정보가 없던 옛 로더
  public static readonly string[] Loaders = { "MFReadWrite.dll", "VERSION.dll" };
  public static bool Is(string dir) => !string.IsNullOrEmpty(dir) && File.Exists(Path.Combine(dir, Exe));
  public static IEnumerable<string> SteamRoots() {
    foreach (var k in new[] { new[] { @"HKEY_CURRENT_USER\Software\Valve\Steam", "SteamPath" }, new[] { @"HKEY_LOCAL_MACHINE\SOFTWARE\WOW6432Node\Valve\Steam", "InstallPath" } })
      if (Microsoft.Win32.Registry.GetValue(k[0], k[1], null) is string p && p != "") yield return p.Replace('/', '\\');
  }
  public static string Find(IEnumerable<string> roots) {
    foreach (var r in roots) {
      var all = new List<string> { r }; var v = Path.Combine(r, @"steamapps\libraryfolders.vdf");
      try { if (File.Exists(v)) all.AddRange(Regex.Matches(File.ReadAllText(v), "\"path\"\\s+\"([^\"]+)\"").Cast<Match>().Select(m => m.Groups[1].Value.Replace(@"\\", @"\"))); } catch (IOException) { }
      foreach (var a in all) { var g = Path.Combine(a, Dir); if (Is(g)) return g; }
    }
    return "";
  }
  public static string BuildOf(string exe) {  // 실행 파일의 만든 때와 크기. 모드가 견주는 것과 같은 두 값
    try { using (var f = new FileStream(exe, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete)) { var b = new byte[4096]; f.Read(b, 0, 4096); int p = BitConverter.ToInt32(b, 60); return $"{BitConverter.ToUInt32(b, p + 8):X} {BitConverter.ToUInt32(b, p + 80):X}"; } }
    catch (Exception) { return ""; }
  }
  public static bool IsRunning(string game) {
    foreach (var p in Process.GetProcessesByName(Path.GetFileNameWithoutExtension(Exe))) using (p) {
      string f = null; try { f = p.MainModule.FileName; } catch (Exception) { }
      if (f == null || string.Equals(f, Path.Combine(game, Exe), StringComparison.OrdinalIgnoreCase)) return true;  // 어디서 켰는지 못 읽으면 켜진 것으로 봄
    }
    return false;
  }
  public static bool IsOurs(string path) => FileVersionInfo.GetVersionInfo(path).ProductName == Product || Txt.HashFile(path) == OldLoader;
  public static State Look(string game) {
    var s = new State { Game = game ?? "" }; if (!Is(game)) return s; string P(string n) => Path.Combine(game, n);
    s.Ok = true; s.Running = IsRunning(game); s.Build = BuildOf(P(Exe));
    foreach (var n in Loaders) { bool has = File.Exists(P(n)), mine = has && IsOurs(P(n)); if (mine) s.Ours.Add(n); if (s.Slot == null && (!has || mine)) s.Slot = n; }
    s.Dll = File.Exists(P(Dll));
    if (File.Exists(P(Record))) { var r = Txt.Pairs(P(Record)); s.Ver = r.One("버전"); s.Mod = r.One("모듈"); s.Lost = !s.Dll || s.Ours.Count == 0; }
    s.Kind = s.Ver != "" ? "on" : s.Dll && s.Ours.Count > 0 ? "hand" : s.Slot == null ? "other" : "none"; return s;
  }
}

// ---- 묶음과 설치 ----
class Pack {  // 버전 하나의 소개. Src: 파일이 든 폴더(이미 있을 때), Url: GitHub에서 받을 곳
  public string V = "", Date = "", Mod = "", Src = "", Url = "", Digest = "", Repo = "", Build = ""; public List<string> Notes = new List<string>(), Renamed = new List<string>();
  public static Version Ver(string v) => Version.TryParse(v.TrimStart('v'), out var r) ? r : new Version(0, 0);
  public static Pack Open(string src) { var p = Txt.Pairs(Path.Combine(src, "pack.txt")); return new Pack { V = p.One("버전"), Date = p.One("날짜"), Mod = p.One("모듈"), Repo = p.One("저장소"), Build = p.One("게임"), Notes = p.All("바뀐 내용"), Renamed = p.All("옛 이름"), Src = src }; }
  public void UseNames() { foreach (var r in Renamed) { var p = r.Split(' '); if (p.Length == 2) Ini.Renamed[p[0]] = p[1]; } }  // 옛 설정 이름을 알아보게
  public static List<Pack> Releases(string json, string repo) {  // GitHub Releases 목록. 글의 첫 줄은 모듈 버전, '-' 줄은 바뀐 내용
    var l = new List<Pack>(); string S(Dictionary<string, object> d, string k) => d.TryGetValue(k, out var v) ? v as string ?? "" : "";
    foreach (Dictionary<string, object> r in (object[])new System.Web.Script.Serialization.JavaScriptSerializer { MaxJsonLength = 1 << 24 }.DeserializeObject(json)) {
      if (Equals(r["draft"], true) || Equals(r["prerelease"], true) || !Regex.IsMatch(S(r, "tag_name"), @"^v?\d+(\.\d+)+$")) continue;
      var a = ((object[])r["assets"]).Cast<Dictionary<string, object>>().FirstOrDefault(x => S(x, "name").EndsWith(".zip") && S(x, "browser_download_url").StartsWith($"https://github.com/{repo}/releases/download/", StringComparison.OrdinalIgnoreCase)); if (a == null) continue;
      var t = Txt.Lines(S(r, "body")).Select(x => x.Trim()).Where(x => x != "").ToList();
      l.Add(new Pack { V = S(r, "tag_name").TrimStart('v'), Date = S(r, "published_at").PadRight(10).Substring(0, 10).Trim(), Mod = t.FirstOrDefault(x => !Regex.IsMatch(x, "^[-*#]")) ?? "", Notes = t.Where(x => Regex.IsMatch(x, "^[-*] ")).Select(x => x.Substring(2)).ToList(), Url = S(a, "browser_download_url"), Digest = S(a, "digest") });
    }
    return l;
  }
}
static class Setup {
  public const string App = "게임성 개선 모듈팩";  // 프로그램, 그 폴더, 바로가기의 이름. 버전 번호를 안 넣어 바로가기가 끊기지 않게 함
  static readonly string[] Payload = { Game.Dll, "Sympathy.ini", "MFReadWrite.dll", "VERSION.dll" }, Rest = { "LICENSE.txt", "먼저 읽어 주세요.txt" };
  public static string Home(string game) => Path.Combine(game, App);
  public static string IniPath(string game) => Path.Combine(game, @"Sympathy\Sympathy.ini");
  public static void Verify(string src) {
    var want = File.Exists(Path.Combine(src, "hash.txt")) ? Txt.Lines(Txt.Read(Path.Combine(src, "hash.txt"))).Where(l => l.Length > 65).ToDictionary(l => l.Substring(65), l => l.Substring(0, 64)) : new Dictionary<string, string>();
    foreach (var n in Payload) {
      if (!File.Exists(Path.Combine(src, n))) throw new Fail($"묶음에 {n} 파일이 없습니다. 백신이 지웠거나 압축이 다 안 풀렸을 수 있습니다. 압축을 다시 풀어 주세요.");
      if (!want.TryGetValue(n, out var h) || h != Txt.HashFile(Path.Combine(src, n))) throw new Fail($"{n} 파일이 처음 것과 다릅니다. 받은 곳에서 다시 받아 주세요.");
    }
  }
  static void CanChange(string game, IEnumerable<string> names) {  // 하나라도 바꾸기 전에, 모두 바꿀 수 있는지
    try { var t = Path.Combine(game, "SAN14_ModulePack_test.tmp"); File.WriteAllText(t, ""); File.Delete(t); } catch (UnauthorizedAccessException) { throw new Fail("게임 폴더에 쓸 권한이 없습니다. 관리자 권한으로 다시 열어 주세요.", true); }
    foreach (var f in names.Select(n => Path.Combine(game, n)).Where(File.Exists))
      try { File.SetAttributes(f, FileAttributes.Normal); new FileStream(f, FileMode.Open, FileAccess.ReadWrite, FileShare.None).Dispose(); }
      catch (Exception e) when (e is IOException || e is UnauthorizedAccessException) { throw new Fail($"{Path.GetFileName(f)} 파일을 다른 프로그램이 쓰고 있습니다. 게임을 끄고 다시 눌러 주세요."); }
  }
  public static void Install(string game, string src, IDictionary<string, string> edits) {  // edits: 기본값과 다르게 둘 설정
    var s = Game.Look(game); string P(string n) => Path.Combine(game, n);
    if (!s.Ok) throw new Fail("게임 폴더를 먼저 골라 주세요.");
    if (s.Running) throw new Fail("게임을 끈 뒤에 다시 눌러 주세요.");
    if (s.Slot == null) throw new Fail("다른 모드가 MFReadWrite.dll과 VERSION.dll을 모두 쓰고 있어 설치를 멈췄습니다. 아무것도 바꾸지 않았습니다.");
    Verify(src); var p = Pack.Open(src); p.UseNames(); edits = edits.GroupBy(e => Ini.Key(e.Key)).ToDictionary(g => g.Key, g => g.First().Value); CanChange(game, s.Ours.Concat(new[] { Game.Dll }));
    var put = new[] { Game.Dll, s.Slot }.ToDictionary(n => n, n => File.ReadAllBytes(Path.Combine(src, n))); var drop = s.Ours.Where(n => n != s.Slot).ToList();
    var old = put.Keys.Concat(drop).ToDictionary(n => n, n => File.Exists(P(n)) ? File.ReadAllBytes(P(n)) : null);
    var ini = IniPath(game); Directory.CreateDirectory(Path.GetDirectoryName(ini));
    var fresh = Txt.Read(Path.Combine(src, "Sympathy.ini")); var tpl = Ini.Parse(fresh).S.ToDictionary(o => o.Key);
    var text = Ini.Set(fresh, edits.Where(e => tpl.ContainsKey(e.Key) && tpl[e.Key].Read(e.Value) != null).ToDictionary(e => e.Key, e => e.Value), out _); var was = File.Exists(ini) ? Txt.Read(ini) : null;
    try {
      foreach (var f in put) {
        Txt.Put(P(f.Key), f.Value); string now = ""; try { now = Txt.HashFile(P(f.Key)); } catch (Exception) { }
        if (now != Txt.Hash(f.Value)) throw new Fail($"{f.Key} 파일을 넣자마자 사라지거나 바뀌었습니다. 백신이 막은 것 같습니다. 백신 기록을 봐 주세요.");
      }
      foreach (var n in drop) File.Delete(P(n));
      Txt.Write(ini, text);
      Txt.Write(P(Game.Record), $"; {App} 설치 기록. 버전을 알아보는 데 쓰니 지우지 마세요.\n버전 = {p.V}\n모듈 = {p.Mod}\n설치한 때 = {DateTime.Now:yyyy-MM-dd HH:mm}\n" + string.Concat(put.Select(f => $"파일 = {f.Key} {Txt.Hash(f.Value)}\n")));
    } catch (Exception) {  // 하나라도 안 되면 모두 전으로
      foreach (var f in old) try { if (f.Value != null) Txt.Put(P(f.Key), f.Value); else File.Delete(P(f.Key)); } catch (Exception) { }
      if (was != null) try { Txt.Write(ini, was); } catch (Exception) { }
      throw;
    }
    if (was != null && Regex.Replace(was, @"\s", "") != Regex.Replace(text, @"\s", "")) try { Txt.Write(Path.Combine(Path.GetDirectoryName(ini), "Sympathy_설치전.ini"), was); } catch (Exception) { }  // 여벌
  }
  public static void Remove(string game) {  // 우리 파일만. 설정과 기록(Sympathy 폴더)과 이 프로그램은 남김
    var s = Game.Look(game); if (s.Running) throw new Fail("게임을 끈 뒤에 다시 눌러 주세요.");
    CanChange(game, s.Ours.Concat(new[] { Game.Dll }));
    foreach (var n in s.Ours.Concat(new[] { Game.Dll, Game.LoadLog, Game.Record })) File.Delete(Path.Combine(game, n));
  }
  // 프로그램을 게임 폴더의 정해진 자리에 둔다. 그 자리의 것이 더 새것이면 안 건드림. 새로 만들었으면 true
  public static bool Settle(string game, string root) {
    var home = Home(game); var files = Path.Combine(home, "files"); var exe = Path.Combine(home, App + ".exe"); bool first = !File.Exists(exe);
    if (string.Equals(Path.GetFullPath(root).TrimEnd('\\'), Path.GetFullPath(home).TrimEnd('\\'), StringComparison.OrdinalIgnoreCase)) return false;
    if (!first && File.Exists(Path.Combine(files, "pack.txt")) && Pack.Ver(Pack.Open(files).V) > Pack.Ver(Pack.Open(Path.Combine(root, "files")).V)) return false;
    Directory.CreateDirectory(files);
    foreach (var f in Directory.GetFiles(files)) if (Path.GetFileName(f) != "window.txt") File.Delete(f);
    foreach (var d in new[] { "files", "설명" }) if (Directory.Exists(Path.Combine(root, d))) CopyDir(Path.Combine(root, d), Path.Combine(home, d));
    foreach (var n in Rest) if (File.Exists(Path.Combine(root, n))) Txt.Put(Path.Combine(home, n), File.ReadAllBytes(Path.Combine(root, n)));
    var b = File.ReadAllBytes(Path.Combine(root, App + ".exe"));
    if (!first && Txt.Hash(b) != Txt.HashFile(exe)) { Sweep(home); File.Move(exe, exe + "." + DateTime.Now.Ticks + ".old"); }  // 켜져 있는 프로그램은 지울 수는 없어도 이름은 바꿀 수 있음
    if (!File.Exists(exe)) File.WriteAllBytes(exe, b); return first;
  }
  static void CopyDir(string a, string b) { Directory.CreateDirectory(b); foreach (var f in Directory.GetFiles(a)) if (Path.GetFileName(f) != "window.txt") Txt.Put(Path.Combine(b, Path.GetFileName(f)), File.ReadAllBytes(f)); foreach (var d in Directory.GetDirectories(a)) CopyDir(d, Path.Combine(b, Path.GetFileName(d))); }
  public static void Sweep(string home) { try { foreach (var f in Directory.GetFiles(home, App + ".exe.*.old")) File.Delete(f); } catch (Exception) { } }
  public static string Unzip(string zip, string dir, string digest) {  // 받은 ZIP을 확인하고 풀어, 프로그램이 든 폴더를 돌려줌
    if (digest.StartsWith("sha256:") && Txt.HashFile(zip) != digest.Substring(7)) throw new Fail("받은 파일이 온전하지 않습니다. 잠시 뒤 다시 눌러 주세요.");
    ZipFile.ExtractToDirectory(zip, dir, Encoding.UTF8);
    var p = Directory.GetFiles(dir, "pack.txt", SearchOption.AllDirectories).FirstOrDefault(); if (p == null) throw new Fail("받은 묶음의 모양이 다릅니다. GitHub에서 직접 받아 주세요.");
    Verify(Path.GetDirectoryName(p)); return Path.GetDirectoryName(Path.GetDirectoryName(p));
  }
}

// ---- 내 설정: 기본값과 다른 것만 이름별 파일로 ----
class Preset { public string N, W, Path; public int C; }
static class Presets {
  static string Dir(string game) => Path.Combine(game, @"Sympathy\내 설정");
  static bool Is(string l) => Regex.IsMatch(l, "^[^;=]+=");
  public static List<Preset> List(string game) => !Directory.Exists(Dir(game)) ? new List<Preset>() : new DirectoryInfo(Dir(game)).GetFiles("*.txt").OrderByDescending(f => f.LastWriteTime)
    .Select(f => new Preset { N = Path.GetFileNameWithoutExtension(f.Name), W = f.LastWriteTime.ToString("yyyy-MM-dd"), C = Txt.Lines(Txt.Read(f.FullName)).Count(Is), Path = f.FullName }).ToList();
  public static string Save(string game, string name, Ini ini, string[] val) {
    var f = Regex.Replace(name, "[\\\\/:*?\"<>|\\x00-\\x1f]", " ").Trim(' ', '.'); if (f == "") throw new Fail("이름을 먼저 적어 주세요.");
    if (f.Length > 40) f = f.Substring(0, 40).Trim(); if (Regex.IsMatch(f, @"^(CON|PRN|AUX|NUL|COM\d|LPT\d)$", RegexOptions.IgnoreCase)) f += " 설정";
    Directory.CreateDirectory(Dir(game)); var names = ini.S.ToDictionary(s => s.Key, s => s.N);
    Txt.Write(Path.Combine(Dir(game), f + ".txt"), "; 기본값과 다르게 바꾼 설정만 적혀 있습니다. 적히지 않은 설정은 기본값입니다.\n" + string.Concat(ini.Edits(val).Select(e => $"{names[e.Key]} = {e.Value}".TrimEnd() + "\n"))); return f;
  }
  public static string[] Load(string path, Ini ini) {  // 모든 설정의 값. 모르는 이름과 이상한 값은 건너뜀
    var v = ini.S.Select(s => s.V).ToArray();
    foreach (var l in Txt.Lines(Txt.Read(path)).Where(Is)) { var p = l.Split(new[] { '=' }, 2); int i = ini.S.FindIndex(s => s.Key == Ini.Key(p[0])); if (i >= 0) v[i] = ini.S[i].Read(p[1]) ?? v[i]; }
    return v;
  }
}

// ---- 기록 정리: 판마다 record_번호.bin, ledger_번호.txt, missed_번호.bin. 저절로 지우지 않고, 고른 판만 휴지통으로 ----
class Play { public string Id, Who = ""; public int When = -1; public DateTime Last; public long Size; public List<string> Files = new List<string>(); }
static class Records {
  static IEnumerable<FileInfo> Files(string game) => new[] { @"Sympathy\기록", "Sympathy" }.Select(d => Path.Combine(game, d)).Where(Directory.Exists).SelectMany(d => new DirectoryInfo(d).GetFiles());
  public static List<Play> Plays(string game) {
    var by = new Dictionary<string, Play>();
    foreach (var f in Files(game)) {
      var m = Regex.Match(f.Name, @"^(record|ledger|missed)_(\d+)(_new)?\.(bin|txt)$"); if (!m.Success) continue; var id = m.Groups[2].Value;
      if (!by.TryGetValue(id, out var p)) by[id] = p = new Play { Id = id }; p.Files.Add(f.FullName); p.Size += f.Length; if (f.LastWriteTime > p.Last) p.Last = f.LastWriteTime;
      try { if (m.Groups[1].Value == "record" && !m.Groups[3].Success && p.When < 0) p.When = LastTurn(f.FullName); if (m.Groups[1].Value == "ledger" && p.Who == "") p.Who = Ruler(f.FullName); } catch (IOException) { }
    }
    return by.Values.OrderByDescending(p => p.Last).ToList();
  }
  static int LastTurn(string path) {  // 마지막 칸의 머리: 'SYM1', 순(년*36 + 월*3 + 순)
    const int size = 9988; var h = new byte[6];
    using (var f = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete)) { long n = f.Length / size; if (n < 1) return -1; f.Position = (n - 1) * size; if (f.Read(h, 0, 6) != 6 || BitConverter.ToUInt32(h, 0) != 0x314D5953) return -1; }
    return BitConverter.ToUInt16(h, 4);
  }
  static string Ruler(string path) {  // 우리 세력 줄(10번째 칸이 1)에 적힌 군주
    var who = ""; using (var f = new StreamReader(new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete), Encoding.UTF8)) { string l; while ((l = f.ReadLine()) != null) { var c = l.Split(','); if (c.Length >= 18 && c[9] == "1" && (c[6] == "0" || c[6] == "1") && c[15] != "") who = c[15]; } } return who;
  }
  public static List<FileInfo> Logs(string game) => Files(game).Where(f => Regex.IsMatch(f.Name, @"^t\d+_(log|pairs)\.txt$")).ToList();
  [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct FileOp { public IntPtr hwnd; public uint wFunc; public string pFrom, pTo; public ushort fFlags; public bool fAborted; public IntPtr hMap; public string title; }
  [DllImport("shell32.dll", CharSet = CharSet.Unicode)] static extern int SHFileOperationW(ref FileOp op);
  public static void Trash(IEnumerable<string> files) {  // 한꺼번에 휴지통으로. 휴지통에 못 넣을 때만 윈도우가 물어봄(0x4000)
    var l = files.Where(File.Exists).Select(Path.GetFullPath).ToList(); if (l.Count == 0) return; var op = new FileOp { wFunc = 3, pFrom = string.Join("\0", l) + "\0\0", fFlags = 0x40 | 0x10 | 0x4 | 0x4000 };
    if (SHFileOperationW(ref op) != 0 || op.fAborted || l.Any(File.Exists)) throw new Fail("다 지우지 못했습니다. 다른 프로그램이 쓰고 있는 파일이 있는지 보고 다시 눌러 주세요.");
  }
  public static string SizeText(long n) => n >= 1 << 20 ? $"{n / 1048576.0:0.0}MB" : $"{Math.Max(1, n / 1024)}KB";
}

// ---- 제보 ----
static class Report {
  public static List<string> Mods(string game) => !Game.Is(game) ? new List<string>() : new DirectoryInfo(game).GetFiles("*.dll")  // 게임 폴더 맨 위에 있는 다른 모드 파일의 이름
    .Where(f => f.Name != Game.Dll && !Regex.IsMatch(f.Name, @"^steam_api(64)?\.dll$", RegexOptions.IgnoreCase) && !(Game.Loaders.Contains(f.Name, StringComparer.OrdinalIgnoreCase) && Game.IsOurs(f.FullName))).Select(f => Path.GetFileNameWithoutExtension(f.Name)).ToList();
  static string Loaded(string game) {  // 로더가 남긴 기록: 'SAN14_Sympathy.dll: 켜짐'
    var f = Path.Combine(game, Game.LoadLog); if (!File.Exists(f)) return "없음";
    try { using (var r = new StreamReader(new FileStream(f, FileMode.Open, FileAccess.Read, FileShare.ReadWrite))) return string.Join(" / ", Txt.Lines(r.ReadToEnd().Trim())); } catch (IOException) { return "못 읽음"; }
  }
  public static string Text(string text, State st, Ini ini, string[] val, bool mods) {
    var c = ini.S.Select((s, i) => val[i] != s.V ? $"{s.N} = {s.Show(val[i])}" : null).Where(x => x != null).ToList(); var m = mods ? Mods(st.Game) : null;
    return (text.Trim() == "" ? "(여기에 쓰신 글)" : text.Trim()) + $"\n\n---\n모듈팩 {(st.Ver != "" ? $"{st.Ver} ({st.Mod})" : st.Kind == "hand" ? "버전 모름(손으로 넣음)" : "설치 안 됨")}\n켜짐 기록: {Loaded(st.Game)}\n바꾼 설정: {(c.Count > 0 ? string.Join(" / ", c) : "없음")}"
      + (mods ? $"\n깔린 모드 파일 {m.Count}개{(m.Count > 0 ? ": " + string.Join(", ", m) : "")}" : "");
  }
  public static string Url(string repo, string title, string body) => $"https://github.com/{repo}/issues/new?title={Uri.EscapeDataString(title)}" + (body == null ? "" : "&body=" + Uri.EscapeDataString(body));
}
}
