// 게임성 개선 모듈팩: 창. 색과 단추 모양은 style.xaml, 하는 일은 Core.cs
using System; using System.Collections.Generic; using System.Diagnostics; using System.IO; using System.Linq; using System.Net.Http; using System.Text; using System.Text.RegularExpressions; using System.Threading; using System.Threading.Tasks;
using System.Windows; using System.Windows.Automation; using System.Windows.Controls; using System.Windows.Controls.Primitives; using System.Windows.Documents; using System.Windows.Input; using System.Windows.Markup; using System.Windows.Media; using System.Windows.Media.Effects; using System.Windows.Media.Imaging; using System.Windows.Shell; using System.Windows.Threading;
namespace ModulePack {
class Sheet { public Mod M; public Ini Ini; public string[] Val, Saved; public DateTime Time; public bool Deep; }  // 모듈 하나의 설정과 지금 창의 값
class Win : Window {
  readonly string root, src; readonly Pack pack; string game; State st; List<Pack> rel = new List<Pack>(), past = new List<Pack>();
  string page = "0", msg = "", info = "", err = "", kind = "버그", about = "", title = "", body = "", keep = "", back = ""; bool admin, pop, fold, busy, mods = true, see, relBad, ask, quit; List<Play> recs = new List<Play>(); Grid veil;
  readonly List<Sheet> sheets = Mod.All.Select(m => new Sheet { M = m }).ToList(); Sheet cur;  // cur: 왼쪽에서 펴 둔 모듈. 아래의 ini, val은 늘 그 모듈의 것
  Ini ini => cur.Ini; string[] val { get => cur.Val; set => cur.Val = value; } string[] saved => cur.Saved; bool On(Sheet s) => st.Kind == "on" && st.Has.Contains(s.M);
  readonly HashSet<string> more = new HashSet<string>(), pick = new HashSet<string>(); readonly Dictionary<int, Action> rows = new Dictionary<int, Action>();
  readonly Grid head = new Grid(), main = new Grid(), frame = new Grid(); readonly DockPanel side = new DockPanel(); Border noteBox, footBox; ScrollViewer list; string drawn = "";

  // ---- 자주 쓰는 조각 ----
  Brush C(string k) => (Brush)FindResource(k);
  TextBlock T(string s, double size = 13.5, string color = "mu", bool bold = false) => new TextBlock { Text = Keep(s), FontSize = size, Foreground = C(color), FontWeight = bold ? FontWeights.Bold : FontWeights.Normal, TextWrapping = TextWrapping.Wrap };
  static string Keep(string s) => Regex.Replace(s, "(?<=[가-힣])(?=[가-힣])", "\u2060");  // 한글 낱말 중간에서 줄이 안 바뀌게
  ButtonBase B(string id, object text, string style, Action click, bool on = true, string tip = null) { var b = new Button { Content = text, Style = (Style)FindResource(style), IsEnabled = on, ToolTip = tip }; AutomationProperties.SetAutomationId(b, id); if (text is string s) AutomationProperties.SetName(b, s); b.Click += (o, e) => { e.Handled = true; Do(click); }; return b; }
  static T_ At<T_>(T_ e, double l = 0, double t = 0, double r = 0, double b = 0) where T_ : FrameworkElement { e.Margin = new Thickness(l, t, r, b); return e; }
  static StackPanel V(params UIElement[] c) { var p = new StackPanel(); foreach (var x in c) if (x != null) p.Children.Add(x); return p; }
  static StackPanel H(params UIElement[] c) { var p = V(c); p.Orientation = Orientation.Horizontal; return p; }
  static WrapPanel W(params UIElement[] c) { var p = new WrapPanel(); foreach (var x in c) if (x != null) p.Children.Add(x); return p; }
  static Grid Two(UIElement left, UIElement right, double gap = 14) { var g = new Grid(); g.ColumnDefinitions.Add(new ColumnDefinition()); g.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); g.Children.Add(left); if (right != null) { Grid.SetColumn(right, 1); if (right is FrameworkElement f) { f.Margin = new Thickness(gap, 0, 0, 0); f.VerticalAlignment = VerticalAlignment.Center; } g.Children.Add(right); } return g; }
  Border Ruled(UIElement c, double pad = 8) => new Border { Child = c, Padding = new Thickness(0, pad, 0, pad), BorderBrush = C("line"), BorderThickness = new Thickness(0, 0, 0, 1) };
  Border Box(UIElement c, string edge = "gold", string back = null) => new Border { Child = c, Padding = new Thickness(12, 7, 12, 8), BorderBrush = C(edge), BorderThickness = new Thickness(1), Background = back == null ? null : C(back) };
  ScrollViewer Scroll(UIElement c) => new ScrollViewer { Content = c, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Focusable = false, Padding = new Thickness(16, 2, 14, 10) };
  Grid Input(string id, string text, string hint, Action<string> set, double width = double.NaN) {
    var t = new TextBox { Text = text, Width = width }; AutomationProperties.SetAutomationId(t, id); var h = T(hint); h.IsHitTestVisible = false; h.Margin = new Thickness(9, 0, 4, 0); h.VerticalAlignment = VerticalAlignment.Center; h.TextWrapping = TextWrapping.NoWrap;
    AutomationProperties.SetName(t, hint); void See() => h.Visibility = t.Text == "" ? Visibility.Visible : Visibility.Hidden; See(); t.TextChanged += (o, e) => { See(); set(t.Text); }; var g = new Grid(); g.Children.Add(t); g.Children.Add(h); return g;
  }
  // 설명 글: '켬:' '예:' 같은 앞말은 짝색으로, '3번에' 같은 말은 그 묶음으로 가는 링크로
  TextBlock Rich(string x, double size = 13.5, string color = "mu", bool label = true) {
    var t = T("", size, color); Match m;
    if (label && (m = Regex.Match(x, "^(\\d\\) )?([^:.,'\"()]{1,16}):(?: |$)")).Success) { t.Inlines.Add(new Run(m.Groups[1].Value)); t.Inlines.Add(new Run(m.Groups[2].Value + "  ") { Foreground = C("gold"), FontWeight = FontWeights.Bold }); x = x.Substring(m.Length); }
    int at = 0;
    foreach (Match k in Regex.Matches(x, @"(?<![\d~.])([1-9])번(?=의|에|이)")) { int g = int.Parse(k.Groups[1].Value) - 1; if (g >= ini.G.Count) continue; t.Inlines.Add(new Run(Keep(x.Substring(at, k.Index - at)))); at = k.Index + k.Length; var n = Ini.Name(ini.G[g]);
      if (g.ToString() == page) t.Inlines.Add(new Run(n)); else { var h = new Hyperlink(new Run(n)) { Foreground = C("gold") }; h.Click += (o, e) => Do(() => Go(g.ToString())); t.Inlines.Add(h); } }
    t.Inlines.Add(new Run(Keep(x.Substring(at)))); return t;
  }
  StackPanel Lines(IEnumerable<Line> a) => V(a.Select(l => At(Rich(l.X, 13.5, "tx"), Math.Max(0, l.D - 1) * 14, 1, 0, 1)).ToArray());
  static bool Tail(string v) => v.Last() >= '가' && v.Last() <= '힣' ? (v.Last() - '가') % 28 > 0 : !"2459".Contains(v.Last()); static string Ro(string v) => v + ("036".Contains(v.Last()) ? "으로" : "로"); static string Eul(string v) => v + (Tail(v) ? "을" : "를"); static string Eun(string v) => v + (Tail(v) ? "은" : "는");

  // ---- 켜기 ----
  public Win(string game, string root) {
    this.root = root; src = Path.Combine(root, "files"); using (var s = typeof(Win).Assembly.GetManifestResourceStream("style.xaml")) Resources = (ResourceDictionary)XamlReader.Load(s);
    pack = Pack.Open(src); pack.UseNames(); this.game = game;
    Title = Setup.App; FontFamily = new FontFamily("Malgun Gothic"); FontSize = 14.5; Background = C("bg"); Foreground = C("tx"); UseLayoutRounding = true; TextOptions.SetTextFormattingMode(this, TextFormattingMode.Display); ToolTipService.SetInitialShowDelay(this, 500);
    var a = SystemParameters.WorkArea; var size = new Dictionary<string, List<string>>(); try { size = Txt.Pairs(Path.Combine(src, "window.txt")); } catch (IOException) { }
    double Size(string k, double d, double lo, double hi) => Math.Min(hi, Math.Max(lo, double.TryParse(size.One(k), out var v) ? v : d));
    MinWidth = 760; MinHeight = 460; Width = Size("너비", 880, MinWidth, a.Width); Height = Size("높이", 600, MinHeight, a.Height); WindowStartupLocation = WindowStartupLocation.Manual; Left = a.Left + (a.Width - Width) / 2; Top = a.Top + (a.Height - Height) * .38;  // 가운데보다 약간 위
    WindowChrome.SetWindowChrome(this, new WindowChrome { CaptionHeight = 142, ResizeBorderThickness = new Thickness(6), GlassFrameThickness = new Thickness(0, 0, 0, 1), CornerRadius = new CornerRadius(0), UseAeroCaptionButtons = false });
    frame.RowDefinitions.Add(new RowDefinition { Height = new GridLength(142) }); frame.RowDefinitions.Add(new RowDefinition()); var low = new Grid(); low.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(230) }); low.ColumnDefinitions.Add(new ColumnDefinition());
    side.Background = C("ink"); main.Background = C("bg"); Grid.SetColumn(main, 1); low.Children.Add(side); low.Children.Add(main); Grid.SetRow(low, 1); frame.Children.Add(head); frame.Children.Add(low); Content = frame;
    StateChanged += (o, e) => { frame.Margin = new Thickness(WindowState == WindowState.Maximized ? 7 : 0); DrawHead(); };
    Load(); Draw();
    var t = new DispatcherTimer { Interval = TimeSpan.FromSeconds(2) }; t.Tick += (o, e) => { if (!busy && Hop) { if (Program.CloseOlder(root)) Activate(); Program.Renew(root); } if (st.Ok && !busy && Game.IsRunning(st.Game) != st.Running) { st = Game.Look(st.Game); DrawHead(); DrawNote(); DrawFoot(); if (!char.IsDigit(page[0]) && page != "rep") Draw(); } }; t.Start();
    Activated += (o, e) => { if (!busy && Dirty() == 0 && sheets.Any(s => On(s) && IniTime(s) != s.Time)) { Load(); Draw(); } };  // 메모장으로 고치고 돌아왔을 때
    double w0 = Width, h0 = Height;
    Closing += (o, e) => { if (!quit && !busy && Dirty() > 0) { e.Cancel = true; ask = true; DrawAsk(); return; } if (WindowState == WindowState.Normal && (Math.Abs(Width - w0) > 3 || Math.Abs(Height - h0) > 3)) try { Txt.Write(Path.Combine(src, "window.txt"), $"너비 = {Math.Round(Width)}\n높이 = {Math.Round(Height)}\n"); } catch (Exception) { } };
    Loaded += (o, e) => { Setup.Sweep(root); if (pack.Repo != "" && Program.Test == "") Check(); };
  }
  internal static bool Hop = true;  // 창 시험은 한 창에서 이어 하려고 끔
  bool Home => st.Ok && Setup.IsHome(st.Game, root);  // 게임 폴더의 설치본에서 연 창인가
  bool Ahead => st.Kind == "on" && !Home && Gap(pack) > 0;  // 받은 것이 설치본보다 새것인가
  bool ToHome(string was, string add = "") { var exe = Path.Combine(Game.Home(st.Game), Setup.App + ".exe"); if (!File.Exists(exe)) return false; Process.Start(new ProcessStartInfo(exe, $"--after {Process.GetCurrentProcess().Id} --done \"{was}\" --add \"{add}\"") { UseShellExecute = false }); quit = true; Close(); return true; }  // 이 창을 닫고 설치본의 창으로
  DateTime IniTime(Sheet s) { try { return File.GetLastWriteTimeUtc(Game.IniPath(st.Game, s.M)); } catch (Exception) { return default(DateTime); } }
  void Load(bool keep = false) {  // keep: 창에서 고쳐 둔 값을 그대로 들고 감(설치, 제거, 되돌리기 뒤)
    st = Game.Look(game); past = st.Ok ? Setup.Past(st.Game, pack.V) : new List<Pack>(); foreach (var s in sheets) { var e = keep && s.Ini != null ? s.Ini.Edits(s.Val) : null; Read(s); if (e != null) for (int i = 0; i < s.Val.Length; i++) s.Val[i] = e.TryGetValue(s.Ini.S[i].Key, out var v) ? s.Ini.S[i].Read(v) ?? s.Ini.S[i].V : s.Ini.S[i].V; }
    if (cur == null) cur = sheets.FirstOrDefault(On) ?? sheets[0]; if (char.IsDigit(page[0]) && int.Parse(page) >= ini.G.Count) page = "0";
  }
  void Read(Sheet s) {  // 설치돼 있으면 게임의 설정 파일을 그대로, 아니면 이 묶음의 설정 파일에 전에 고쳐 둔 값을 얹음
    var f = Game.IniPath(st.Game, s.M); var has = st.Ok && File.Exists(f); var tpl = Txt.Read(Path.Combine(src, s.M.IniName)); s.Time = IniTime(s); s.Ini = null;
    bool hand = st.Has.Contains(s.M) && !st.Want.Contains(s.M);  // 창 없이 손으로 넣은 모듈: 기본값이 다른 옛 판일 수 있어 지금 값을 이 묶음의 설정 파일에 얹음
    if (On(s) && has && !hand) { s.Ini = Ini.Parse(Txt.Read(f)); if (s.Ini.S.Count == 0) s.Ini = null; }
    if (s.Ini == null) { s.Ini = Ini.Parse(tpl); if (has) { var e = s.Ini.Carry(Txt.Read(f), hand); foreach (var o in s.Ini.S) if (e.TryGetValue(o.Key, out var v)) o.Val = v; } }
    s.Val = s.Ini.S.Select(o => o.Val).ToArray(); s.Saved = (string[])s.Val.Clone();
  }
  void Do(Action a) {
    err = ""; admin = false;
    try { a(); } catch (Exception e) { Oops(e); Draw(); }
  }
  void Oops(Exception e) { info = ""; err = e is Fail ? e.Message : e is UnauthorizedAccessException ? "파일을 쓸 권한이 없습니다. 관리자 권한으로 다시 열어 주세요." : "하던 일을 마치지 못했습니다. " + e.Message; admin = e is UnauthorizedAccessException || e is Fail f && f.Admin; }
  void Go(string p) { page = p != page || char.IsDigit(p[0]) ? p : "0"; if (char.IsDigit(page[0])) { fold = false; if (!IsFront(int.Parse(page))) cur.Deep = true; } msg = info = back = ""; pick.Clear(); pop = false; Draw(); }
  void Pick(Sheet s) { if (s == cur) fold = !fold; else { cur = s; fold = pop = false; page = "0"; msg = info = back = ""; } Draw(); }  // 모듈은 하나만 펴짐
  bool IsFront(int i) => i == 0 || cur.M.Front.Contains(Ini.Name(ini.G[i]));
  int Dirty(Sheet s) => On(s) ? s.Val.Where((v, i) => v != s.Saved[i]).Count() : 0; int Dirty() => sheets.Sum(Dirty);
  int Changed(string g = null) => ini.S.Where((s, i) => (g == null || s.G == g) && val[i] != s.V).Count(); static int Changed(Sheet s) => s.Ini.Edits(s.Val).Count;

  // ---- 그리기 ----
  void Draw() {
    var f = Keyboard.FocusedElement as DependencyObject; var id = f == null ? "" : AutomationProperties.GetAutomationId(f); double y = list != null && drawn == cur.M.Id + page ? list.VerticalOffset : 0; var here = cur.M.Id + page; bool same = drawn == here; drawn = here;
    DrawHead(); DrawSide(); DrawMain(); if (list != null && same) list.ScrollToVerticalOffset(y);
    if (id != "") Dispatcher.BeginInvoke(DispatcherPriority.Loaded, new Action(() => { if (Find(this, id) is UIElement e && e.Focusable) e.Focus(); }));
  }
  public static DependencyObject Find(DependencyObject p, string id) { for (int i = 0; i < VisualTreeHelper.GetChildrenCount(p); i++) { var c = VisualTreeHelper.GetChild(p, i); if (AutomationProperties.GetAutomationId(c) == id) return c; var r = Find(c, id); if (r != null) return r; } return null; }
  void DrawHead() {
    head.Children.Clear(); head.Background = C("band"); var pic = Path.Combine(src, "top.jpg");
    if (File.Exists(pic)) try { var b = new BitmapImage(); b.BeginInit(); b.CacheOption = BitmapCacheOption.OnLoad; b.UriSource = new Uri(pic); b.EndInit(); head.Background = new ImageBrush(b) { Stretch = Stretch.UniformToFill }; } catch (Exception) { }  // 그림이 없거나 깨져도 창은 뜸
    var shade = new LinearGradientBrush { StartPoint = new Point(0, 0), EndPoint = new Point(1, 0) }; foreach (var s in new[] { new[] { 0, .62 }, new[] { .28, .52 }, new[] { .42, .04 }, new[] { .54, .04 }, new[] { .68, .52 }, new[] { 1, .62 } }) shade.GradientStops.Add(new GradientStop(Color.FromArgb((byte)(s[1] * 255), 4, 20, 30), s[0]));
    head.Children.Add(new Border { Background = shade }); bool max = WindowState == WindowState.Maximized;
    head.Children.Add(At(new TextBlock { Text = Setup.App + (Home ? "  ·  설치본 (게임 폴더)" : st.Ok ? "  ·  받은 폴더에서 연 것" : ""), FontSize = 13.5, Foreground = C("tx"), VerticalAlignment = VerticalAlignment.Top }, 12, 6));
    ButtonBase Cap(string id, string g, string n, Action a) { var b = B(id, g, "cap", a); AutomationProperties.SetName(b, n); return b; }
    var caps = H(Cap("min", "\uE921", "최소화", () => WindowState = WindowState.Minimized), Cap("max", max ? "\uE923" : "\uE922", max ? "이전 크기로" : "최대화", () => WindowState = max ? WindowState.Normal : WindowState.Maximized), Cap("close", "\uE8BB", "닫기", Close)); caps.HorizontalAlignment = HorizontalAlignment.Right; caps.VerticalAlignment = VerticalAlignment.Top; head.Children.Add(caps);
    var name = new TextBlock { Text = Setup.App, FontFamily = new FontFamily("HANBatang, Batang, Malgun Gothic"), FontSize = 32, FontWeight = FontWeights.Bold, Foreground = C("tx"), Effect = new DropShadowEffect { BlurRadius = 5, ShadowDepth = 1, Opacity = .9 } }; TextOptions.SetTextFormattingMode(name, TextFormattingMode.Ideal);
    head.Children.Add(At(V(name, At(T("삼국지14 PK CE 모듈 모음", 13.5, "tx"), 1, 1)), 18, 46));
    var mid = new Grid(); mid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(.465, GridUnitType.Star) }); mid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(.535, GridUnitType.Star) }); var bug = B("rep", "버그 제보·건의", "hb", () => Go("rep")); bug.Width = 112; bug.HorizontalAlignment = HorizontalAlignment.Right; bug.VerticalAlignment = VerticalAlignment.Bottom; bug.Margin = new Thickness(0, 0, -56, 16); if (page == "rep") bug.BorderBrush = C("gold"); mid.Children.Add(bug); head.Children.Add(mid);
    var where = new TextBlock { Text = st.Ok ? Path.GetPathRoot(st.Game) + "…\\" + Path.GetFileName(st.Game) : "게임 폴더를 못 찾음", ToolTip = st.Ok ? st.Game : null, FontSize = 13.5, Foreground = C("tx"), MaxWidth = 330, TextTrimming = TextTrimming.CharacterEllipsis };
    var line = H(where, At(B("folder", "변경", "link", PickGame, !busy), 7)); line.HorizontalAlignment = HorizontalAlignment.Right; var run = T(!st.Ok ? "" : st.Running ? "게임 켜져 있음" : "게임 꺼져 있음", 13.5, "tx"); run.HorizontalAlignment = HorizontalAlignment.Right;
    var top = V(line, At(run, 0, 1)); top.HorizontalAlignment = HorizontalAlignment.Right; head.Children.Add(At(top, 0, 38, 18));
    var bar = H(); bar.HorizontalAlignment = HorizontalAlignment.Right; bar.VerticalAlignment = VerticalAlignment.Bottom; bar.Margin = new Thickness(0, 0, 18, 16); ButtonBase Tab(string id, string t, string s) { var b = B(id, t, s, () => Go(id), !busy); if (page == id) b.BorderBrush = C("gold"); return b; }
    if (st.Kind == "on") { var up = Newer(); if (up.Count > 0) bar.Children.Add(Tab("new", "● 새 버전 " + up[0].V, "hbnew")); bar.Children.Add(Tab("cur", "현재 버전 " + st.Ver, "hb")); bar.Children.Add(Tab("old", "버전 고르기", "hb")); }
    else bar.Children.Add(T(st.Kind == "hand" ? "버전 정보 없음" : st.Ok ? "설치 안 됨" : "", 13.5, "tx")); head.Children.Add(bar);
  }
  ButtonBase SideB(string id, string text, double size, double left, double pad, int n, bool on, Action a, string color = "tx", string tag = null) {
    var g = Two(new TextBlock { Text = text, FontSize = size, TextTrimming = TextTrimming.CharacterEllipsis }, tag != null ? T(tag, 12.5) : n > 0 ? T($"{n}개 바꿈", 12.5, "gold") : null, 4); g.Margin = new Thickness(left, pad, 10, pad); var b = B(id, g, on ? "sideon" : "side", a, true, n > 0 && tag == null ? $"기본값과 다르게 바꾼 설정 {n}개" : null); b.Foreground = C(color); AutomationProperties.SetName(b, text); if (g.Children.Count > 1) ((TextBlock)g.Children[1]).FontWeight = FontWeights.Normal; return b;
  }
  void DrawSide() {
    side.Children.Clear(); int P = char.IsDigit(page[0]) ? int.Parse(page) : -1;
    var low = V(cur.M.Id == "Sympathy" ? SideB("log", "기록 정리", 14.5, 18, 5, 0, page == "log", () => Go("log")) : null, ini.W.Count > 0 ? SideB("word", "쓰는 말", 14.5, 18, 5, 0, page == "word", () => Go("word")) : null, SideB("src", "만든 사람·출처", 14.5, 18, 5, 0, page == "src", () => Go("src"))); At(low, 0, 4, 0, 6); DockPanel.SetDock(low, Dock.Bottom); side.Children.Add(low);
    var up = V(); void Item(int i, double size, double left) => up.Children.Add(SideB("g" + i, Ini.Name(ini.G[i]), size, left, size > 15 ? 7 : 5, Changed(ini.G[i]), P == i, () => Go(i.ToString())));
    for (int k = 0; k < sheets.Count; k++) {
      var s = sheets[k]; bool open = s == cur && !fold; var b = SideB("mod" + k, s.M.Name + (open ? "  ▾" : "  ▸"), 18, 18, 9, open ? 0 : Changed(s), s == cur && fold && P >= 0, () => Pick(s), "gold", st.Kind == "on" && !On(s) ? "설치 안 됨" : null); ((TextBlock)((Grid)((Button)b).Content).Children[0]).FontWeight = FontWeights.Bold; up.Children.Add(b); if (!open) continue;
      for (int i = 0; i < ini.G.Count; i++) if (IsFront(i)) Item(i, 16, 30);
      if (Enumerable.Range(0, ini.G.Count).All(IsFront)) continue;
      up.Children.Add(SideB("deep", "세부 설정  " + (cur.Deep ? "▾" : "▸"), 14.5, 32, 6, cur.Deep ? 0 : ini.G.Where((g, i) => !IsFront(i)).Sum(g => Changed(g)), false, () => { cur.Deep = !cur.Deep; if (!cur.Deep && P > 0 && !IsFront(P)) page = "0"; Draw(); }, "mu"));
      if (cur.Deep) for (int i = 0; i < ini.G.Count; i++) if (!IsFront(i)) Item(i, 14.5, 42);
    }
    side.Children.Add(new ScrollViewer { Content = At(up, 0, 6), VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Focusable = false });
  }
  void DrawMain() {
    main.Children.Clear(); main.RowDefinitions.Clear(); rows.Clear(); list = null; main.IsEnabled = !busy; foreach (var h in new[] { GridLength.Auto, new GridLength(1, GridUnitType.Star), GridLength.Auto }) main.RowDefinitions.Add(new RowDefinition { Height = h });
    noteBox = new Border(); footBox = new Border { BorderBrush = C("line"), BorderThickness = new Thickness(0, 1, 0, 0), Padding = new Thickness(16, 7, 16, 7) }; main.Children.Add(noteBox); DrawNote(); UIElement c;
    if (char.IsDigit(page[0])) {
      var g = ini.G[int.Parse(page)]; var p = V(Intro(g)); for (int i = 0; i < ini.S.Count; i++) if (ini.S[i].G == g) p.Children.Add(Row(i)); c = list = Scroll(p);
    } else c = list = Scroll(At((FrameworkElement)(page == "rep" ? ReportPage() : page == "log" ? RecordPage() : page == "word" ? WordPage() : page == "src" ? SourcePage() : VersionPage()), 0, 12));
    Grid.SetRow(c, 1); main.Children.Add(c); if (char.IsDigit(page[0]) || page == "log") { Grid.SetRow(footBox, 2); main.Children.Add(footBox); DrawFoot(); }
    if (pop && char.IsDigit(page[0])) { var b = Box(PresetPop(), "edge", "pop"); b.VerticalAlignment = VerticalAlignment.Bottom; b.Margin = new Thickness(12, 0, 12, 8); b.MaxHeight = 300; Grid.SetRow(b, 1); main.Children.Add(b); }
  }
  void DrawNote() {  // 맨 위의 알림 한 칸: 못 한 일 > 폴더 없음 > 파일이 사라짐 > 켜는 이름이 없음 > 게임 켜짐 > 게임 판본 > 한 일
    string t = ""; ButtonBase b = null;
    if (err != "") { t = err; if (admin) b = B("admin", "관리자 권한으로 다시 열기", "b", () => { try { Process.Start(new ProcessStartInfo(Path.Combine(root, Setup.App + ".exe"), $"\"{game}\" --after {Process.GetCurrentProcess().Id}") { Verb = "runas" }); quit = true; Close(); } catch (System.ComponentModel.Win32Exception) { } }); }
    else if (!st.Ok) { t = "게임 폴더를 찾지 못했습니다. 게임이 깔린 곳에서 SAN14CE_KO.exe를 골라 주세요."; b = B("pick", "게임 폴더 고르기", "b", PickGame); }
    else if (st.Lost) { t = $"{string.Join(", ", st.Want.Where(m => !st.Has.Contains(m)).Select(m => m.Name).DefaultIfEmpty("모듈을 켜는"))} 파일이 사라졌습니다. 백신이 지웠을 수 있습니다. 백신 기록을 본 뒤 다시 설치해 주세요."; b = B("again", "다시 설치", "b", () => Install(pack), !st.Running); }
    else if (st.Kind == "other") t = "다른 모드가 MFReadWrite.dll과 dxva2.dll을 모두 쓰고 있어 설치할 수 없습니다. 그 파일들은 그대로 두었습니다.";
    else if (info != "") t = info;
    else if (Ahead && (On(cur) || !char.IsDigit(page[0]))) { t = $"게임에는 {st.Ver}, 이 창은 새로 받은 {pack.V}입니다. " + (st.Running ? "게임을 끄면 [업데이트]를 누를 수 있습니다." : "업데이트하면 설치본이 새 버전으로 바뀝니다. 설정은 그대로입니다."); b = B("upnow", "업데이트", "go", () => Install(pack), !st.Running); }
    else if (st.Running && new[] { "new", "cur", "old" }.Contains(page)) t = "게임이 켜져 있어 지금은 버전을 바꿀 수 없습니다. 게임을 끄면 아래 단추가 저절로 살아납니다.";
    else if (st.Running) t = "게임 실행 중에도 설정은 고칠 수 있습니다. 설치, 제거, 버전 바꾸기는 게임을 끈 뒤에 할 수 있습니다.";
    else if (st.Build != pack.Build && st.Build != "") t = "게임 버전이 이 모드와 다릅니다. 설치해도 모듈이 켜지지 않고 게임에는 아무 일도 하지 않습니다. 새 버전이 나올 때까지 기다려 주세요.";
    else if (st.Kind == "hand") t = $"{string.Join(", ", st.Has.Select(m => m.Name))} 파일이 이미 있습니다. [설치]를 누르면 새것으로 바꾸고, 고쳐 둔 설정은 그대로 옮깁니다.";
    else if (st.Kind == "on" && st.Old && st.Ver == pack.V) { t = $"모듈과 설정이 아직 옛 자리에 있습니다. 누르면 게임 폴더의 '{Setup.App}' 폴더 하나로 모읍니다."; b = B("gather", "한 폴더로 모으기", "b", () => Install(pack)); }
    else if (st.Kind == "on" && !On(cur) && char.IsDigit(page[0])) t = $"{Eun(cur.M.Name)} 아직 설치하지 않은 모듈입니다. 오른쪽 아래의 [설치]를 누르면 들어갑니다." + (Gap(pack) > 0 ? $" 모듈은 늘 같은 버전이라 {string.Join(", ", st.Has.Select(m => m.Name))}도 {st.Ver}에서 {Ro(pack.V)} 함께 바뀝니다. 설정은 그대로입니다." : "");
    if (page == "log" && st.Ok && err == "") { b = null; t = info != "" ? info : st.Running ? "게임 실행 중에는 기록을 지울 수 없습니다. 게임을 끈 뒤에 지워 주세요." : "지울 것을 고른 뒤 오른쪽 아래의 [지우기]를 누르세요. 지운 것은 휴지통에서 되살릴 수 있습니다."; }  // 이 쪽에서는 늘 떠 있음
    if (t == "") { noteBox.Child = null; return; } var x = T(t, 13.5, "tx"); AutomationProperties.SetAutomationId(x, "note"); x.VerticalAlignment = VerticalAlignment.Center; if (b != null) b.Padding = new Thickness(12, 3, 12, 3); var bx = Box(b == null ? (UIElement)x : Two(x, b)); bx.MinHeight = 54; noteBox.Child = At(bx, 16, 10, 16, 4);  // 늘 두 줄 높이라 아래가 오르내리지 않음
  }
  void DrawFoot() {  // 왼쪽은 설정, 오른쪽 끝은 설치와 제거 가운데 할 수 있는 것 하나
    var g = new DockPanel { MinHeight = 37 }; void Add(FrameworkElement e, Dock d, double l, double r) { e.Margin = new Thickness(l, 0, r, 0); DockPanel.SetDock(e, d); g.Children.Add(e); }  // 글이 두 줄이 되어도 높이가 그대로
    void Say(string s) { var m = T(s); m.VerticalAlignment = VerticalAlignment.Center; AutomationProperties.SetAutomationId(m, "msg"); g.Children.Add(m); footBox.Child = g; }
    if (page == "log") {
      var l = recs.Where(p => pick.Contains(p.Id)).ToList(); var all = new CheckBox { Content = "전체 선택", IsChecked = l.Count > 0 && l.Count == recs.Count, IsEnabled = recs.Count > 0 && !st.Running, FontSize = 14.5, VerticalAlignment = VerticalAlignment.Center }; AutomationProperties.SetAutomationId(all, "rall");
      all.Click += (o, e) => Do(() => { pick.Clear(); if (all.IsChecked == true) foreach (var p in recs) pick.Add(p.Id); info = ""; Draw(); }); Add(all, Dock.Left, 0, 16);
      var del = B("rdel", "지우기", "go", () => { try { Records.Trash(l.SelectMany(p => p.Files)); } finally { pick.Clear(); } info = $"{l.Count}개를 휴지통으로 옮겼습니다. 잘못 지웠으면 휴지통에서 되살리세요."; Draw(); }, l.Count > 0 && !st.Running); del.MinWidth = 92; Add(del, Dock.Right, 8, 0);
      Say(l.Count > 0 ? $"{l.Count}개 고름 · {Records.SizeText(l.Sum(p => p.Size))}" : ""); return;
    }
    int n = Dirty(); bool on = On(cur);
    Add(B("def", "기본값으로", "b", () => { for (int i = 0; i < val.Length; i++) val[i] = ini.S[i].V; msg = ""; Draw(); }, Changed() > 0), Dock.Left, 0, 8); Add(B("pop", "내 설정 " + (pop ? "▾" : "▴"), "b", () => { pop = !pop; msg = ""; Draw(); }, st.Ok), Dock.Left, 0, on ? 8 : 12);
    if (on) Add(B("save", "설정 저장", "go", Apply, n > 0), Dock.Left, 0, 12);
    var b = on ? B("remove", "제거", "b", Remove, !st.Running) : B("install", "설치", "go", () => Install(pack, cur), st.Ok && !st.Running && st.Slot != null); b.MinWidth = 92; Add(b, Dock.Right, 8, 0); if (st.Running) { var why = T("게임을 끈 뒤에", 12.5, "gold"); why.VerticalAlignment = VerticalAlignment.Center; Add(why, Dock.Right, 8, 0); }
    Say(msg != "" ? msg : on && n > 0 ? $"저장 안 한 것 {n}개{(n > Dirty(cur) ? " (다른 모듈 포함)" : "")}" : !on && st.Ok && Changed() > 0 ? "바꾼 설정은 설치할 때 함께 들어갑니다." : "");
  }
  void DrawAsk() {  // 저장 안 하고 닫을 때
    if (veil != null) frame.Children.Remove(veil); veil = null; if (!ask) return;
    void End(bool save) { ask = false; DrawAsk(); if (save) Apply(); quit = true; Close(); }
    var yes = (Button)B("askyes", "저장하고 닫기", "go", () => End(true)); var no = (Button)B("askno", "저장 안 하고 닫기", "b", () => End(false)); var back = (Button)B("askback", "취소", "b", () => { ask = false; DrawAsk(); }); yes.IsDefault = back.IsCancel = true;
    var b = Box(V(T($"저장하지 않은 설정이 {Dirty()}개 있습니다.", 15, "tx", true), At(T("저장할까요? 저장해야 게임에 들어갑니다.", 14, "tx"), 0, 3, 0, 13), H(yes, At(no, 8), At(back, 8))), "gold", "pop"); b.Padding = new Thickness(20, 15, 20, 17); b.HorizontalAlignment = HorizontalAlignment.Center; b.VerticalAlignment = VerticalAlignment.Center;
    veil = new Grid { Background = new SolidColorBrush(Color.FromArgb(170, 4, 12, 17)) }; veil.Children.Add(b); Grid.SetRowSpan(veil, 2); frame.Children.Add(veil); yes.Focus();
  }

  // ---- 설정 쪽 ----
  UIElement Intro(string g) {
    if (page == "0") {
      var h = ini.H.Where(x => cur.M.Heads.Contains(x[0])).ToList(); if (h.Count == 0) return null; var p = V(); int k = 0;
      foreach (var x in h) { int j = 0; foreach (var l in x[1].Split('\n')) { p.Children.Add(At(Rich(j == 0 ? x[0] + ": " + l : l, 13.5, j == 0 ? "mu" : "tx"), j == 0 ? 0 : 14, k++ == 0 ? 0 : j == 0 ? 5 : 1)); j++; } }
      if (cur.M.Look != "") { var where = Game.At(st.Game, cur.M.Id); var b = B("dir", $"{cur.M.Look} 폴더 열기", "link", () => Process.Start("explorer.exe", $"\"{where}\""), st.Ok && Directory.Exists(where)); b.HorizontalAlignment = HorizontalAlignment.Left; p.Children.Add(At(b, 0, 6)); } return Ruled(p);
    }
    if (!ini.I.TryGetValue(g, out var a)) return null; var m = Regex.Match(a[0].X, "^([^:]{1,14}이란): (.+)$"); if (!m.Success || a.Count < 3) return Ruled(Lines(a), 7);
    g = cur.M.Id + g; bool on = more.Contains(g); var q = B("intro", m.Groups[1].Value + (on ? " ▴" : " ▾"), "link", () => { if (!more.Remove(g)) more.Add(g); Draw(); }); q.FontWeight = FontWeights.Bold; q.VerticalAlignment = VerticalAlignment.Top;  // 길면 첫 줄만 보이고, 이름을 누르면 펼침
    var d = new DockPanel(); d.Children.Add(At(q, 0, 0, 9)); d.Children.Add(Rich(m.Groups[2].Value, 13.5, "mu", false)); return Ruled(V(d, on ? At(Lines(a.Skip(1)), 0, 4) : null));
  }
  UIElement Row(int i) {
    var s = ini.S[i]; var k = cur.M.Id + i; var tag = new Border { Child = T("바꿈", 12, "gold"), BorderBrush = C("gold"), BorderThickness = new Thickness(1), Padding = new Thickness(5, 0, 5, 0), Margin = new Thickness(8, 1, 0, 1), VerticalAlignment = VerticalAlignment.Center };
    var name = T(s.N, 14.5, "tx", true); var opt = new Border(); var full = new Border { Background = C("field"), Padding = new Thickness(9, 5, 9, 6), Margin = new Thickness(0, 5, 0, 2) }; Button q = null;
    void Open() { bool on = more.Contains(k); full.Visibility = on ? Visibility.Visible : Visibility.Collapsed; if (on && full.Child == null) full.Child = Lines(s.More); if (q != null) q.Content = on ? "자세히 ▴" : "자세히 ▾"; }
    if (s.More.Count > 0) q = (Button)B("q" + i, "자세히 ▾", "more", () => { if (!more.Remove(k)) more.Add(k); Open(); rows[i](); });
    var def = B("d" + i, "기본값 " + s.Show(s.V), "link", () => { Set(i, s.V); }, true, "누르면 기본값으로 되돌립니다"); def.HorizontalAlignment = HorizontalAlignment.Right; def.Margin = new Thickness(0, 3, 0, 0); var ctl = Control(i, out var show); ctl.HorizontalAlignment = HorizontalAlignment.Right;
    rows[i] = () => { bool ch = val[i] != s.V; tag.Visibility = def.Visibility = ch ? Visibility.Visible : Visibility.Collapsed; show(); opt.Child = more.Contains(k) ? null : Meaning(s, val[i]); }; Open(); rows[i]();
    return Ruled(V(Two(V(W(name, tag, q), At(Rich(s.D, 13.5, "mu", false), 0, 1), opt), V(ctl, def)), full));
  }
  UIElement Meaning(Opt s, string v) {  // 고른 값의 뜻 한 줄. 시험용은 켰을 때 조심할 말까지
    bool test = s.T == "sw" && v == "켬" && Ini.Name(s.G) == "시험용"; if (s.T != "sel" && !test) return null; var show = s.Show(v) + ":"; var a = s.More.Where(l => l.X.StartsWith(show) || (test && l.X.Contains("저장하지 마세요"))).ToList(); if (a.Count == 0) return null;
    var p = V(a.Select(l => At(Rich(l.X.StartsWith(show) ? l.X.Substring(show.Length).Trim() : l.X, 13.5, test && !l.X.StartsWith(show) ? "gold" : "tx", false), 0, 2)).ToArray());
    int g = ini.G.FindIndex(x => Ini.Name(x) == "비우고 시작한 판"); if (s.Key.StartsWith("새게임시작방식") && v != s.V && g > 0) { var b = B("fix", "값 고치기", "link", () => Go(g.ToString())); b.HorizontalAlignment = HorizontalAlignment.Left; p.Children.Add(b); } return p;
  }
  void Set(int i, string v) { val[i] = v; msg = info = ""; rows[i](); DrawSide(); DrawFoot(); }
  FrameworkElement Control(int i, out Action show) {
    var s = ini.S[i]; var id = "c" + i;
    if (s.T == "sw") { var t = new ToggleButton { Style = (Style)FindResource("sw") }; AutomationProperties.SetAutomationId(t, id); AutomationProperties.SetName(t, s.N); t.Click += (o, e) => Set(i, t.IsChecked == true ? "켬" : "끔"); show = () => t.IsChecked = val[i] == "켬"; return t; }
    if (s.T == "sel") {
      var c = new ComboBox { MinWidth = 92 }; AutomationProperties.SetAutomationId(c, id); AutomationProperties.SetName(c, s.N); foreach (var o in s.O) c.Items.Add(new ComboBoxItem { Content = o.Value });
      show = () => c.SelectedIndex = s.O.FindIndex(o => o.Key == val[i]); show(); c.SelectionChanged += (o, e) => { if (c.SelectedIndex >= 0 && s.O[c.SelectedIndex].Key != val[i]) Set(i, s.O[c.SelectedIndex].Key); };
      c.PreviewMouseWheel += (o, e) => { if (c.IsDropDownOpen) return; e.Handled = true; list.RaiseEvent(new MouseWheelEventArgs(e.MouseDevice, e.Timestamp, e.Delta) { RoutedEvent = MouseWheelEvent }); }; return c;  // 목록을 굴리다 값이 바뀌지 않게
    }
    var x = new TextBox(); AutomationProperties.SetAutomationId(x, id); AutomationProperties.SetName(x, s.N); bool num = s.T == "num", mine = false; string Clamp() => double.TryParse(x.Text, System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out var n) ? Opt.Str(Math.Min(s.Hi, Math.Max(s.Lo, Math.Round(n, 1)))) : null;
    x.TextChanged += (o, e) => { if (mine) return; var v = num ? Clamp() : s.Read(x.Text); if (v != null && v != val[i]) { mine = true; Set(i, v); mine = false; } };  // 치는 동안에는 글을 안 건드림
    void Done() { var bad = !num && s.Read(x.Text) == null; mine = true; x.Text = val[i]; mine = false; if (bad) { msg = "단축키는 Ctrl+R이나 F8처럼 적어 주세요."; DrawFoot(); } }
    x.LostKeyboardFocus += (o, e) => Done(); x.KeyDown += (o, e) => { if (e.Key == Key.Enter) { Done(); x.SelectAll(); } }; show = () => { if (!mine && x.Text != val[i]) { mine = true; x.Text = val[i]; mine = false; } };
    if (!num) { x.Width = 150; if (s.V != "") return x; var h = T("비움"); h.IsHitTestVisible = false; h.Margin = new Thickness(9, 0, 0, 0); h.VerticalAlignment = VerticalAlignment.Center; var g = new Grid { Width = 150 }; g.Children.Add(x); g.Children.Add(h); x.TextChanged += (o, e) => h.Visibility = x.Text == "" ? Visibility.Visible : Visibility.Hidden; return g; }
    x.Width = 46; x.BorderThickness = new Thickness(0); x.TextAlignment = TextAlignment.Right; x.Padding = new Thickness(3, 3, 2, 3); x.GotKeyboardFocus += (o, e) => x.SelectAll(); double step = s.Hi >= 100 ? 10 : s.Hi >= 60 ? 5 : s.U == "초" ? .5 : 1;
    RepeatButton St(string t, double d) { var b = new RepeatButton { Content = t, Style = (Style)FindResource("step"), Delay = 400, Interval = 90 }; AutomationProperties.SetAutomationId(b, id + (d < 0 ? "-" : "+")); AutomationProperties.SetName(b, s.N + (d < 0 ? " 줄이기" : " 늘리기")); b.Click += (o, e) => { var v = Opt.Str(Math.Min(s.Hi, Math.Max(s.Lo, Math.Round(double.Parse(val[i], System.Globalization.CultureInfo.InvariantCulture) + d, 1)))); if (v != val[i]) Set(i, v); }; return b; }
    var u = T(s.U == "퍼센트" ? "%" : s.U); u.MinWidth = 24; u.Margin = new Thickness(0, 0, 6, 0); u.VerticalAlignment = VerticalAlignment.Center; return new Border { Child = H(St("−", -step), x, u, St("+", step)), BorderBrush = C("edge"), BorderThickness = new Thickness(1), Background = C("field") };
  }
  void Apply() {  // 고친 모듈마다, 바꾼 것만 지금 파일에 적음. 그 사이 메모장으로 고친 다른 줄은 그대로
    var done = sheets.Where(s => Dirty(s) > 0).ToList();
    foreach (var s in done) {
      var f = Game.IniPath(st.Game, s.M); var ch = new Dictionary<string, string>(); for (int i = 0; i < s.Val.Length; i++) if (s.Val[i] != s.Saved[i]) ch[s.Ini.S[i].Key] = s.Val[i]; var now = File.Exists(f) ? Txt.Read(f) : ""; var text = Ini.Set(now, ch, out var miss);
      if (miss.Count > 0) { var tpl = Txt.Read(Path.Combine(src, s.M.IniName)); var e = Ini.Parse(tpl).Carry(now); foreach (var c in ch) e[c.Key] = c.Value; text = Ini.Set(tpl, e, out _); Directory.CreateDirectory(Path.GetDirectoryName(f)); }  // 줄이 지워진 파일은 새로 씀
      Txt.Write(f, text); s.Saved = (string[])s.Val.Clone(); s.Time = IniTime(s); if (miss.Count > 0) Read(s);
    }
    msg = "저장했습니다. " + string.Join(" ", done.Select(s => s.M.Saved)); Draw();
  }
  UIElement PresetPop() {
    var p = V(T("내 설정 · " + cur.M.Name, 15, "tx", true), At(T("지금 창에 맞춰 둔 설정에 이름을 붙여 저장해 둡니다. 모듈을 빼거나 버전을 바꿔도 남습니다."), 0, 2, 0, 8), Two(Input("keepname", keep, "이름 (예: 조조 플레이용)", t => keep = t), B("keep", "저장해 두기", "b", () => { var n = Presets.Save(st.Game, cur.M, keep, ini, val); keep = ""; msg = $"'{n}' 이름으로 저장했습니다."; Draw(); }), 8)); var l = Presets.List(st.Game, cur.M); int k = 0;
    foreach (var m in l) { var id = "p" + k++; p.Children.Add(Ruled(Two(V(T(m.N, 14.5, "tx", true), T($"{m.W} · 기본값과 다른 설정 {m.C}개")), H(B(id, "불러오기", "b", () => { val = Presets.Load(m.Path, ini); pop = false; bool diff = val.Where((v, i) => v != saved[i]).Any(); msg = diff ? "" : "이미 이 설정입니다."; Draw(); if (diff) { info = $"'{m.N}' 설정을 불러왔습니다. {(On(cur) ? "[설정 저장]을" : "[설치]를")} 누르면 게임에 들어갑니다."; DrawNote(); } }), At(B(id + "x", "지우기", "b", () => { Records.Trash(new[] { m.Path }); msg = "휴지통으로 옮겼습니다."; Draw(); }), 8))))); }
    if (l.Count == 0) p.Children.Add(At(T("저장해 둔 설정이 없습니다."), 0, 8)); return new ScrollViewer { Content = At(p, 0, 0, 4), VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Focusable = false };
  }

  // ---- 설치, 버전 ----
  void PickGame() {
    var d = new Microsoft.Win32.OpenFileDialog { Title = "게임이 깔린 곳에서 SAN14CE_KO.exe를 골라 주세요", Filter = "삼국지14 PK CE|" + Game.Exe }; if (st.Ok) d.InitialDirectory = st.Game; if (d.ShowDialog(this) != true) return; game = Path.GetDirectoryName(d.FileName); msg = info = ""; Load(); Draw();
  }
  List<Pack> All() => new[] { pack }.Concat(past).Concat(rel.Where(r => r.V != pack.V && past.All(p => p.V != r.V))).OrderByDescending(p => Pack.Ver(p.V)).ToList();
  List<Pack> Newer() => All().Where(p => Pack.Ver(p.V) > Pack.Ver(st.Ver)).ToList();
  void Remove() { var m = cur.M; Setup.Remove(st.Game, m); Load(true); info = $"{Eul(m.Name)} 제거했습니다. {m.Removed}"; msg = ""; page = "0"; pop = false; Draw(); }
  void Install(Pack p, Sheet only = null) { Put(p, only); }
  Dictionary<Mod, IDictionary<string, string>> Edits(IEnumerable<Mod> m) => sheets.Where(s => m.Contains(s.M)).ToDictionary(s => s.M, s => (IDictionary<string, string>)s.Ini.Edits(s.Val));
  int Gap(Pack p) => st.Kind == "on" && st.Ver != "" ? Pack.Ver(p.V).CompareTo(Pack.Ver(st.Ver)) : 0;  // 깔린 것보다 새것이면 1, 옛것이면 -1
  async void Put(Pack p, Sheet only) {  // 설치, 다시 설치, 업데이트, 되돌리기가 모두 이 길. only: 모듈을 더함. 모듈은 늘 같은 버전이라, 깔린 것이 옛 버전이면 함께 새 버전으로
    string was = st.Ver, tmp = null, from = p.Src == "" ? root : Path.GetDirectoryName(p.Src); int gap = Gap(p); bool one = only != null && st.Kind == "on" && gap == 0, older = only == null && was != "" && Pack.Ver(p.V) < Pack.Ver(was);
    try {
      if (only != null && gap < 0) throw new Fail($"게임에는 더 새 버전({was})이 깔려 있습니다. 게임 폴더의 '{Setup.App}' 폴더에 있는 프로그램을 열어 설치해 주세요. 아무것도 바꾸지 않았습니다.");
      if (p.Src == "") {
        if (st.Running) throw new Fail("게임을 끈 뒤에 다시 눌러 주세요."); busy = true; info = p.V + " 버전을 받고 있습니다."; Draw(); tmp = Path.Combine(Path.GetTempPath(), "SAN14_ModulePack_" + Guid.NewGuid().ToString("N")); Directory.CreateDirectory(tmp); var zip = Path.Combine(tmp, "p.zip");
        try { using (var c = Web()) File.WriteAllBytes(zip, await c.GetByteArrayAsync(p.Url)); } catch (Exception e) when (e is HttpRequestException || e is TaskCanceledException) { throw new Fail("받지 못했습니다. 인터넷 연결을 보고 다시 눌러 주세요."); } from = Setup.Unzip(zip, Path.Combine(tmp, "p"), p.Digest);
      }
      var files = Path.Combine(from, "files"); var put = (one ? new List<Mod>() : st.Has.Union(st.Want)).ToList(); if (only != null && !put.Contains(only.M)) put.Add(only.M); put = put.Where(Pack.In(files).Contains).ToList(); if (put.Count == 0) throw new Fail("이 버전에는 지금 깔린 모듈이 없습니다. 아무것도 바꾸지 않았습니다.");
      var kept = older ? sheets.Where(s => put.Contains(s.M) && Changed(s) > 0).ToList() : new List<Sheet>(); foreach (var s in kept) Presets.Save(st.Game, s.M, was + "에서 되돌리기 전", s.Ini, s.Val);
      Setup.Install(st.Game, files, Edits(put), one, Pack.Ver(p.V) < Pack.Ver(pack.V) ? src : null); bool newer = Pack.Ver(p.V) > Pack.Ver(pack.V), first = !older && Setup.Settle(st.Game, from);
      if (newer && ToHome(was)) return;
      Load(true); if (Hop && !older && !Home && Dirty() == 0 && ToHome(was, only?.M.Id ?? "")) return;  // 받은 폴더의 창에서 설치했으면 설치본의 창으로 넘어감. 저장 안 한 것이 있으면 그대로 둠
      page = only != null ? "0" : "cur"; back = ""; msg = "";
      info = older ? Ro(p.V) + " 되돌렸습니다. 설정은 그대로입니다." + (kept.Count > 0 ? " 되돌리기 전 설정은 '내 설정'에도 저장해 두었습니다." : "") : only != null ? Added(only, was, p.V, gap > 0) : Eul(p.V) + " 설치했습니다. 설정은 그대로입니다.";
      if (first) info += $" 이 프로그램은 게임 폴더의 '{Setup.App}' 폴더에 있습니다. 받은 폴더는 지워도 됩니다.";
    } catch (Exception e) { Oops(e); st = Game.Look(game); }
    finally { busy = false; if (tmp != null) try { Directory.Delete(tmp, true); } catch (Exception) { } }
    Draw();
  }
  string Added(Sheet s, string was, string ver, bool all) => $"{Eul(s.M.Name)} 설치했습니다. " + (all ? $"다른 모듈도 {was}에서 {Ro(ver)} 함께 바꿨습니다. " : "") + s.M.Added.Replace("{단축키}", s.Ini.S.FirstOrDefault(o => o.IsKey)?.Val ?? "단축키");
  public void Done(string was, string add = "") {  // 옛 창이 새 버전을 넣고 이 창을 연 것. 1.1까지의 창은 옛 자리에 넣으므로 여기서 한 폴더로 모음
    page = "cur"; bool old = st.Old && st.Kind == "on" && !st.Running; if (old) try { Setup.Install(st.Game, src, Edits(st.Has)); Load(true); } catch (Exception e) { Oops(e); st = Game.Look(game); Draw(); return; }
    if (sheets.FirstOrDefault(s => s.M.Id == add) is Sheet one) { cur = one; page = "0"; info = Added(one, was, st.Ver, was != "" && was != st.Ver); Draw(); return; }
    var more = sheets.Where(s => !On(s)).Select(s => s.M.Name).ToList(); info = $"{Eul(st.Ver)} 설치했습니다. {(was != "" ? was + "에서 쓰던 " : "")}설정은 그대로입니다." + (old ? $" 이제 모듈과 설정이 '{Setup.App}' 폴더 하나에 모여 있습니다." : "") + (more.Count > 0 ? $" 왼쪽에서 {string.Join(", ", more)}도 골라 설치할 수 있습니다." : ""); Draw();
  }
  static HttpClient Web() { var c = new HttpClient { Timeout = TimeSpan.FromSeconds(40) }; c.DefaultRequestHeaders.UserAgent.ParseAdd("SAN14-ModulePack"); return c; }
  async void Check() { try { using (var c = Web()) rel = Pack.Releases(await c.GetStringAsync($"https://api.github.com/repos/{pack.Repo}/releases?per_page=30"), pack.Repo); relBad = false; } catch (Exception) { relBad = true; } DrawHead(); if (new[] { "new", "cur", "old" }.Contains(page)) Draw(); }
  UIElement VersionPage() {  // 새 버전: 지금 것보다 새것만. 현재 버전: 지금 것. 버전 고르기: 모두
    var all = All(); if (st.Ver != "" && all.All(p => p.V != st.Ver)) all = all.Concat(new[] { new Pack { V = st.Ver, Mods = st.Mods } }).OrderByDescending(p => Pack.Ver(p.V)).ToList(); int Than(Pack p) => Pack.Ver(p.V).CompareTo(Pack.Ver(st.Ver));
    var l = page == "new" ? Newer() : page == "cur" ? all.Where(p => p.V == st.Ver).ToList() : all.Where(p => Than(p) == 0 || p.Mods == "" || st.Has.Any(m => p.Mods.Contains(m.Name))).ToList(); bool can = !st.Running;
    var v = V(T(page == "new" ? "새 버전" : page == "cur" ? "현재 버전" : "버전 고르기", 16, "tx", true)); if (page != "cur" && l.Count > 0) v.Children.Add(At(T((page == "new" ? "업데이트하면 설치한 모듈이 모두 함께 새 버전이 됩니다." : "설치한 모듈이 모두 고른 버전으로 함께 바뀝니다.") + " 설정은 그대로입니다." + (page == "old" ? " 이 컴퓨터에 남아 있지 않은 버전은 GitHub에서 받습니다." : "")), 0, 4));
    if (back != "") { var p = all.First(x => x.V == back); var none = st.Has.Where(m => p.Mods != "" && !p.Mods.Contains(m.Name)).Select(m => m.Name).ToList(); v.Children.Add(At(Box(V(T($"{Ro(back)} 되돌릴까요? 설정과 기록은 남고, {back}에 없는 설정만 쓰이지 않습니다. 지금 설정은 '내 설정'에 먼저 저장해 둡니다.{(none.Count > 0 ? $" {Eun(string.Join(", ", none))} {back}에 없어서 지금 것을 그대로 둡니다." : "")}", 13.5, "tx"), At(H(B("backgo", "되돌리기", "go", () => Install(p)), At(B("backno", "그만두기", "b", () => { back = ""; Draw(); }), 8)), 0, 7))), 0, 8)); }
    foreach (var p in l) {
      UIElement b = page == "cur" ? (p.Src != "" || p.Url != "" ? B("re", "다시 설치", "b", () => Install(p), can) : null) : Than(p) == 0 ? T("지금 설치된 버전", 13.5, "gold", true) : Than(p) < 0 ? B("back" + p.V, "되돌리기", "b", () => { back = p.V; Draw(); }, can) : p == l[0] ? B("up", "업데이트", "go", () => Install(p), can) : B("to" + p.V, "이 버전으로", "b", () => Install(p), can);
      if (!can && b is ButtonBase) { var why = T("게임을 끈 뒤에", 12.5, "gold"); why.HorizontalAlignment = HorizontalAlignment.Center; b = V(b, At(why, 0, 3)); }  // 왜 안 눌리는지 단추 밑에
      v.Children.Add(Ruled(Two(V(new[] { T(p.V, 15, "tx", true), T(p.Date), At(T(page == "cur" ? st.Mods : p.Mods, 13.5, "tx", true), 0, 4) }.Concat(p.Notes.Select(n => At(T("•  " + n), 6, 2))).ToArray()), b), 10));
    }
    if (page == "old" && (relBad || l.Count < 2)) v.Children.Add(At(T(relBad ? "GitHub의 버전 목록을 불러오지 못해, 이 컴퓨터에 남아 있는 버전만 보입니다. 인터넷 연결을 보거나, 잠시 뒤 창을 다시 열어 주세요." : "고를 수 있는 다른 버전이 없습니다."), 0, 8));
    if (l.Count == 0) v.Children.Add(At(T(relBad ? "버전 목록을 불러오지 못했습니다. 인터넷 연결을 보거나, 잠시 뒤 창을 다시 열어 주세요." : page == "cur" ? st.Mods : ""), 0, 8));
    if (page == "cur" && Directory.Exists(Game.Home(st.Game))) v.Children.Add(At(V(T("프로그램이 있는 곳", 14.5, "tx", true), T($"게임 폴더 안의 '{Setup.App}' 폴더입니다. 모듈과 설정, 기록도 모두 이 안에 있습니다. 새 버전도 늘 여기에 깔리니, 바로가기를 만들어 두면 계속 쓸 수 있습니다."), At(H(B("open", "폴더 열기", "b", () => Process.Start("explorer.exe", $"/select,\"{Path.Combine(Game.Home(st.Game), Setup.App + ".exe")}\""))), 0, 7)), 0, 14)); return v;
  }

  // ---- 그 밖의 쪽 ----
  UIElement RecordPage() {
    var v = V(T("기록 정리", 16, "tx", true), At(T("모드는 판마다 기록을 남깁니다. 지난 발표를 다시 볼 때와 모드가 만든 친애를 알아볼 때 쓰므로 저절로 지우지 않습니다. 끝낸 판의 것만 지우세요. 하던 판의 것을 지우면 지난 발표와 모은 인연첩이 사라집니다."), 0, 4, 0, 6)); recs = st.Ok ? Records.Plays(st.Game) : new List<Play>(); int k = 0; if (!st.Ok) return v;
    void Item(Play p, string name, UIElement head, string sub) { var c = new CheckBox { Content = V(head, T(sub)), IsChecked = pick.Contains(p.Id), IsEnabled = !st.Running, HorizontalAlignment = HorizontalAlignment.Left }; AutomationProperties.SetAutomationId(c, "r" + k++); AutomationProperties.SetName(c, name); c.Click += (o, e) => { if (c.IsChecked == true) pick.Add(p.Id); else pick.Remove(p.Id); info = err = ""; DrawNote(); DrawFoot(); }; v.Children.Add(Ruled(c)); }
    foreach (var p in recs) { var when = p.When < 0 ? "" : $"{p.When / 36}년 {p.When % 36 / 3 + 1}월까지"; int days = (int)(DateTime.Now - p.Last).TotalDays; var name = string.Join(" · ", new[] { p.Who, when }.Where(x => x != "").DefaultIfEmpty("판 " + p.Id));
      Item(p, name, W(T(name, 14.5, "tx", true), k == 0 ? At(T("가장 최근에 한 판", 13, "gold"), 10, 1) : null), $"마지막으로 한 날 {p.Last:yyyy-MM-dd}{(days > 0 ? $" ({days}일 전)" : " (오늘)")} · {Records.SizeText(p.Size)}"); }
    if (k == 0) v.Children.Add(At(T("아직 기록이 없습니다."), 0, 4)); var g = Records.Logs(st.Game);
    if (g.Count > 0) { var p = new Play { Id = "log", Size = g.Sum(f => f.Length) }; p.Files.AddRange(g.Select(f => f.FullName)); recs.Add(p); Item(p, "문제 찾기용 글", T("문제 찾기용 글", 14.5, "tx", true), $"모드가 한 일을 적어 둔 글입니다. 언제 지워도 됩니다. · {Records.SizeText(p.Size)}"); }
    pick.RemoveWhere(id => recs.All(p => p.Id != id)); return v;
  }
  UIElement ReportPage() {
    var text = new TextBox { Text = body, AcceptsReturn = true, TextWrapping = TextWrapping.Wrap, Height = see ? 62 : 88, VerticalScrollBarVisibility = ScrollBarVisibility.Auto }; AutomationProperties.SetAutomationId(text, "body"); TextBox pv = null; string Full() => Report.Text(body, st, sheets.Where(s => On(s) || st.Kind == "hand" && st.Has.Contains(s.M)).Select(s => (s.M, s.Ini, s.Val)), mods); if (about == "") about = cur.M.Name; string Head() => $"[{kind}] {about}: {title.Trim()}"; text.TextChanged += (o, e) => { body = text.Text; if (pv != null) pv.Text = Full(); };
    ButtonBase K(string k) { var b = B("k" + k, k, kind == k ? "go" : "b", () => { kind = k; msg = ""; Draw(); }); b.Padding = new Thickness(16, 3, 16, 3); return b; } ButtonBase A(int k, string name) { var b = B("a" + k, name, about == name ? "go" : "b", () => { about = name; msg = ""; Draw(); }); b.Padding = new Thickness(12, 3, 12, 3); return At(b, k == 0 ? 0 : 8); } int n = Report.Mods(st.Game).Count; var c = new CheckBox { Content = $"깔린 모드 목록도 함께 보내기 ({n}개 찾음)", IsChecked = mods }; AutomationProperties.SetAutomationId(c, "mods"); c.Click += (o, e) => { mods = c.IsChecked == true; if (pv != null) pv.Text = Full(); };
    if (see) pv = new TextBox { Text = Full(), IsReadOnly = true, TextWrapping = TextWrapping.Wrap, MaxHeight = 110, FontSize = 13, VerticalScrollBarVisibility = ScrollBarVisibility.Auto }; bool web = pack.Repo != ""; void Copy(string t) { try { Clipboard.SetDataObject(t, true); } catch (System.Runtime.InteropServices.COMException) { throw new Fail("다른 프로그램이 복사를 막고 있습니다. 잠시 뒤 다시 눌러 주세요."); } }
    return V(Two(H(K("버그"), At(K("건의"), 8)), H(sheets.Select((s, k) => (UIElement)A(k, s.M.Name)).Concat(new[] { A(sheets.Count, "설치 창") }).ToArray())), At(T("제목", 14.5, "tx"), 0, 9, 0, 2), Input("title", title, "", t => title = t), At(T(kind == "버그" ? "무엇을 하다가 어떻게 됐나요?" : "어떤 점이 이렇게 되면 좋을까요?", 14.5, "tx"), 0, 8, 0, 2), text, At(H(c, At(B("see", see ? "보낼 글 보기 ▴" : "보낼 글 보기 ▾", "more", () => { see = !see; Draw(); }), 12)), 0, 8), pv == null ? null : At(pv, 0, 7), At(T("파일 이름만 보냅니다. 폴더 위치 같은 내 컴퓨터 정보는 보내지 않습니다."), 0, 6, 0, 8),
      H(B("send", "GitHub에 올리기", "go", () => { if (title.Trim() == "") throw new Fail("제목을 먼저 적어 주세요."); var u = Report.Url(pack.Repo, Head(), Full()); if (u.Length > 2000) { Copy(Full()); u = Report.Url(pack.Repo, Head(), null); info = "글이 길어 복사해 두었습니다. 열린 화면의 글 칸에 Ctrl+V로 붙여 주세요."; } else info = "열린 화면에서 초록색 단추를 누르면 올라갑니다."; Process.Start(u); Draw(); }, web), At(B("copy", "글 복사", "b", () => { Copy($"{Head()}\n\n{Full()}"); info = "글을 복사했습니다. 게시글 댓글 같은 곳에 붙여 주세요."; Draw(); }), 8)),
      At(T(web ? "GitHub 글쓰기 화면이 내용이 채워진 채 열립니다. 로그인이 어려우면 글을 복사해 게시글 댓글에 붙여 주세요." : "아직 GitHub 주소가 없습니다. 글을 복사해 게시글 댓글에 붙여 주세요."), 0, 8));
  }
  UIElement WordPage() { var v = V(At(T("쓰는 말", 16, "tx", true), 0, 0, 0, 4)); foreach (var w in ini.W) { var g = new Grid(); g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(118) }); g.ColumnDefinitions.Add(new ColumnDefinition()); g.Children.Add(T(w[0], 14, "gold", true)); var d = Rich(w[1], 14, "tx", false); Grid.SetColumn(d, 1); g.Children.Add(d); v.Children.Add(At(g, 0, 4, 0, 5)); } return v; }
  UIElement SourcePage() => V(T("만든 사람", 16, "tx", true), At(T("echoes", 14.5, "tx"), 0, 6, 0, 6), T("이용 조건은 MIT입니다. 누구나 쓰고, 고치고, 나눌 수 있습니다. 만든 사람 표시와 이용 조건 글(LICENSE.txt)만 함께 남겨 주세요."), At(T("출처", 16, "tx", true), 0, 18, 0, 6),
    T("•  설치 창: AI교정 모드(t3ferii)의 설치 관리자를 참고했습니다.", 14, "tx"), At(T("•  게임 구조: 대도서관 자료를 참고했습니다.", 14, "tx"), 0, 4), At(T("•  위쪽 그림: AI로 만들었습니다.", 14, "tx"), 0, 4, 0, 8), T("게임 파일과 다른 모드의 파일은 들어 있지 않습니다."));
}

static class Program {
  // 창은 늘 하나만. 받은 폴더와 게임 폴더에 프로그램이 따로 있어도, 여러 번 눌러도
  internal static readonly string Test = Environment.GetEnvironmentVariable("SAN14_MODULEPACK_TEST") ?? "", Bell = "SAN14_ModulePack_window" + (Test == "" ? "" : "_" + Txt.Hash(Encoding.UTF8.GetBytes(Test)).Substring(0, 8));  // 시험할 때는 쓰고 있는 진짜 창을 안 건드리게
  [System.Runtime.InteropServices.DllImport("user32.dll")] static extern bool AllowSetForegroundWindow(int pid);
  delegate bool Each(IntPtr h, IntPtr x); [System.Runtime.InteropServices.DllImport("user32.dll")] static extern bool EnumWindows(Each f, IntPtr x); [System.Runtime.InteropServices.DllImport("user32.dll")] static extern int GetWindowThreadProcessId(IntPtr h, out int pid);
  [System.Runtime.InteropServices.DllImport("user32.dll", CharSet = System.Runtime.InteropServices.CharSet.Unicode)] static extern int GetWindowText(IntPtr h, StringBuilder s, int n); [System.Runtime.InteropServices.DllImport("user32.dll")] static extern bool PostMessage(IntPtr h, int m, IntPtr a, IntPtr b);
  static void CloseWindow(int pid) => EnumWindows((h, x) => { GetWindowThreadProcessId(h, out var o); if (o == pid) { var s = new StringBuilder(64); GetWindowText(h, s, 64); if (s.ToString() == Setup.App) PostMessage(h, 0x10, IntPtr.Zero, IntPtr.Zero); } return true; }, IntPtr.Zero);  // 창의 X를 누른 것과 같음. CloseMainWindow는 윈도우가 붙인 보조 창을 고를 때가 있어 제목으로 찾음
  static List<Process> Older(string root) {  // 떠 있는 옛 버전의 창들
    var l = new List<Process>(); using (var me = Process.GetCurrentProcess()) foreach (var p in Process.GetProcessesByName(me.ProcessName)) {
      try { if (p.Id != me.Id && p.SessionId == me.SessionId && Folder(p) is string dir && (Test == "" ? dir.IndexOf(@"\san14_pack_test\", StringComparison.OrdinalIgnoreCase) < 0 : dir.StartsWith(Test, StringComparison.OrdinalIgnoreCase)) && Pack.Ver(Pack.Open(Path.Combine(dir, "files")).V) < Pack.Ver(Pack.Open(Path.Combine(root, "files")).V)) { l.Add(p); continue; } } catch (Exception e) when (e is System.ComponentModel.Win32Exception || e is InvalidOperationException || e is IOException || e is UnauthorizedAccessException || e is Fail) { }
      p.Dispose();
    }
    return l;
  }
  static readonly Dictionary<string, int> left = new Dictionary<string, int>(StringComparer.OrdinalIgnoreCase);  // 옛 창이 열렸던 폴더와 바꿔 보려고 한 횟수
  static void Left(string dir) { if (!string.IsNullOrEmpty(dir) && !left.ContainsKey(dir)) left[dir] = 0; }
  internal static void Renew(string root) { foreach (var d in left.Keys.ToList()) if (left[d] < 5) left[d] = Setup.Renew(d, root) ? 99 : left[d] + 1; }
  static string Folder(Process p) => Path.GetDirectoryName(p.MainModule.FileName);
  static bool Alone(string root) {  // 먼저 떠 있는 옛 버전의 창은 닫고 이 창을 엶. 저장 안 한 것을 묻고 있으면 답할 때까지 기다림
    foreach (var p in Older(root)) using (p) try {
      var dir = Folder(p); Left(dir); AllowSetForegroundWindow(p.Id); CloseWindow(p.Id); if (p.WaitForExit(2000)) continue;
      foreach (var n in new[] { Bell, "SAN14_ModulePack_" + Txt.Hash(Encoding.UTF8.GetBytes(dir.ToLowerInvariant())).Substring(0, 16) }) if (EventWaitHandle.TryOpenExisting(n, out var h)) using (h) h.Set();  // 둘째는 1.2까지의 창이 쓰던 이름
      if (!p.WaitForExit(120000)) return false;
    } catch (Exception e) when (e is System.ComponentModel.Win32Exception || e is InvalidOperationException || e is UnauthorizedAccessException) { }
    return true;
  }
  internal static bool CloseOlder(string root) {  // 이 창이 떠 있는데 '하나만'을 모르는 옛 창(1.2까지)을 또 연 경우. 하나라도 닫혔으면 true
    bool gone = false; foreach (var p in Older(root)) using (p) try { var dir = Folder(p); left.Remove(dir); Left(dir); CloseWindow(p.Id); gone |= p.WaitForExit(400); } catch (Exception e) when (e is System.ComponentModel.Win32Exception || e is InvalidOperationException) { } return gone;
  }
  [STAThread] static void Main(string[] a) {
    var root = AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\'); string game = "", done = null, add = ""; Left(Environment.CurrentDirectory); try { Environment.CurrentDirectory = root; } catch (Exception) { }  // 옛 창이 이 창을 열었으면 지금 폴더가 받은 폴더. 붙들고 있지 않아야 그 폴더를 지울 수 있음
    for (int i = 0; i < a.Length; i++) { if (a[i] == "--after" && ++i < a.Length) { try { using (var p = Process.GetProcessById(int.Parse(a[i]))) { try { Left(Folder(p)); } catch (Exception e) when (e is System.ComponentModel.Win32Exception || e is InvalidOperationException) { } p.WaitForExit(8000); } } catch (ArgumentException) { } } else if (a[i] == "--done" && ++i < a.Length) done = a[i]; else if (a[i] == "--add" && ++i < a.Length) add = a[i]; else game = a[i].TrimEnd('\\'); }
    if (!File.Exists(Path.Combine(root, @"files\pack.txt"))) { MessageBox.Show("압축을 먼저 풀어 주세요. 푼 폴더 안에서 다시 열면 됩니다.\n\n이미 풀었다면 옆에 있던 files 폴더가 없어진 것입니다. 프로그램만 따로 옮기지 말고 폴더째 옮겨 주세요.", Setup.App); return; }
    bool first; EventWaitHandle one; if (!Alone(root)) return;
    try { one = new EventWaitHandle(false, EventResetMode.AutoReset, Bell, out first); } catch (UnauthorizedAccessException) { MessageBox.Show("이미 관리자 권한으로 열어 둔 창이 있습니다. 그 창을 써 주세요.", Setup.App); return; }
    using (one) {
      if (!first) { AllowSetForegroundWindow(-1); one.Set(); return; }  // 어느 폴더에서 켰든 이미 떠 있으면 그 창을 앞으로
      if (!Game.Is(game)) game = Game.Is(Path.GetDirectoryName(root)) ? Path.GetDirectoryName(root) : Game.Find(Game.SteamRoots());  // 게임 폴더 안에서 켰으면 그 게임, 아니면 스팀에서 찾음
      if (done == null && Setup.Installed(game, root) is string better) try { Process.Start(new ProcessStartInfo(better) { UseShellExecute = false }); return; } catch (Exception) { }  // 못 열면 이 창으로
      var app = new Application(); app.DispatcherUnhandledException += (o, e) => { MessageBox.Show("창에서 문제가 생겼습니다. 아래 글을 알려 주시면 고치겠습니다.\n\n" + e.Exception, Setup.App); e.Handled = true; };
      var w = new Win(game, root); w.ContentRendered += (o, e) => Renew(root); if (done != null) w.Done(done, add); ThreadPool.RegisterWaitForSingleObject(one, (s, t) => app.Dispatcher.BeginInvoke(new Action(() => { if (w.WindowState == WindowState.Minimized) w.WindowState = WindowState.Normal; w.Activate(); })), null, -1, false); app.Run(w);
    }
  }
}
}
