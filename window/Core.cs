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

// ---- 모듈. 새 모듈이 오면 여기에 하나 더한다 ----
class Mod {  // Id: 설정 파일과 폴더의 이름. DLL은 'SAN14_' + Id. 모듈은 자기 DLL 옆에 Id 폴더를 만들어 설정과 기록을 둔다
  public string Id, Name, Saved, Added, Removed, Look = ""; public string[] Front, Heads;  // Front: 늘 보이는 묶음, Heads: 주요 설정 맨 위에 보일 머리글, Look: 폴더에 쌓이는 글의 이름
  public string Dll => "SAN14_" + Id + ".dll"; public string IniName => Id + ".ini";
  public static readonly Mod[] All = {
    new Mod { Id = "Sympathy", Name = "친애 혐오", Front = new[] { "주요 설정", "한 사람의 한도", "인연첩", "비우고 시작한 판" }, Heads = new[] { "어떤 모드인가" },
      Saved = "친애·혐오는 다음 발표부터 바뀝니다.", Added = "게임을 켜고 전략 화면에서 {단축키}을 누르면 결과 창이 열립니다.", Removed = "설정과 기록은 남아 있습니다. 이미 생긴 친애·혐오는 세이브에 그대로 있습니다." },
    new Mod { Id = "GraphicsTune", Name = "그래픽 조절", Front = new[] { "주요 설정", "프레임에 도움", "화면 분위기" }, Heads = new[] { "어떤 모듈인가", "처음에는", "값의 뜻", "견줘 보기", "재 보기" }, Look = "재기 결과",
      Saved = "그래픽은 게임 실행 중이면 바로 바뀝니다.", Added = "처음에는 모두 '게임 원래대로'라 화면이 그대로입니다. 값을 낮추고 [설정 저장]을 누르면 바뀝니다.", Removed = "설정은 남아 있습니다. 화면은 다음에 게임을 켤 때 원래대로 나옵니다." } };
  public static Mod Of(string id) => All.First(m => m.Id == id);
}

// ---- 설정 파일 ----
// 칸, 묶음, 설명은 모두 설정 파일의 글에서 만든다. 창이 따로 아는 이름은 위의 Front와 Heads뿐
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
      else if (r.H.Count > 0) r.H.Last()[1] += "\n" + q.X;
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
  public Dictionary<string, string> Carry(string old, bool hand = false) {  // 옛 설정 파일에서 사용자가 고친 값만. 옛 파일에 적힌 기본값과 견줌(기본값은 판마다 바뀌므로). hand: 손으로 넣은 모듈이면 지금 쓰는 값을 모두 그대로
    var by = S.ToDictionary(s => s.Key); var e = new Dictionary<string, string>();
    foreach (var o in Parse(old).S) if (by.TryGetValue(o.Key, out var s) && s.Read(o.Raw) is string v && v != (!hand && o.R != "" ? s.Read(o.V) : s.V)) e[o.Key] = v;
    return e;
  }
}

// ---- 게임 폴더 ----
class State {
  public string Game = "", Slot, Ver = "", Build = "", Kind = "none";  // none 없음 / on 설치됨 / hand 설치 기록 없이 파일만 있음 / other 켜는 파일 이름을 둘 다 남이 씀
  public bool Ok, Running, Lost, Old; public List<string> Ours = new List<string>(), Vers = new List<string>();  // Old: 1.1까지의 자리(게임 폴더 맨 위)에 있음, Vers: '친애 혐오 0.60'처럼 설치 기록에 적힌 모듈들
  public List<Mod> Has = new List<Mod>(), Want = new List<Mod>();  // 파일이 있는 모듈, 설치 기록에 있는 모듈
  public string Mods => string.Join(" · ", Vers);
}
static class Game {
  public const string Product = "게임성 개선 모듈팩", Exe = "SAN14CE_KO.exe", List = "SAN14_ModulePack.txt", Record = "SAN14_ModulePack_install.txt", LoadLog = "SAN14_ModulePack_log.txt";
  const string Dir = @"steamapps\common\Romance_of_the_Three_Kingdoms_14", OldLoader = "d71dace4b7c87472f6ea8d03b26566a7fce52451e2bc83b681b344c1359fcf42";  // 이름 정보가 없던 옛 로더
  public static readonly string[] Loaders = { "MFReadWrite.dll", "dxva2.dll" }, Names = { "MFReadWrite.dll", "dxva2.dll", "VERSION.dll" };  // Loaders: 새로 넣을 때 고르는 이름. VERSION.dll은 1.2.4까지의 둘째 이름이라, 우리 것이면 치움
  // 모듈, 설정, 기록, 프로그램이 모두 이 폴더 하나에 있다. 켜는 파일(Loaders)만 윈도우가 찾는 게임 폴더 맨 위에 둔다
  public static string Home(string game) => Path.Combine(game, Product);
  static bool There(string p) => File.Exists(p) || Directory.Exists(p);
  public static string At(string game, string name) { string a = Path.Combine(Home(game), name), b = Path.Combine(game, name); return !There(a) && There(b) ? b : a; }  // 1.1까지는 게임 폴더 맨 위에 있었음
  public static string IniPath(string game, Mod m) => Path.Combine(At(game, m.Id), m.IniName);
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
    foreach (var n in Names) { bool has = File.Exists(P(n)), mine = has && IsOurs(P(n)); if (mine) s.Ours.Add(n); if (s.Slot == null && (mine || !has && Loaders.Contains(n))) s.Slot = n; }  // 두 이름을 남이 다 쓰면, 이미 있는 우리 VERSION.dll을 계속 씀
    s.Has = Mod.All.Where(m => File.Exists(At(game, m.Dll))).ToList(); s.Old = Mod.All.Any(m => File.Exists(P(m.Dll))) || File.Exists(P(Record)); var rec = At(game, Record);
    if (File.Exists(rec)) { var r = Txt.Pairs(rec); s.Ver = r.One("버전"); s.Vers = r.All("모듈"); s.Want = Mod.All.Where(m => s.Vers.Any(v => v.StartsWith(m.Name + " "))).ToList(); s.Lost = s.Ver != "" && (s.Want.Any(m => !s.Has.Contains(m)) || s.Ours.Count == 0); }
    s.Kind = s.Ver != "" ? "on" : s.Has.Count > 0 && s.Ours.Count > 0 ? "hand" : s.Slot == null ? "other" : "none"; return s;
  }
}

// ---- 묶음과 설치 ----
class Pack {  // 버전 하나의 소개. Src: 파일이 든 폴더(이미 있을 때), Url: GitHub에서 받을 곳
  public string V = "", Date = "", Mods = "", Src = "", Url = "", Digest = "", Repo = "", Build = ""; public List<string> Notes = new List<string>(), Renamed = new List<string>(), Vers = new List<string>();
  public static Version Ver(string v) => Version.TryParse(v.TrimStart('v'), out var r) ? r : new Version(0, 0);
  public static Pack Open(string src) { var p = Txt.Pairs(Path.Combine(src, "pack.txt")); return new Pack { V = p.One("버전"), Date = p.One("날짜"), Vers = p.All("모듈"), Mods = string.Join(" · ", p.All("모듈")), Repo = p.One("저장소"), Build = p.One("게임"), Notes = p.All("바뀐 내용"), Renamed = p.All("옛 이름"), Src = src }; }
  static Dictionary<string, string> Hashes(string src) { var f = Path.Combine(src, "hash.txt"); return File.Exists(f) ? Txt.Lines(Txt.Read(f)).Where(l => l.Length > 65).ToDictionary(l => l.Substring(65), l => l.Substring(0, 64)) : new Dictionary<string, string>(); }
  public static List<Mod> In(string src) { var h = Hashes(src); return Mod.All.Where(m => h.ContainsKey(m.Dll)).ToList(); }  // 묶음에 든 모듈
  public static void VerifyAll(string src) { var h = Hashes(src); if (h.Count == 0) throw new Fail("묶음에 hash.txt 파일이 없습니다. 압축을 다시 풀어 주세요."); Verify(src, h.Keys); }  // 묶음마다 든 것이 달라서(1.2.4까지는 dxva2.dll이 없음), 그 묶음의 목록에 적힌 것을 모두
  public static void Verify(string src, IEnumerable<string> names) {
    var want = Hashes(src);
    foreach (var n in names) {
      if (!File.Exists(Path.Combine(src, n))) throw new Fail($"묶음에 {n} 파일이 없습니다. 백신이 지웠거나 압축이 다 안 풀렸을 수 있습니다. 압축을 다시 풀어 주세요.");
      if (!want.TryGetValue(n, out var h) || h != Txt.HashFile(Path.Combine(src, n))) throw new Fail($"{n} 파일이 처음 것과 다릅니다. 받은 곳에서 다시 받아 주세요.");
    }
  }
  public void UseNames() { foreach (var r in Renamed) { var p = r.Split(' '); if (p.Length == 2) Ini.Renamed[p[0]] = p[1]; } }  // 옛 설정 이름을 알아보게
  public static List<Pack> Releases(string json, string repo) {  // GitHub Releases 목록. 글의 첫 줄은 모듈 버전, '-' 줄은 바뀐 내용
    var l = new List<Pack>(); string S(Dictionary<string, object> d, string k) => d.TryGetValue(k, out var v) ? v as string ?? "" : "";
    foreach (Dictionary<string, object> r in (object[])new System.Web.Script.Serialization.JavaScriptSerializer { MaxJsonLength = 1 << 24 }.DeserializeObject(json)) {
      if (Equals(r["draft"], true) || Equals(r["prerelease"], true) || !Regex.IsMatch(S(r, "tag_name"), @"^v?\d+(\.\d+)+$")) continue;
      var a = ((object[])r["assets"]).Cast<Dictionary<string, object>>().FirstOrDefault(x => S(x, "name").EndsWith(".zip") && S(x, "browser_download_url").StartsWith($"https://github.com/{repo}/releases/download/", StringComparison.OrdinalIgnoreCase)); if (a == null) continue;
      var t = Txt.Lines(S(r, "body")).Select(x => x.Trim()).Where(x => x != "").ToList();
      l.Add(new Pack { V = S(r, "tag_name").TrimStart('v'), Date = S(r, "published_at").PadRight(10).Substring(0, 10).Trim(), Mods = t.FirstOrDefault(x => !Regex.IsMatch(x, "^[-*#]")) ?? "", Notes = t.Where(x => Regex.IsMatch(x, "^[-*] ")).Select(x => x.Substring(2)).ToList(), Url = S(a, "browser_download_url"), Digest = S(a, "digest") });
    }
    return l;
  }
}
class Undo {  // 하나라도 안 되면 한 일을 거꾸로 되돌린다
  readonly Stack<Action> a = new Stack<Action>(); public void Add(Action x) => a.Push(x);
  public void Put(string path, byte[] b) { var old = File.Exists(path) ? File.ReadAllBytes(path) : null; Add(() => { if (old != null) Txt.Put(path, old); else File.Delete(path); }); Txt.Put(path, b); }
  public void Write(string path, string text) { var old = File.Exists(path) ? File.ReadAllBytes(path) : null; Add(() => { if (old != null) Txt.Put(path, old); else File.Delete(path); }); Txt.Write(path, text); }
  public void Drop(string path) { if (!File.Exists(path)) return; var old = File.ReadAllBytes(path); Add(() => Txt.Put(path, old)); File.SetAttributes(path, FileAttributes.Normal); File.Delete(path); }
  public void Dir(string path) { if (Directory.Exists(path)) return; Directory.CreateDirectory(path); Add(() => { if (!Directory.EnumerateFileSystemEntries(path).Any()) Directory.Delete(path); }); }
  public void Move(string from, string to) {  // 폴더째. 이미 있으면 없는 파일만 옮기고, 겹치는 것은 옛 자리에 그대로 둠
    if (!Directory.Exists(from)) return;
    if (!Directory.Exists(to)) { Directory.Move(from, to); Add(() => Directory.Move(to, from)); return; }
    foreach (var f in Directory.GetFiles(from)) { var t = Path.Combine(to, Path.GetFileName(f)); if (File.Exists(t)) continue; File.Move(f, t); Add(() => { Directory.CreateDirectory(from); File.Move(t, f); }); }
    foreach (var d in Directory.GetDirectories(from)) Move(d, Path.Combine(to, Path.GetFileName(d)));
    if (!Directory.EnumerateFileSystemEntries(from).Any()) { Directory.Delete(from); Add(() => Directory.CreateDirectory(from)); }
  }
  public void Back() { while (a.Count > 0) try { a.Pop()(); } catch (Exception) { } }
}
static class Setup {
  public const string App = Game.Product;  // 프로그램, 그 폴더, 바로가기의 이름. 버전 번호를 안 넣어 바로가기가 끊기지 않게 함
  static readonly string[] Rest = { "LICENSE.txt", "먼저 읽어 주세요.txt" };
  static void CanChange(string game, IEnumerable<string> files) {  // 하나라도 바꾸기 전에, 모두 바꿀 수 있는지
    try { var t = Path.Combine(game, "SAN14_ModulePack_test.tmp"); File.WriteAllText(t, ""); File.Delete(t); } catch (UnauthorizedAccessException) { throw new Fail("게임 폴더에 쓸 권한이 없습니다. 관리자 권한으로 다시 열어 주세요.", true); }
    foreach (var f in files.Where(File.Exists))
      try { File.SetAttributes(f, FileAttributes.Normal); new FileStream(f, FileMode.Open, FileAccess.ReadWrite, FileShare.None).Dispose(); }
      catch (Exception e) when (e is IOException || e is UnauthorizedAccessException) { throw new Fail($"{Path.GetFileName(f)} 파일을 다른 프로그램이 쓰고 있습니다. 게임을 끄고 다시 눌러 주세요."); }
  }
  static IEnumerable<string> Files(string game, State s, IEnumerable<Mod> mods) => s.Ours.Select(n => Path.Combine(game, n)).Concat(mods.SelectMany(m => new[] { Path.Combine(game, m.Dll), Path.Combine(Game.Home(game), m.Dll) }));
  static List<string> Extra(string game) {  // 켤 목록에 우리가 모르는 줄이 있으면(시험판 같은 것) 그대로 둔다
    var f = Game.At(game, Game.List); return !File.Exists(f) ? new List<string>() : Txt.Lines(Txt.Read(f)).Select(l => l.Trim()).Where(l => l != "" && Mod.All.All(m => !l.Equals(m.Dll, StringComparison.OrdinalIgnoreCase))).ToList();
  }
  static string ListText(IEnumerable<Mod> mods, List<string> extra) => string.Concat(mods.Select(m => m.Dll).Concat(extra).Select(l => l + "\n"));
  static string RecordText(string ver, IEnumerable<string> vers) => $"; {App} 설치 기록. 버전을 알아보는 데 쓰니 지우지 마세요.\n버전 = {ver}\n{string.Concat(vers.Select(v => $"모듈 = {v}\n"))}설치한 때 = {DateTime.Now:yyyy-MM-dd HH:mm}\n";
  // edits: 넣을 모듈마다, 기본값과 다르게 둘 설정. 여기 없는 모듈은 지금 것을 그대로 둔다. one: 모듈만 더함. 모듈은 늘 같은 버전이어야 해서 깔린 것과 버전이 같을 때만. loader: 켜는 파일을 가져올 곳(옛 버전으로 되돌릴 때는 지금 묶음의 것)
  public static void Install(string game, string src, IDictionary<Mod, IDictionary<string, string>> edits, bool one = false, string loader = null) {
    var s = Game.Look(game); string P(string n) => Path.Combine(game, n); var home = Game.Home(game); string N(string n) => Path.Combine(home, n); loader = loader ?? src;
    if (!s.Ok) throw new Fail("게임 폴더를 먼저 골라 주세요.");
    if (s.Running) throw new Fail("게임을 끈 뒤에 다시 눌러 주세요.");
    if (s.Slot == null) throw new Fail("다른 모드가 MFReadWrite.dll과 dxva2.dll을 모두 쓰고 있어 설치를 멈췄습니다. 아무것도 바꾸지 않았습니다.");
    Pack.Verify(src, edits.Keys.SelectMany(m => new[] { m.Dll, m.IniName })); Pack.Verify(loader, Game.Names); var p = Pack.Open(src); p.UseNames(); if (one && s.Ver != "" && s.Ver != p.V) throw new Fail("깔린 것과 버전이 달라 하나만 더할 수 없습니다. 아무것도 바꾸지 않았습니다."); CanChange(game, Files(game, s, Mod.All));
    var all = Mod.All.Where(m => edits.ContainsKey(m) || s.Has.Contains(m)).ToList(); var extra = Extra(game); var u = new Undo(); var spare = new Dictionary<string, string>();
    string Ver(Mod m) => (edits.ContainsKey(m) ? p.Vers : s.Vers).FirstOrDefault(v => v.StartsWith(m.Name + " ")) ?? m.Name + " (버전 모름)";
    void Check(string path, byte[] b) { u.Put(path, b); string now = ""; try { now = Txt.HashFile(path); } catch (Exception) { } if (now != Txt.Hash(b)) throw new Fail($"{Path.GetFileName(path)} 파일을 넣자마자 사라지거나 바뀌었습니다. 백신이 막은 것 같습니다. 백신 기록을 봐 주세요."); }
    try {
      u.Dir(home);
      foreach (var m in Mod.All) try { u.Move(P(m.Id), N(m.Id)); } catch (Exception e) when (e is IOException || e is UnauthorizedAccessException) { throw new Fail($"{m.Name}의 설정 폴더({m.Id})를 옮기지 못했습니다. 그 폴더를 열어 둔 창이나 메모장을 닫고 다시 눌러 주세요. 아무것도 바꾸지 않았습니다."); }
      if (File.Exists(P("SAN14_Sympathy_out.txt")) && !File.Exists(N("SAN14_Sympathy_out.txt"))) { u.Put(N("SAN14_Sympathy_out.txt"), File.ReadAllBytes(P("SAN14_Sympathy_out.txt"))); u.Drop(P("SAN14_Sympathy_out.txt")); }  // 기록을 다른 곳에 두게 적어 둔 파일. 모듈이 자기 옆에서 찾음
      foreach (var m in all) { if (edits.ContainsKey(m)) Check(N(m.Dll), File.ReadAllBytes(Path.Combine(src, m.Dll))); else if (!File.Exists(N(m.Dll))) Check(N(m.Dll), File.ReadAllBytes(P(m.Dll))); }
      foreach (var m in Mod.All) u.Drop(P(m.Dll));
      Check(P(s.Slot), File.ReadAllBytes(Path.Combine(loader, s.Slot))); foreach (var n in s.Ours.Where(n => n != s.Slot)) u.Drop(P(n));
      foreach (var e in edits) {
        var m = e.Key; var ini = Path.Combine(N(m.Id), m.IniName); var fresh = Txt.Read(Path.Combine(src, m.IniName)); var tpl = Ini.Parse(fresh).S.ToDictionary(o => o.Key); var ed = e.Value.GroupBy(x => Ini.Key(x.Key)).ToDictionary(g => g.Key, g => g.First().Value);
        var text = Ini.Set(fresh, ed.Where(x => tpl.ContainsKey(x.Key) && tpl[x.Key].Read(x.Value) != null).ToDictionary(x => x.Key, x => x.Value), out _); var was = File.Exists(ini) ? Txt.Read(ini) : null; u.Dir(N(m.Id)); u.Write(ini, text);
        if (was != null && Regex.Replace(was, @"\s", "") != Regex.Replace(text, @"\s", "")) spare[Path.Combine(N(m.Id), m.Id + "_설치전.ini")] = was;
      }
      u.Write(N(Game.List), ListText(all, extra)); u.Write(N(Game.Record), RecordText(p.V, all.Select(Ver)));
      foreach (var n in new[] { Game.List, Game.Record, Game.LoadLog }) u.Drop(P(n));
    } catch (Exception) { u.Back(); throw; }
    foreach (var f in spare) try { Txt.Write(f.Key, f.Value); } catch (Exception) { }  // 여벌
  }
  public static void Remove(string game, Mod m) {  // 그 모듈의 파일만. 설정과 기록, 이 프로그램은 남김. 남은 모듈이 없으면 켜는 파일도 뺌
    var s = Game.Look(game); if (s.Running) throw new Fail("게임을 끈 뒤에 다시 눌러 주세요."); CanChange(game, Files(game, s, new[] { m }));
    var left = s.Has.Where(x => x != m).ToList(); var extra = Extra(game); string list = Game.At(game, Game.List), rec = Game.At(game, Game.Record); void Del(string n) { foreach (var d in new[] { game, Game.Home(game) }) if (File.Exists(Path.Combine(d, n))) File.Delete(Path.Combine(d, n)); }
    Del(m.Dll); if (left.Count > 0) { if (File.Exists(rec)) Txt.Write(rec, RecordText(s.Ver, s.Vers.Where(v => !v.StartsWith(m.Name + " ")))); } else Del(Game.Record);
    if (left.Count + extra.Count > 0) { Directory.CreateDirectory(Path.GetDirectoryName(list)); Txt.Write(list, ListText(left, extra)); return; }
    foreach (var n in s.Ours) File.Delete(Path.Combine(game, n)); Del(Game.List); Del(Game.LoadLog);
  }
  public static bool IsHome(string game, string root) => string.Equals(Path.GetFullPath(root).TrimEnd('\\'), Path.GetFullPath(Game.Home(game)).TrimEnd('\\'), StringComparison.OrdinalIgnoreCase);
  public static string Installed(string game, string root) {  // 어디서 열든 게임 폴더의 설치본이 뜨게 그 자리를 돌려줌. 받은 것이 더 새것이거나 설치본에서 연 것이면 null
    if (!Game.Is(game) || IsHome(game, root)) return null; var home = Game.Home(game); var exe = Path.Combine(home, App + ".exe");
    try { return File.Exists(exe) && Pack.Ver(Pack.Open(Path.Combine(home, "files")).V) >= Pack.Ver(Pack.Open(Path.Combine(root, "files")).V) ? exe : null; } catch (Exception) { return null; }
  }
  // 프로그램을 게임 폴더의 정해진 자리에 둔다. 그 자리의 것이 더 새것이면 안 건드림. 새로 만들었으면 true
  public static bool Settle(string game, string root) {
    var home = Game.Home(game); var files = Path.Combine(home, "files"); var exe = Path.Combine(home, App + ".exe"); bool first = !File.Exists(exe);
    if (string.Equals(Path.GetFullPath(root).TrimEnd('\\'), Path.GetFullPath(home).TrimEnd('\\'), StringComparison.OrdinalIgnoreCase)) return false;
    if (!first && File.Exists(Path.Combine(files, "pack.txt")) && Pack.Ver(Pack.Open(files).V) > Pack.Ver(Pack.Open(Path.Combine(root, "files")).V)) return false;
    if (!File.Exists(Path.Combine(root, App + ".exe"))) return false;  // 남겨 둔 이전 버전에는 프로그램이 없음
    if (!first) Keep(home, Pack.Open(Path.Combine(root, "files")).V); Directory.CreateDirectory(files);
    foreach (var f in Directory.GetFiles(files)) if (Path.GetFileName(f) != "window.txt") File.Delete(f);
    foreach (var d in new[] { "files", "설명" }) if (Directory.Exists(Path.Combine(root, d))) CopyDir(Path.Combine(root, d), Path.Combine(home, d));
    foreach (var n in Rest) if (File.Exists(Path.Combine(root, n))) Txt.Put(Path.Combine(home, n), File.ReadAllBytes(Path.Combine(root, n)));
    var b = File.ReadAllBytes(Path.Combine(root, App + ".exe"));
    if (!first && Txt.Hash(b) != Txt.HashFile(exe)) { Sweep(home); File.Move(exe, exe + "." + DateTime.Now.Ticks + ".old"); }  // 켜져 있는 프로그램은 지울 수는 없어도 이름은 바꿀 수 있음
    if (!File.Exists(exe)) File.WriteAllBytes(exe, b); return first;
  }
  // 새 버전으로 바꾸기 전에 쓰던 묶음을 남겨 둠. GitHub에 없는 버전으로도, 인터넷 없이도 되돌릴 수 있게. 최근 것 3개만. 못 남겨도 업데이트는 그대로 함
  const string Old = "이전 버전";
  static IEnumerable<string> Olds(string home) { var d = Path.Combine(home, Old); return !Directory.Exists(d) ? new string[0] : Directory.GetDirectories(d).Where(x => Regex.IsMatch(Path.GetFileName(x), @"^\d+(\.\d+)+$")).OrderByDescending(x => Pack.Ver(Path.GetFileName(x))); }
  static void Keep(string home, string next) {
    try {
      var files = Path.Combine(home, "files"); var v = Pack.Open(files).V; if (v == next || !Regex.IsMatch(v, @"^\d+(\.\d+)+$")) return;
      CopyDir(files, Path.Combine(home, Old, v, "files")); foreach (var d in Olds(home).Skip(3).ToList()) Directory.Delete(d, true);
    } catch (Exception) { }
  }
  public static List<Pack> Past(string game, string now) {  // 남겨 둔 것 가운데 온전한 것만
    var l = new List<Pack>(); if (string.IsNullOrEmpty(game)) return l;
    try { foreach (var d in Olds(Game.Home(game))) try { var src = Path.Combine(d, "files"); var p = Pack.Open(src); if (p.V != Path.GetFileName(d) || Pack.Ver(p.V) >= Pack.Ver(now)) continue; var m = Pack.In(src); if (m.Count == 0) continue; Pack.Verify(src, m.SelectMany(x => new[] { x.Dll, x.IniName })); l.Add(p); } catch (Exception) { } } catch (Exception) { }
    return l;
  }
  public static bool IsInstalled(string root) => Path.GetDirectoryName(root) is string game && Game.Is(game) && IsHome(game, root);
  // 받은 폴더에 남은 1.0과 1.1의 프로그램을 설치본과 같은 것으로 바꿈(1.2.1부터는 그대로 두어도 설치본을 엶). 그 폴더로 만들어 둔 바로가기로 열어도 설치본이 뜨게.
  // 우리 프로그램이 든 폴더이고 더 옛 버전일 때만, 우리 파일만 덮어씀. 다른 게임의 설치본은 안 건드림. false면 아직 못 바꿈(켜져 있음)
  public static bool Renew(string dir, string root) {
    try {
      dir = Path.GetFullPath(dir).TrimEnd('\\'); var exe = Path.Combine(dir, App + ".exe"); var files = Path.Combine(dir, "files");
      if (!IsInstalled(root) || IsInstalled(dir) || !File.Exists(exe) || !File.Exists(Path.Combine(files, "pack.txt")) || FileVersionInfo.GetVersionInfo(exe).ProductName != App) return true;
      var v = Pack.Open(files).V; if (v == "" || Pack.Ver(v) >= new Version(1, 2, 1) || Pack.Ver(v) >= Pack.Ver(Pack.Open(Path.Combine(root, "files")).V)) return true;
      Txt.Put(exe, File.ReadAllBytes(Path.Combine(root, App + ".exe")));  // 이것부터. 켜져 있어 못 바꾸면 아무것도 안 바뀜
      foreach (var d in new[] { "설명", "files" }) if (Directory.Exists(Path.Combine(root, d))) CopyDir(Path.Combine(root, d), Path.Combine(dir, d));
      foreach (var n in Rest) if (File.Exists(Path.Combine(root, n))) Txt.Put(Path.Combine(dir, n), File.ReadAllBytes(Path.Combine(root, n)));
      Sweep(dir); return true;
    } catch (Exception) { return false; }
  }
  static void CopyDir(string a, string b) { Directory.CreateDirectory(b); foreach (var f in Directory.GetFiles(a)) if (Path.GetFileName(f) != "window.txt") Txt.Put(Path.Combine(b, Path.GetFileName(f)), File.ReadAllBytes(f)); foreach (var d in Directory.GetDirectories(a)) CopyDir(d, Path.Combine(b, Path.GetFileName(d))); }
  public static void Sweep(string home) {  // 업데이트하고 남은 것: 옛 프로그램, 모듈이 하나일 때의 설명서(지금은 모듈마다 따로)
    try { foreach (var f in Directory.GetFiles(home, App + ".exe.*.old")) File.Delete(f); if (File.Exists(Path.Combine(home, @"설명\친애 혐오 설명서.html"))) File.Delete(Path.Combine(home, @"설명\설명서.html")); } catch (Exception) { }
  }
  public static string Unzip(string zip, string dir, string digest) {  // 받은 ZIP을 확인하고 풀어, 프로그램이 든 폴더를 돌려줌
    if (digest.StartsWith("sha256:") && Txt.HashFile(zip) != digest.Substring(7)) throw new Fail("받은 파일이 온전하지 않습니다. 잠시 뒤 다시 눌러 주세요.");
    ZipFile.ExtractToDirectory(zip, dir, Encoding.UTF8);
    var p = Directory.GetFiles(dir, "pack.txt", SearchOption.AllDirectories).FirstOrDefault(); if (p == null) throw new Fail("받은 묶음의 모양이 다릅니다. GitHub에서 직접 받아 주세요.");
    var src = Path.GetDirectoryName(p); Pack.VerifyAll(src); return Path.GetDirectoryName(Path.GetDirectoryName(p));
  }
}

// ---- 내 설정: 기본값과 다른 것만 이름별 파일로 ----
class Preset { public string N, W, Path; public int C; }
static class Presets {
  static string Dir(string game, Mod m) => Path.Combine(Game.At(game, m.Id), "내 설정");
  static bool Is(string l) => Regex.IsMatch(l, "^[^;=]+=");
  public static List<Preset> List(string game, Mod m) => !Directory.Exists(Dir(game, m)) ? new List<Preset>() : new DirectoryInfo(Dir(game, m)).GetFiles("*.txt").OrderByDescending(f => f.LastWriteTime)
    .Select(f => new Preset { N = Path.GetFileNameWithoutExtension(f.Name), W = f.LastWriteTime.ToString("yyyy-MM-dd"), C = Txt.Lines(Txt.Read(f.FullName)).Count(Is), Path = f.FullName }).ToList();
  public static string Save(string game, Mod m, string name, Ini ini, string[] val) {
    var f = Regex.Replace(name, "[\\\\/:*?\"<>|\\x00-\\x1f]", " ").Trim(' ', '.'); if (f == "") throw new Fail("이름을 먼저 적어 주세요.");
    if (f.Length > 40) f = f.Substring(0, 40).Trim(); if (Regex.IsMatch(f, @"^(CON|PRN|AUX|NUL|COM\d|LPT\d)$", RegexOptions.IgnoreCase)) f += " 설정";
    Directory.CreateDirectory(Dir(game, m)); var names = ini.S.ToDictionary(s => s.Key, s => s.N);
    Txt.Write(Path.Combine(Dir(game, m), f + ".txt"), "; 기본값과 다르게 바꾼 설정만 적혀 있습니다. 적히지 않은 설정은 기본값입니다.\n" + string.Concat(ini.Edits(val).Select(e => $"{names[e.Key]} = {e.Value}".TrimEnd() + "\n"))); return f;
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
  static IEnumerable<FileInfo> Files(string game) => new[] { @"\기록", "" }.Select(d => Game.At(game, "Sympathy") + d).Where(Directory.Exists).SelectMany(d => new DirectoryInfo(d).GetFiles());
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
    .Where(f => Mod.All.All(m => f.Name != m.Dll) && !Regex.IsMatch(f.Name, @"^steam_api(64)?\.dll$", RegexOptions.IgnoreCase) && !(Game.Names.Contains(f.Name, StringComparer.OrdinalIgnoreCase) && Game.IsOurs(f.FullName))).Select(f => Path.GetFileNameWithoutExtension(f.Name)).ToList();
  static string Loaded(string game) {  // 로더가 남긴 기록: 'SAN14_Sympathy.dll: 켜짐'
    var f = Game.At(game, Game.LoadLog); if (!File.Exists(f)) return "없음";
    try { using (var r = new StreamReader(new FileStream(f, FileMode.Open, FileAccess.Read, FileShare.ReadWrite))) return string.Join(" / ", Txt.Lines(r.ReadToEnd().Trim())); } catch (IOException) { return "못 읽음"; }
  }
  public static string Text(string text, State st, IEnumerable<(Mod M, Ini I, string[] V)> on, bool mods) {  // on: 설치된 모듈과 지금 창의 값
    var m = mods ? Mods(st.Game) : null; string Set(Ini ini, string[] val) => string.Join(" / ", ini.S.Select((s, i) => val[i] != s.V ? $"{s.N} = {s.Show(val[i])}" : null).Where(x => x != null).DefaultIfEmpty("없음"));
    return (text.Trim() == "" ? "(여기에 쓰신 글)" : text.Trim()) + $"\n\n---\n모듈팩 {(st.Ver != "" ? $"{st.Ver} ({st.Mods})" : st.Kind == "hand" ? "버전 모름(손으로 넣음)" : "설치 안 됨")}\n켜짐 기록: {Loaded(st.Game)}" + string.Concat(on.Select(o => $"\n바꾼 설정({o.M.Name}): {Set(o.I, o.V)}"))
      + (mods ? $"\n깔린 모드 파일 {m.Count}개{(m.Count > 0 ? ": " + string.Join(", ", m) : "")}" : "");
  }
  public static string Url(string repo, string title, string body) => $"https://github.com/{repo}/issues/new?title={Uri.EscapeDataString(title)}" + (body == null ? "" : "&body=" + Uri.EscapeDataString(body));
}
}
