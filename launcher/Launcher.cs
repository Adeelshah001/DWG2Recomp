using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;

internal static class Launcher {
    internal const string Version = "0.9.7";
    internal const string XexHash = "0be3f2e797a31df5d2a231635e4dc5520da36d4b9dbc7b995cf1bd3b0fedb86b";
    internal const string EuXexHash = "2c13d410a2cf2437c0bd58c60ab7074339f88dedb7f5de0f1dbeb1004152963e";
    internal const string JpXexHash = "80bc641d1eb4735d0b2bbe286585a9adb3a70ceb24982917622c9cf0d2c47d68";
    internal static readonly string Root = AppDomain.CurrentDomain.BaseDirectory;
    internal sealed class PackageScan {
        internal string UsaPath, EuPath, JpPath;
        internal int Count;
    }
    internal static bool IsSupportedXexHash(string hash) {
        return hash == XexHash || hash == EuXexHash || hash == JpXexHash;
    }
    internal static string RegionIdForHash(string hash) {
        return hash == XexHash ? "usa" : hash == EuXexHash ? "eu" : hash == JpXexHash ? "jp" : null;
    }
    internal static bool IsHeadless() {
        return !Environment.UserInteractive || !string.IsNullOrEmpty(Environment.GetEnvironmentVariable("CI")) || !string.IsNullOrEmpty(Environment.GetEnvironmentVariable("GITHUB_ACTIONS"));
    }
    internal static string ResolvedVersion {
        get {
            try {
                string path = Path.Combine(Root, "maintenance", "release.json");
                if (!File.Exists(path)) path = Path.Combine(Root, "release.json");
                if (File.Exists(path)) {
                    var json = File.ReadAllText(path);
                    var serializer = new System.Web.Script.Serialization.JavaScriptSerializer();
                    var obj = serializer.DeserializeObject(json) as Dictionary<string, object>;
                    if (obj != null) {
                        object v;
                        if (obj.TryGetValue("version", out v)) {
                            string vs = v as string;
                            if (vs != null && UpdateService.VersionNumber(vs) >= 0) return vs;
                        }
                    }
                }
            } catch {}
            return Version;
        }
    }
    internal static string Game { get { return Path.Combine(Root, "game-data"); } }
    internal static string JpGame { get { return Path.Combine(Root, "game-data-jp"); } }
    internal static string GameDataDirForRegion(string regionId) {
        return regionId == "jp" ? JpGame : Game;
    }
    internal static bool IsJpSlot(string directory) {
        return !String.IsNullOrEmpty(directory) &&
            Path.GetFileName(Path.GetFullPath(directory).TrimEnd('\\', '/')).Equals("game-data-jp", StringComparison.OrdinalIgnoreCase);
    }
    internal static string ActiveGameDataDir() {
        int lang = 1;
        string settingsPath = Path.Combine(Root, "settings.ini");
        if (File.Exists(settingsPath)) lang = PlayerSettings.Language(PlayerSettings.Load(Root));
        if (lang == 2) {
            if (Directory.Exists(JpGame)) return JpGame;
            if (Directory.Exists(Game)) return Game;
            return JpGame;
        }
        if (Directory.Exists(Game)) return Game;
        if (Directory.Exists(JpGame)) return JpGame;
        return Game;
    }
    internal static PackageScan ScanPackageIsos(string root) {
        var scan = new PackageScan();
        string folder=Path.Combine(root,"game");if(!Directory.Exists(folder))return scan;
        if((File.GetAttributes(folder)&FileAttributes.ReparsePoint)!=0)return scan;
        string[] files=Directory.GetFiles(folder);Array.Sort(files,StringComparer.OrdinalIgnoreCase);
        int candidates=0;
        foreach(string file in files) {
            if(!Path.GetExtension(file).Equals(".iso",StringComparison.OrdinalIgnoreCase))continue;
            if(++candidates>32)return new PackageScan();
            if((File.GetAttributes(file)&FileAttributes.ReparsePoint)!=0)continue;
            string hash;
            try {using(var disc=new Disc(file)) {hash=disc.ExecutableHash();}}
            catch(Exception e){if(!(e is IOException||e is InvalidDataException||e is UnauthorizedAccessException))throw;continue;}
            string region=RegionIdForHash(hash);
            if(region==null)continue;
            scan.Count++;
            if(region=="usa"&&scan.UsaPath==null)scan.UsaPath=file;
            else if(region=="eu"&&scan.EuPath==null)scan.EuPath=file;
            else if(region=="jp"&&scan.JpPath==null)scan.JpPath=file;
        }
        return scan;
    }
    internal static string SelectPackageIso(string root,string requestedRegion,bool interactive) {
        bool unused;
        return SelectPackageIso(root,requestedRegion,interactive,out unused);
    }
    internal static string SelectPackageIso(string root,string requestedRegion,bool interactive,out bool jpOnly) {
        jpOnly=false;
        var scan=ScanPackageIsos(root);
        if(requestedRegion!=null) {
            string match=requestedRegion=="usa"?scan.UsaPath:requestedRegion=="eu"?scan.EuPath:requestedRegion=="jp"?scan.JpPath:null;
            if(match==null) throw new InvalidDataException("No "+requestedRegion.ToUpperInvariant()+" Xbox 360 ISO was found in the game folder.");
            return match;
        }
        int regions=(scan.UsaPath!=null?1:0)+(scan.EuPath!=null?1:0)+(scan.JpPath!=null?1:0);
        if(regions==0) return null;
        if(regions==1) return scan.UsaPath??scan.EuPath??scan.JpPath;
        if(!interactive) return scan.UsaPath??scan.EuPath??scan.JpPath;
        using(var dialog=new RegionSelectDialog(scan)) {
            if(dialog.ShowDialog()!=DialogResult.OK) throw new OperationCanceledException();
            return dialog.SelectedPath;
        }
    }
    internal static string FindPackageIso(string root) {
        return SelectPackageIso(root,null,false);
    }
    internal static DialogResult PickGame(OpenFileDialog picker) {
        using(var owner=new Form{TopMost=true,ShowInTaskbar=false,Opacity=0,Width=1,Height=1,StartPosition=FormStartPosition.CenterScreen}) {
            owner.Show();owner.Activate();return picker.ShowDialog(owner);
        }
    }
    internal static string Hash(string path) {
        using (var f = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read, 1024 * 1024, FileOptions.SequentialScan))
        using (var sha = SHA256.Create())
            return BitConverter.ToString(sha.ComputeHash(f)).Replace("-", "").ToLowerInvariant();
    }
    internal static string InstalledXexHash(string directory) {
        string xex = Path.Combine(directory, "default.xex");
        if (!File.Exists(xex))
            throw new InvalidDataException("This build requires an original USA, Europe, or Japan Xbox 360 release of Dynasty Warriors: Gundam 2 (Gundam Musou 2). default.xex was not found.");
        string hash = Hash(xex);
        if (!IsSupportedXexHash(hash))
            throw new InvalidDataException("This build requires an original USA, Europe, or Japan Xbox 360 release of Dynasty Warriors: Gundam 2 (Gundam Musou 2). The selected default.xex does not match.");
        return hash;
    }
    internal static void Validate(string directory) {
        ValidateAndGetXexHash(directory);
    }
    internal static string ValidateAndGetXexHash(string directory) {
        string hash = InstalledXexHash(directory);
        string folderName = Path.GetFileName(Path.GetFullPath(directory).TrimEnd('\\', '/'));
        if (folderName.Equals("game-data-jp", StringComparison.OrdinalIgnoreCase) && hash != JpXexHash)
            throw new InvalidDataException("The game-data-jp folder requires the Japan (Gundam Musou 2) release.");
        if (folderName.Equals("game-data", StringComparison.OrdinalIgnoreCase) && hash == JpXexHash)
            throw new InvalidDataException("The game-data folder requires a USA or Europe release; Japan (Gundam Musou 2) belongs in game-data-jp.");
        if (!Directory.Exists(Path.Combine(directory,"data")) || !Directory.Exists(Path.Combine(directory,"Res")))
            throw new InvalidDataException("The game data and Res folders must be present beside default.xex.");
        string[] archives = {"LINKDATA.ANS", "LINKDATA.BNS", "LINKDATA.CNS"};
        long[] lengths = hash == JpXexHash ? new long[]{646305792L, 1045538816L, 2071525376L} : new long[]{645439488L, 1591506944L, 2071525376L};
        for (int i=0; i<archives.Length; i++) {
            var archive = new FileInfo(Path.Combine(directory,"data",archives[i]));
            if(!archive.Exists || archive.Length != lengths[i])
                throw new InvalidDataException("The game archive is missing or incomplete: " + archives[i]);
        }
        return hash;
    }
    internal static string Quote(string value) {
        var b = new StringBuilder("\""); int slashes = 0;
        foreach (char c in value) {
            if (c == '\\') { slashes++; continue; }
            if (c == '"') b.Append('\\', slashes * 2 + 1).Append(c);
            else b.Append('\\', slashes).Append(c);
            slashes = 0;
        }
        return b.Append('\\', slashes * 2).Append('"').ToString();
    }
    internal static int Scale() {
        PlayerSettings.Ensure(Root);
        return PlayerSettings.Integer(Root,"graphics","resolution_scale",1,1,3);
    }
    internal static string Arguments() {
        return Arguments(ActiveGameDataDir());
    }
    internal static string Arguments(string gameDataDir) {
        string id = DateTime.UtcNow.ToString("yyyyMMdd-HHmmss") + "-" + Process.GetCurrentProcess().Id;
        int preference = Scale(),n=preference==15?1:preference;
        int width=preference==15?1920:1280*n,height=preference==15?1080:720*n;
        string logLevel = PlayerSettings.GetString(Root,"logging","level","info");
        return "--game_data_root=" + Quote(gameDataDir) + " --user_data_root=" + Quote(Path.Combine(Root,"user-data"))
            + " --cache_root=" + Quote(Path.Combine(Root,"cache"))
            + " --log_file=" + Quote(Path.Combine(Root,"logs","dwg2-"+id+".log"))
            + " --log_level=" + logLevel + " --gpu_plugin=xenos --input_backend=sdl --mnk_mode=true"
            + " --user_language=" + PlayerSettings.Language(PlayerSettings.Load(Root))
            + " --fullscreen="+(PlayerSettings.Integer(Root,"video","fullscreen",0,0,1)!=0?"true":"false")+" --dwg2_host_vsync=false --dwg2_skip_startup_logos=true"
            + " --resolution_scale=" + n + " --draw_resolution_scale_x=" + n + " --draw_resolution_scale_y=" + n
            + " --window_width=" + width + " --window_height=" + height;
    }
    internal static void CopyFolder(string source, string target, Action<string> report, CancellationToken token,SetupProgress progress=null) {
        long expected=MeasureFolder(source,token),copied=0;
        CopyFolderTree(source,target,report,token,delegate(long count) { copied+=count;if(progress!=null) progress.Report(expected==0?0:0.95*copied/expected,"Importing your game..."); });
    }
    static long MeasureFolder(string source,CancellationToken token) {
        token.ThrowIfCancellationRequested();
        if((File.GetAttributes(source)&FileAttributes.ReparsePoint)!=0) throw new IOException("Linked folders are not accepted during import.");
        long size=0;
        foreach(string file in Directory.GetFiles(source)) {
            if((File.GetAttributes(file)&FileAttributes.ReparsePoint)!=0) throw new IOException("Linked files are not accepted.");
            size=checked(size+new FileInfo(file).Length);
        }
        foreach(string dir in Directory.GetDirectories(source)) if(!Path.GetFileName(dir).Equals("$SystemUpdate",StringComparison.OrdinalIgnoreCase)) size=checked(size+MeasureFolder(dir,token));
        return size;
    }
    static void CopyFolderTree(string source,string target,Action<string> report,CancellationToken token,Action<long> copied) {
        if ((File.GetAttributes(source) & FileAttributes.ReparsePoint) != 0)
            throw new IOException("Linked folders are not accepted during import.");
        Directory.CreateDirectory(target);
        foreach (string file in Directory.GetFiles(source)) {
            token.ThrowIfCancellationRequested();
            if ((File.GetAttributes(file) & FileAttributes.ReparsePoint) != 0) throw new IOException("Linked files are not accepted.");
            report("Importing your game...");
            using (var input = File.OpenRead(file)) using (var output = new FileStream(Path.Combine(target,Path.GetFileName(file)),FileMode.CreateNew))
                Copy(input,output,input.Length,token,copied);
        }
        foreach (string dir in Directory.GetDirectories(source)) {
            if (Path.GetFileName(dir).Equals("$SystemUpdate",StringComparison.OrdinalIgnoreCase)) continue;
            CopyFolderTree(dir,Path.Combine(target,Path.GetFileName(dir)),report,token,copied);
        }
    }
    internal static void Copy(Stream input, Stream output, long bytes, CancellationToken token, Action<long> copied = null, byte[] buffer = null) {
        if (buffer == null) buffer = new byte[1024 * 1024];
        while (bytes > 0) {
            token.ThrowIfCancellationRequested();
            int count = input.Read(buffer,0,(int)Math.Min(bytes,buffer.Length));
            if (count == 0) throw new EndOfStreamException("The game image is truncated.");
            output.Write(buffer,0,count); bytes -= count;if(copied!=null) copied(count);
        }
    }
    static bool MatchesExpectedRegion(string detectedRegion, string expectedRegion) {
        if (expectedRegion == null) return true;
        if (expectedRegion == "western") return detectedRegion == "usa" || detectedRegion == "eu";
        return detectedRegion == expectedRegion;
    }
    static string RegionMismatchMessage(string expectedRegion) {
        if (expectedRegion == "western")
            return "You selected a Japan (Gundam Musou 2) game image, but [USA/EU] Dynasty Warriors: Gundam 2 was chosen. Run DWG2R.exe again and choose [JAP], or select a USA or Europe ISO or default.xex.";
        if (expectedRegion == "jp")
            return "The selected game does not match the Japan (Gundam Musou 2) edition.";
        return "The selected game does not match --region " + expectedRegion + ".";
    }
    internal static string ResolveEditionImport(PackageScan scan, string chosenEdition, Func<string, string> pickManualFile) {
        bool isJp = String.Equals(chosenEdition, "jp", StringComparison.OrdinalIgnoreCase);
        string path = isJp ? scan.JpPath : (scan.UsaPath ?? scan.EuPath);
        if (path == null) {
            if (pickManualFile == null) return null;
            string title = isJp
                ? "Select your Japan Gundam Musou 2 ISO or default.xex"
                : "Select your USA/EU Dynasty Warriors: Gundam 2 ISO or default.xex";
            path = pickManualFile(title);
            if (path == null) return null;
        }
        string detected = DetectSourceRegion(path);
        if (isJp && detected != "jp")
            throw new InvalidDataException("You selected a USA/EU Dynasty Warriors: Gundam 2 game image, but [JAP] Gundam Musou 2 was chosen. Run DWG2R.exe again and choose [USA/EU], or select a Japan ISO or default.xex.");
        if (!isJp && detected == "jp")
            throw new InvalidDataException("You selected a Japan (Gundam Musou 2) game image, but [USA/EU] Dynasty Warriors: Gundam 2 was chosen. Run DWG2R.exe again and choose [JAP], or select a USA or Europe ISO or default.xex.");
        return path;
    }
    internal static string DetectSourceRegion(string source) {
        string hash;
        if (Path.GetExtension(source).Equals(".iso", StringComparison.OrdinalIgnoreCase)) {
            using (var disc = new Disc(source)) hash = disc.ExecutableHash();
        } else {
            if (!Path.GetFileName(source).Equals("default.xex", StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException("Choose an ISO or default.xex with its original game folders.");
            hash = InstalledXexHash(Path.GetDirectoryName(source));
        }
        string region = RegionIdForHash(hash);
        if (region == null)
            throw new InvalidDataException("This build requires an original USA, Europe, or Japan Xbox 360 release of Dynasty Warriors: Gundam 2 (Gundam Musou 2).");
        return region;
    }
    internal static string Import(string source, Action<string> report, CancellationToken token,SetupProgress progress=null,string expectedRegion=null) {
        string detectedRegion = DetectSourceRegion(source);
        if (!MatchesExpectedRegion(detectedRegion, expectedRegion))
            throw new InvalidDataException(RegionMismatchMessage(expectedRegion));
        string targetDir = GameDataDirForRegion(detectedRegion);
        string targetName = Path.GetFileName(targetDir);
        if (Directory.Exists(targetDir)) throw new IOException(targetName + " already exists. Your existing installation has been preserved.");
        string staging = Path.Combine(Root, targetName + ".import-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(staging);
        try {
            if (Path.GetExtension(source).Equals(".iso",StringComparison.OrdinalIgnoreCase)) {
                using (var disc = new Disc(source)) disc.Extract(staging,report,token,progress);
            } else {
                if (!Path.GetFileName(source).Equals("default.xex",StringComparison.OrdinalIgnoreCase))
                    throw new InvalidDataException("Choose an ISO or default.xex with its original game folders.");
                string from = Path.GetFullPath(Path.GetDirectoryName(source)).TrimEnd('\\')+"\\";
                if (Path.GetFullPath(staging).StartsWith(from,StringComparison.OrdinalIgnoreCase))
                    throw new IOException("Choose the original extracted game folder outside this launcher folder.");
                Validate(from); CopyFolder(from,staging,report,token,progress);
            }
            if(progress!=null) progress.Report(0.96,"Checking imported game files...");
            Validate(staging);
            if(RegionIdForHash(InstalledXexHash(staging))!=detectedRegion)
                throw new InvalidDataException("The imported game region changed unexpectedly.");
            if(!MatchesExpectedRegion(detectedRegion, expectedRegion))
                throw new InvalidDataException(RegionMismatchMessage(expectedRegion));
            token.ThrowIfCancellationRequested();
            Directory.Move(staging,targetDir);
            if(progress!=null) progress.Report(1,"Game import complete.");
            return detectedRegion;
        } finally { if (Directory.Exists(staging)) Directory.Delete(staging,true); }
    }
    static bool SamePath(string a, string b) {
        return !String.IsNullOrEmpty(a) && !String.IsNullOrEmpty(b) &&
            String.Equals(Path.GetFullPath(a).TrimEnd('\\', '/'), Path.GetFullPath(b).TrimEnd('\\', '/'), StringComparison.OrdinalIgnoreCase);
    }
    static void WriteInstalledMarker(string knownDir = null, string knownXexHash = null) {
        var lines = new List<string> { ResolvedVersion };
        if (Directory.Exists(Game) && File.Exists(Path.Combine(Game, "default.xex")))
            lines.Add((knownXexHash != null && SamePath(knownDir, Game)) ? knownXexHash : InstalledXexHash(Game));
        if (Directory.Exists(JpGame) && File.Exists(Path.Combine(JpGame, "default.xex")))
            lines.Add((knownXexHash != null && SamePath(knownDir, JpGame)) ? knownXexHash : InstalledXexHash(JpGame));
        string markerPath = Path.Combine(Root, "installed.txt");
        if (File.Exists(markerPath)) {
            string[] existing = File.ReadAllLines(markerPath);
            if (existing.Length == lines.Count) {
                bool same = true;
                for (int i = 0; i < existing.Length; i++) {
                    if (existing[i] != lines[i]) { same = false; break; }
                }
                if (same) return;
            }
        }
        File.WriteAllLines(markerPath, lines.ToArray());
    }
    internal static void EnsureExecutable(Action<string> report,SetupProgress progress=null) {
        EnsureExecutable(ActiveGameDataDir(),report,progress);
    }
    internal static void EnsureExecutable(string gameDataDir,Action<string> report,SetupProgress progress=null,string knownXexHash=null,bool skipReadyCheck=false) {
        string xexHash = knownXexHash ?? InstalledXexHash(gameDataDir);
        bool isJp = (xexHash == JpXexHash);
        if (!skipReadyCheck && !PortableBuild.Ready(gameDataDir, xexHash)) PortableBuild.Prepare(gameDataDir,report,progress);
        string exeName = isJp ? "dwg2-jp.exe" : "dwg2.exe";
        foreach (string file in new string[]{exeName,"rexruntime.dll","rexgpu-xenos.dll","libc++.dll","libunwind.dll","libwinpthread-1.dll"})
            if(!File.Exists(Path.Combine(Root,"bin",file))) throw new FileNotFoundException("Missing runtime file: "+file);
        WriteInstalledMarker(gameDataDir, xexHash);
    }
    static void RunSetup(Action<SetupProgress,CancellationToken> work,bool cancellable,bool interactive) {
        if(interactive) Progress.Run(work,cancellable);
        else work(new SetupProgress(delegate{}),CancellationToken.None);
    }
    internal static string ResolveActiveSlot(bool allowAutoImport,bool interactive) {
        PlayerSettings.Ensure(Root);
        int lang = PlayerSettings.Language(PlayerSettings.Load(Root));
        bool wantsJp = (lang == 2);
        string desiredDir = wantsJp ? JpGame : Game;
        string fallbackDir = wantsJp ? Game : JpGame;
        if (!Directory.Exists(desiredDir)) {
            if (allowAutoImport) {
                var scan = ScanPackageIsos(Root);
                string candidateIso = wantsJp ? scan.JpPath : (scan.UsaPath ?? scan.EuPath);
                if (candidateIso != null) {
                    string expected = wantsJp ? "jp" : null;
                    RunSetup(delegate(SetupProgress progress,CancellationToken token) {
                        Import(candidateIso,progress.ReportText,token,progress.Range(0,0.25),expected);
                        token.ThrowIfCancellationRequested();
                        progress.DisableCancellation();
                        progress.Report(0.25,"Checking your installation...");
                        Validate(desiredDir);
                        EnsureExecutable(desiredDir,progress.ReportText,progress.Range(0.25,0.99));
                        progress.Report(0.99,"Finishing setup...");
                    },true,interactive);
                    return desiredDir;
                }
            }
            if (Directory.Exists(fallbackDir)) return fallbackDir;
            throw new InvalidDataException("No installed game data was found in game-data or game-data-jp.");
        }
        return desiredDir;
    }
    static void ConfigureLaunchInfo(ProcessStartInfo info, string activeDir) {
        bool isJp = IsJpSlot(activeDir);
        info.FileName = Path.Combine(Root, "bin", isJp ? "dwg2-jp.exe" : "dwg2.exe");
        info.WorkingDirectory = Path.Combine(Root, "bin");
        info.EnvironmentVariables["DWG2_GAME_DATA_ROOT"] = activeDir;
        info.Arguments = Arguments(activeDir);
    }
    internal static void PrepareLaunchTarget(ProcessStartInfo info) {
        string activeDir = ResolveActiveSlot(true,!IsHeadless());
        string xexHash = ValidateAndGetXexHash(activeDir);
        if (!PortableBuild.Ready(activeDir, xexHash)) {
            RunSetup(delegate(SetupProgress progress,CancellationToken token) {
                progress.Report(0.25,"Checking your installation...");
                PortableBuild.Prepare(activeDir, progress.ReportText, progress.Range(0.25,0.99));
                EnsureExecutable(activeDir,progress.ReportText,null,xexHash,true);
                progress.Report(0.99,"Finishing setup...");
            },false,!IsHeadless());
        } else {
            EnsureExecutable(activeDir,delegate(string text){},null,xexHash,true);
        }
        ConfigureLaunchInfo(info, activeDir);
    }
    [STAThread] private static int Main(string[] args) {
        Application.EnableVisualStyles(); Application.SetCompatibleTextRenderingDefault(false);
        bool dry=false, validate=false, noLaunch=false, showVersion=false, showHelp=false; string import=null, region=null;
        try {
            for(int i=0;i<args.Length;i++) {
                if(args[i]=="--dry-run") dry=true;
                else if(args[i]=="--validate") validate=true;
                else if(args[i]=="--no-launch") noLaunch=true;
                else if(args[i]=="--version") showVersion=true;
                else if(args[i]=="--help" || args[i]=="-h") showHelp=true;
                else if(args[i]=="--import" && i+1<args.Length) import=args[++i];
                else if(args[i]=="--region" && i+1<args.Length) region=args[++i].ToLowerInvariant();
                else throw new ArgumentException("Unknown option: "+args[i]);
            }
            if(region!=null && region!="usa" && region!="eu" && region!="jp")
                throw new ArgumentException("Unknown region: "+region+" (expected usa, eu, or jp)");
            if(showVersion) { Console.WriteLine(ResolvedVersion); return 0; }
            if(showHelp) { Console.WriteLine("DWG2R "+ResolvedVersion+"\nUsage: DWG2R.exe [--version] [--help] [--dry-run] [--validate] [--no-launch] [--region <usa|eu|jp>] [--import <path>]"); return 0; }
            if(dry) { File.WriteAllText(Path.Combine(Root,"launch-preview.txt"),Arguments()); return 0; }
            bool created;
            using(var mutex=new Mutex(true,"Local\\DWG2-Launcher-"+BitConverter.ToString(SHA256.Create().ComputeHash(Encoding.UTF8.GetBytes(Path.GetFullPath(Root).ToLowerInvariant()))).Replace("-",""),out created)) {
                if(!created) throw new InvalidOperationException("The launcher or game is already running from this folder.");
                bool hadSettings = File.Exists(Path.Combine(Root,"settings.ini"));
                if(hadSettings) PlayerSettings.Ensure(Root);
                Directory.CreateDirectory(Path.Combine(Root,"logs"));
                if(validate) {
                    bool hasWestern=Directory.Exists(Game),hasJp=Directory.Exists(JpGame);
                    if(!hasWestern && !hasJp) throw new InvalidDataException("No installed game data was found in game-data or game-data-jp.");
                    if(hasWestern) Validate(Game);
                    if(hasJp) Validate(JpGame);
                    return 0;
                }
                bool headless=IsHeadless();
                bool anyInstalled=Directory.Exists(Game) || Directory.Exists(JpGame);
                string explicitSlot=region!=null?GameDataDirForRegion(region):null;
                bool needsImport=import!=null || !anyInstalled || (explicitSlot!=null && !Directory.Exists(explicitSlot));
                string expectedImportRegion=region;
                int chosenUiLang=1;
                if(needsImport && import==null) {
                    if(!anyInstalled && !headless && region==null) {
                        var scan=ScanPackageIsos(Root);
                        string chosenEdition;
                        using(var dialog=new EditionSelectDialog(scan)) {
                            if(dialog.ShowDialog()!=DialogResult.OK) return 0;
                            chosenEdition=dialog.SelectedEdition;
                            chosenUiLang=dialog.SelectedLanguage;
                        }
                        expectedImportRegion=chosenEdition=="jp"?"jp":"western";
                        import=ResolveEditionImport(scan,chosenEdition,delegate(string title) {
                            using(var picker=new OpenFileDialog()) {
                                picker.Title=title;
                                picker.Filter="Xbox 360 game image|*.iso;default.xex|ISO image|*.iso|Extracted game|default.xex";
                                return PickGame(picker)==DialogResult.OK?picker.FileName:null;
                            }
                        });
                        if(import==null) return 0;
                    } else {
                        import=SelectPackageIso(Root,region,!headless);
                        if(import==null) {
                            if(headless) throw new InvalidDataException("No supported USA, Europe, or Japan game image was found in the game folder. Pass --import <path> in headless mode.");
                            using(var picker=new OpenFileDialog()) {
                                picker.Title=region=="jp"?"Select your Japan Gundam Musou 2 ISO or default.xex":"Import your Dynasty Warriors: Gundam 2 / Gundam Musou 2 game";
                                picker.Filter="Xbox 360 game image|*.iso;default.xex|ISO image|*.iso|Extracted game|default.xex";
                                if(PickGame(picker)!=DialogResult.OK) return 0;
                                import=picker.FileName;
                            }
                        }
                    }
                }
                string launchSlot;
                if(needsImport) {
                    bool firstInstall = !anyInstalled && !File.Exists(Path.Combine(Root, "installed.txt"));
                    string targetRegion=DetectSourceRegion(import);
                    if(!MatchesExpectedRegion(targetRegion,expectedImportRegion))
                        throw new InvalidDataException(RegionMismatchMessage(expectedImportRegion));
                    string targetSlot=GameDataDirForRegion(targetRegion);
                    RunSetup(delegate(SetupProgress progress,CancellationToken token) {
                        Import(import,progress.ReportText,token,progress.Range(0,0.25),expectedImportRegion);
                        token.ThrowIfCancellationRequested();
                        progress.DisableCancellation();
                        progress.Report(0.25,"Checking your installation...");
                        string xexHash=ValidateAndGetXexHash(targetSlot);
                        EnsureExecutable(targetSlot,progress.ReportText,progress.Range(0.25,0.99),xexHash);
                        progress.Report(0.99,"Finishing setup...");
                    },true,!headless);
                    if(!hadSettings || !anyInstalled) PlayerSettings.ApplyInitialRegionDefaults(Root,targetRegion,chosenUiLang);
                    if(firstInstall) DesktopShortcut.TryEnsure(Root);
                    launchSlot=targetSlot;
                } else {
                    if(!hadSettings) {
                        string initialRegion=Directory.Exists(Game)?RegionIdForHash(InstalledXexHash(Game)):"jp";
                        PlayerSettings.ApplyInitialRegionDefaults(Root,initialRegion);
                    }
                    string activeSlot=explicitSlot!=null?explicitSlot:ResolveActiveSlot(true,!headless);
                    string xexHash=ValidateAndGetXexHash(activeSlot);
                    if(explicitSlot!=null && RegionIdForHash(xexHash)!=region)
                        throw new InvalidDataException("Installed "+Path.GetFileName(explicitSlot)+" does not match --region "+region+".");
                    if(!PortableBuild.Ready(activeSlot,xexHash)) {
                        RunSetup(delegate(SetupProgress progress,CancellationToken token) {
                            progress.Report(0.25,"Checking your installation...");
                            PortableBuild.Prepare(activeSlot,progress.ReportText,progress.Range(0.25,0.99));
                            EnsureExecutable(activeSlot,progress.ReportText,null,xexHash,true);
                            progress.Report(0.99,"Finishing setup...");
                        },false,!headless);
                    } else {
                        EnsureExecutable(activeSlot,delegate(string text){},null,xexHash,true);
                    }
                    launchSlot=activeSlot;
                }
                if(noLaunch) return 0;
                var info=new ProcessStartInfo {
                    UseShellExecute=false,WorkingDirectory=Path.Combine(Root,"bin"),CreateNoWindow=true,
                    RedirectStandardOutput=true,RedirectStandardError=true
                };
                ConfigureLaunchInfo(info,launchSlot);
                bool firstLaunch=true;
                using(var log=new StreamWriter(Path.Combine(Root,"logs","last-console.log"),false,Encoding.UTF8))
                    GameSession.Run(info,log,null,delegate(ProcessStartInfo launchInfo) {
                        if(firstLaunch) { firstLaunch=false;return; }
                        PrepareLaunchTarget(launchInfo);
                    });
            }
            return 0;
        } catch(OperationCanceledException) { return 0; }
        catch(Exception e) {
            bool headless = IsHeadless();
            Console.Error.WriteLine(e.Message);
            try { File.WriteAllText(Path.Combine(Root,"launcher-error.txt"),e.ToString()); } catch {}
            if(!headless && !validate && !noLaunch && !dry && !showVersion && !showHelp && !(e is ArgumentException)) using(var owner=new Form{TopMost=true,ShowInTaskbar=false,Opacity=0,Width=1,Height=1}){owner.Show();owner.Activate();MessageBox.Show(owner,e.Message,"DWG2 Setup",MessageBoxButtons.OK,MessageBoxIcon.Error);}
            return 1;
        }
    }
}

// Bounded read-only XDVDFS reader. Full-disc and game-partition Xbox 360 images.
internal sealed class Disc : IDisposable {
    readonly FileStream file; readonly BinaryReader reader; long partition;
    uint rootSector,rootLength; int files;long total,copied;
    readonly HashSet<long> directories=new HashSet<long>();
    internal Disc(string path) {
        file=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read,4*1024*1024,FileOptions.SequentialScan);reader=new BinaryReader(file);
        try {
            bool found=false;
            foreach(long offset in new long[]{0,0xFD90000,0x2080000,0x18300000}) {
                if(offset+0x10000+36>file.Length) continue;
                file.Position=offset+0x10000;
                if(Encoding.ASCII.GetString(reader.ReadBytes(20))!="MICROSOFT*XBOX*MEDIA") continue;
                partition=offset;rootSector=reader.ReadUInt32();rootLength=reader.ReadUInt32();found=true;break;
            }
            if(!found) throw new InvalidDataException("No supported Xbox game filesystem was found in this ISO.");
        } catch { Dispose();throw; }
    }
    byte[] Read(long offset,int count) {
        if(offset<0 || count<0 || offset>file.Length-count) throw new InvalidDataException("The ISO contains an out-of-range entry.");
        file.Position=offset;byte[] data=reader.ReadBytes(count);if(data.Length!=count) throw new EndOfStreamException();return data;
    }
    internal string ExecutableHash() {
        if(rootLength==0||rootLength>16*1024*1024)return null;
        byte[] table=Read(partition+(long)rootSector*2048,(int)rootLength);
        var pending=new Stack<int>();var visited=new HashSet<int>();pending.Push(0);string hash=null;
        while(pending.Count>0) {
            int pos=pending.Pop();if(!visited.Add(pos)||pos<0||pos+14>table.Length)throw new InvalidDataException("Invalid ISO root directory.");
            ushort left=BitConverter.ToUInt16(table,pos),right=BitConverter.ToUInt16(table,pos+2);
            uint sector=BitConverter.ToUInt32(table,pos+4);uint length=BitConverter.ToUInt32(table,pos+8);
            int attr=table[pos+12],count=table[pos+13];if(count==0||pos+14+count>table.Length)throw new InvalidDataException("Invalid ISO root name.");
            if(left!=0)pending.Push(left*4);if(right!=0)pending.Push(right*4);
            if((attr&0x10)!=0||!Encoding.ASCII.GetString(table,pos+14,count).Equals("default.xex",StringComparison.OrdinalIgnoreCase))continue;
            if(hash!=null||length==0||length>64*1024*1024)return null;
            byte[] data=Read(partition+(long)sector*2048,(int)length);
            using(var sha=SHA256.Create())hash=BitConverter.ToString(sha.ComputeHash(data)).Replace("-","").ToLowerInvariant();
        }
        return hash;
    }
    internal bool HasSupportedExecutable() {
        return Launcher.IsSupportedXexHash(ExecutableHash());
    }
    internal void Extract(string destination,Action<string> report,CancellationToken token,SetupProgress progress=null) {
        if(progress!=null) progress.Report(0,"Inspecting your game image...");
        DirectoryTree(rootSector,rootLength,destination,0,report,token,false,0,null,null);
        long expected=total;files=0;total=0;directories.Clear();
        byte[] copyBuffer=new byte[4*1024*1024];
        DirectoryTree(rootSector,rootLength,destination,0,report,token,true,expected,progress,copyBuffer);
    }
    void DirectoryTree(uint sector,uint length,string destination,int depth,Action<string> report,CancellationToken token,bool extract,long expected,SetupProgress progress,byte[] copyBuffer) {
        if(length==0) return;
        long offset=partition+(long)sector*2048;
        if(depth>32 || length>16*1024*1024 || !directories.Add(offset)) throw new InvalidDataException("Invalid directory tree in ISO.");
        byte[] table=Read(offset,(int)length);var pending=new Stack<int>();var visited=new HashSet<int>();pending.Push(0);
        if(extract) Directory.CreateDirectory(destination);
        while(pending.Count>0) {
            token.ThrowIfCancellationRequested();int pos=pending.Pop();
            if(!visited.Add(pos) || pos<0 || pos+14>table.Length) throw new InvalidDataException("Invalid directory node.");
            ushort left=BitConverter.ToUInt16(table,pos),right=BitConverter.ToUInt16(table,pos+2);
            uint entrySector=BitConverter.ToUInt32(table,pos+4),size=BitConverter.ToUInt32(table,pos+8);
            int attr=table[pos+12],nameLength=table[pos+13];
            if(nameLength==0 || pos+14+nameLength>table.Length) throw new InvalidDataException("Invalid ISO filename.");
            string name=Encoding.ASCII.GetString(table,pos+14,nameLength);
            if(name=="." || name==".." || name.IndexOfAny(Path.GetInvalidFileNameChars())>=0 || name.EndsWith(".") || name.EndsWith(" ")) throw new InvalidDataException("Unsafe ISO filename.");
            string target=Path.Combine(destination,name);
            if(left!=0) pending.Push(left*4);if(right!=0) pending.Push(right*4);
            if(name.Equals("$SystemUpdate",StringComparison.OrdinalIgnoreCase)) continue;
            if((attr&0x10)!=0) DirectoryTree(entrySector,size,target,depth+1,report,token,extract,expected,progress,copyBuffer);
            else {
                if(++files>100000 || (total+=size)>32L*1024*1024*1024) throw new InvalidDataException("Unreasonable ISO content size.");
                long start=partition+(long)entrySector*2048;
                if(start>file.Length-size) throw new InvalidDataException("Truncated file in ISO.");
                if(extract) {
                    report("Importing your game...");file.Position=start;
                    using(var output=new FileStream(target,FileMode.CreateNew,FileAccess.Write,FileShare.None,4*1024*1024)) {
                        Launcher.Copy(file,output,size,token,delegate(long count) {
                            copied+=count;if(progress!=null) progress.Report(expected==0?0:0.95*copied/expected,"Importing your game...");
                        },copyBuffer);
                    }
                }
            }
        }
    }
    public void Dispose() { reader.Dispose();file.Dispose(); }
}

internal sealed class RegionSelectDialog : Form {
    internal string SelectedPath { get; private set; }
    internal RegionSelectDialog(Launcher.PackageScan scan) {
        Text = "Dynasty Warriors: Gundam 2 — Select Region";
        AutoScaleDimensions = new SizeF(96, 96);
        AutoScaleMode = AutoScaleMode.Dpi;
        StartPosition = FormStartPosition.CenterScreen;
        FormBorderStyle = FormBorderStyle.FixedDialog;
        MaximizeBox = false;
        MinimizeBox = false;
        TopMost = true;
        BackColor = Color.FromArgb(13, 27, 44);
        ForeColor = Color.FromArgb(241, 245, 250);
        Font = new Font("Segoe UI", 10);

        Controls.Add(new Label {
            Text = "DYNASTY WARRIORS: GUNDAM 2",
            Location = new Point(24, 20),
            Size = new Size(512, 24),
            Font = new Font("Segoe UI", 11, FontStyle.Bold),
            ForeColor = Color.FromArgb(230, 184, 92)
        });
        Controls.Add(new Label {
            Text = "Multiple game discs were found. Choose which region to install:",
            Location = new Point(24, 52),
            Size = new Size(512, 24)
        });

        int y = 86;
        RadioButton usa = null, eu = null, jp = null;
        SelectedPath = scan.UsaPath ?? scan.EuPath ?? scan.JpPath;
        if (scan.UsaPath != null) {
            usa = new RadioButton {
                Text = "USA (Dynasty Warriors: Gundam 2)",
                Location = new Point(28, y),
                Size = new Size(504, 26),
                Checked = true
            };
            usa.CheckedChanged += delegate { if (usa.Checked) SelectedPath = scan.UsaPath; };
            Controls.Add(usa);
            y += 30;
        }
        if (scan.EuPath != null) {
            eu = new RadioButton {
                Text = "Europe (Dynasty Warriors: Gundam 2)",
                Location = new Point(28, y),
                Size = new Size(504, 26),
                Checked = usa == null
            };
            eu.CheckedChanged += delegate { if (eu.Checked) SelectedPath = scan.EuPath; };
            Controls.Add(eu);
            y += 30;
        }
        if (scan.JpPath != null) {
            jp = new RadioButton {
                Text = "Japan (Gundam Musou 2)",
                Location = new Point(28, y),
                Size = new Size(504, 26),
                Checked = usa == null && eu == null
            };
            jp.CheckedChanged += delegate { if (jp.Checked) SelectedPath = scan.JpPath; };
            Controls.Add(jp);
            y += 30;
        }

        y += 10;
        var install = new Button {
            Text = "Install",
            DialogResult = DialogResult.OK,
            Location = new Point(316, y),
            Size = new Size(104, 34),
            BackColor = Color.FromArgb(200, 160, 55),
            ForeColor = Color.Black,
            FlatStyle = FlatStyle.Flat
        };
        var cancel = new Button {
            Text = "Cancel",
            DialogResult = DialogResult.Cancel,
            Location = new Point(432, y),
            Size = new Size(104, 34)
        };
        install.Click += delegate { SelectedPath = (usa != null && usa.Checked) ? scan.UsaPath : (eu != null && eu.Checked) ? scan.EuPath : scan.JpPath; };
        Controls.Add(install);
        Controls.Add(cancel);
        AcceptButton = install;
        CancelButton = cancel;
        ClientSize = new Size(560, y + 54);
    }
}

[StructLayout(LayoutKind.Sequential)]
internal struct XInputGamepad {
    public ushort wButtons;
    public byte bLeftTrigger;
    public byte bRightTrigger;
    public short sThumbLX;
    public short sThumbLY;
    public short sThumbRX;
    public short sThumbRY;
}

[StructLayout(LayoutKind.Sequential)]
internal struct XInputState {
    public uint dwPacketNumber;
    public XInputGamepad Gamepad;
}

internal enum EditionInputAction { None, Switch, Confirm, Cancel, PrevLanguage, NextLanguage }

internal sealed class XInputPoller {
    internal const ushort DpadMask = 0x000F;
    internal const ushort ButtonLB = 0x0100;
    internal const ushort ButtonRB = 0x0200;
    internal const ushort ButtonA = 0x1000;
    internal const ushort ButtonB = 0x2000;
    internal const int StickThreshold = 16000;

    delegate int GetStateFn(int userIndex, out XInputState state);
    [DllImport("xinput1_4.dll", EntryPoint = "XInputGetState")] static extern int XInputGetState14(int userIndex, out XInputState state);
    [DllImport("xinput1_3.dll", EntryPoint = "XInputGetState")] static extern int XInputGetState13(int userIndex, out XInputState state);
    [DllImport("xinput9_1_0.dll", EntryPoint = "XInputGetState")] static extern int XInputGetState910(int userIndex, out XInputState state);

    static readonly GetStateFn getState = ProbeBackend();
    static GetStateFn ProbeBackend() {
        foreach (GetStateFn candidate in new GetStateFn[] { XInputGetState14, XInputGetState13, XInputGetState910 }) {
            try {
                XInputState s;
                candidate(0, out s);
                return candidate;
            } catch (DllNotFoundException) {}
            catch (EntryPointNotFoundException) {}
        }
        return null;
    }

    bool navArmed, aArmed, bArmed, lbArmed, rbArmed;

    internal EditionInputAction Step(XInputGamepad[] pads, bool focused) {
        if (!focused) {
            navArmed = false;
            aArmed = false;
            bArmed = false;
            lbArmed = false;
            rbArmed = false;
            return EditionInputAction.None;
        }
        bool navNow = false, aNow = false, bNow = false, lbNow = false, rbNow = false;
        if (pads != null) {
            for (int i = 0; i < pads.Length; i++) {
                XInputGamepad p = pads[i];
                if ((p.wButtons & DpadMask) != 0 || Math.Abs((int)p.sThumbLX) > StickThreshold || Math.Abs((int)p.sThumbLY) > StickThreshold)
                    navNow = true;
                if ((p.wButtons & ButtonA) != 0) aNow = true;
                if ((p.wButtons & ButtonB) != 0) bNow = true;
                if ((p.wButtons & ButtonLB) != 0) lbNow = true;
                if ((p.wButtons & ButtonRB) != 0) rbNow = true;
            }
        }
        if (!bNow) bArmed = true;
        else if (bArmed) { bArmed = false; return EditionInputAction.Cancel; }

        if (!aNow) aArmed = true;
        else if (aArmed) { aArmed = false; return EditionInputAction.Confirm; }

        if (!lbNow) lbArmed = true;
        else if (lbArmed) { lbArmed = false; return EditionInputAction.PrevLanguage; }

        if (!rbNow) rbArmed = true;
        else if (rbArmed) { rbArmed = false; return EditionInputAction.NextLanguage; }

        if (!navNow) navArmed = true;
        else if (navArmed) { navArmed = false; return EditionInputAction.Switch; }

        return EditionInputAction.None;
    }

    internal EditionInputAction Poll(bool focused) {
        if (getState == null || !focused) return Step(null, false);
        var connected = new List<XInputGamepad>(4);
        for (int i = 0; i < 4; i++) {
            XInputState state;
            if (getState(i, out state) == 0) connected.Add(state.Gamepad);
        }
        return Step(connected.ToArray(), focused);
    }
}

internal sealed class EditionSelectDialog : Form {
    internal sealed class LocalePack {
        internal int Id;
        internal string Name, WindowTitle, Subtitle, WesternSub, JpSub, WesternNotice, JpNotice;
        internal string StatusBoth, StatusUsa, StatusEu, StatusJp, StatusNone, InstallText, CancelText, HintText;
    }

    internal static readonly LocalePack[] Locales = {
        new LocalePack {
            Id = 1, Name = "English",
            WindowTitle = "Dynasty Warriors: Gundam 2 - Choose Edition",
            Subtitle = "Choose an edition to install:",
            WesternSub = "Multi-language text and Dual Audio support",
            JpSub = "Original Japanese edition with separate saves",
            WesternNotice = "Choose USA/EU for English, French, German, Italian, and Spanish text, plus Dual Audio (English and Japanese voices and movies when a Japan ISO is in the game folder).",
            JpNotice = "Launches Gundam Musou 2 with Japanese text, voices, and movies. Save files are separate from Dynasty Warriors: Gundam 2.",
            StatusBoth = "USA and Europe ISOs found in the game folder (USA selected by default).",
            StatusUsa = "USA ISO found in the game folder.",
            StatusEu = "Europe ISO found in the game folder.",
            StatusJp = "Japan ISO found in the game folder.",
            StatusNone = "No matching ISO found in the game folder. You will be asked to select one.",
            InstallText = "Install", CancelText = "Cancel",
            HintText = "D-Pad or Arrows: Select   |   LB/RB: Language   |   A or Enter: Install   |   B or Esc: Cancel"
        },
        new LocalePack {
            Id = 4, Name = "Fran\u00e7ais",
            WindowTitle = "Dynasty Warriors: Gundam 2 - Choisir l'\u00e9dition",
            Subtitle = "Choisissez une \u00e9dition \u00e0 installer :",
            WesternSub = "Texte multilingue et prise en charge du double audio",
            JpSub = "\u00c9dition japonaise originale avec sauvegardes s\u00e9par\u00e9es",
            WesternNotice = "Choisissez USA/EU pour les textes en anglais, fran\u00e7ais, allemand, italien et espagnol, ainsi que le double audio (voix et vid\u00e9os en anglais et en japonais si une ISO japonaise est dans le dossier game).",
            JpNotice = "Lance Gundam Musou 2 avec les textes, voix et vid\u00e9os en japonais. Les sauvegardes sont s\u00e9par\u00e9es de Dynasty Warriors: Gundam 2.",
            StatusBoth = "ISO USA et Europe trouv\u00e9es dans le dossier game (USA s\u00e9lectionn\u00e9 par d\u00e9faut).",
            StatusUsa = "ISO USA trouv\u00e9e dans le dossier game.",
            StatusEu = "ISO Europe trouv\u00e9e dans le dossier game.",
            StatusJp = "ISO Japon trouv\u00e9e dans le dossier game.",
            StatusNone = "Aucune ISO correspondante trouv\u00e9e dans le dossier game. Vous devrez en s\u00e9lectionner une.",
            InstallText = "Installer", CancelText = "Annuler",
            HintText = "Croix ou Fl\u00e8ches : Choisir   |   LB/RB : Langue   |   A ou Entr\u00e9e : Installer   |   B ou \u00c9chap : Annuler"
        },
        new LocalePack {
            Id = 3, Name = "Deutsch",
            WindowTitle = "Dynasty Warriors: Gundam 2 - Edition w\u00e4hlen",
            Subtitle = "Edition zum Installieren ausw\u00e4hlen:",
            WesternSub = "Mehrsprachiger Text und Dual-Audio-Unterst\u00fctzung",
            JpSub = "Japanische Originalausgabe mit eigenen Spielst\u00e4nden",
            WesternNotice = "W\u00e4hlen Sie USA/EU f\u00fcr Texte auf Englisch, Franz\u00f6sisch, Deutsch, Italienisch und Spanisch sowie Dual-Audio (englische und japanische Stimmen und Videos, wenn eine Japan-ISO im Ordner game liegt).",
            JpNotice = "Startet Gundam Musou 2 mit japanischen Texten, Stimmen und Videos. Spielst\u00e4nde sind von Dynasty Warriors: Gundam 2 getrennt.",
            StatusBoth = "USA- und Europa-ISO im Ordner game gefunden (USA standardm\u00e4\u00dfig ausgew\u00e4hlt).",
            StatusUsa = "USA-ISO im Ordner game gefunden.",
            StatusEu = "Europa-ISO im Ordner game gefunden.",
            StatusJp = "Japan-ISO im Ordner game gefunden.",
            StatusNone = "Keine passende ISO im Ordner game gefunden. Sie werden zur Auswahl aufgefordert.",
            InstallText = "Installieren", CancelText = "Abbrechen",
            HintText = "Kreuz oder Pfeile: W\u00e4hlen   |   LB/RB: Sprache   |   A oder Enter: Installieren   |   B oder Esc: Abbrechen"
        },
        new LocalePack {
            Id = 6, Name = "Italiano",
            WindowTitle = "Dynasty Warriors: Gundam 2 - Scegli edizione",
            Subtitle = "Scegli un'edizione da installare:",
            WesternSub = "Testi multilingua e supporto Dual Audio",
            JpSub = "Edizione giapponese originale con salvataggi separati",
            WesternNotice = "Scegli USA/EU per testi in inglese, francese, tedesco, italiano e spagnolo, pi\u00f9 Dual Audio (voci e filmati in inglese e giapponese quando una ISO giapponese \u00e8 nella cartella game).",
            JpNotice = "Avvia Gundam Musou 2 con testi, voci e filmati in giapponese. I salvataggi sono separati da Dynasty Warriors: Gundam 2.",
            StatusBoth = "ISO USA ed Europa trovate nella cartella game (USA selezionata per impostazione predefinita).",
            StatusUsa = "ISO USA trovata nella cartella game.",
            StatusEu = "ISO Europa trovata nella cartella game.",
            StatusJp = "ISO Giappone trovata nella cartella game.",
            StatusNone = "Nessuna ISO corrispondente trovata nella cartella game. Ti verr\u00e0 chiesto di selezionarne una.",
            InstallText = "Installa", CancelText = "Annulla",
            HintText = "Croce o Frecce: Scegli   |   LB/RB: Lingua   |   A o Invio: Installa   |   B o Esc: Annulla"
        },
        new LocalePack {
            Id = 5, Name = "Espa\u00f1ol",
            WindowTitle = "Dynasty Warriors: Gundam 2 - Elegir edici\u00f3n",
            Subtitle = "Elige una edici\u00f3n para instalar:",
            WesternSub = "Texto multiling\u00fce y compatibilidad con audio dual",
            JpSub = "Edici\u00f3n japonesa original con partidas guardadas separadas",
            WesternNotice = "Elige USA/EU para texto en ingl\u00e9s, franc\u00e9s, alem\u00e1n, italiano y espa\u00f1ol, adem\u00e1s de audio dual (voces y v\u00eddeos en ingl\u00e9s y japon\u00e9s si hay una ISO japonesa en la carpeta game).",
            JpNotice = "Inicia Gundam Musou 2 con texto, voces y v\u00eddeos en japon\u00e9s. Las partidas guardadas est\u00e1n separadas de Dynasty Warriors: Gundam 2.",
            StatusBoth = "Se encontraron ISO de USA y Europa en la carpeta game (USA seleccionada por defecto).",
            StatusUsa = "ISO de USA encontrada en la carpeta game.",
            StatusEu = "ISO de Europa encontrada en la carpeta game.",
            StatusJp = "ISO de Jap\u00f3n encontrada en la carpeta game.",
            StatusNone = "No se encontr\u00f3 una ISO compatible en la carpeta game. Se te pedir\u00e1 seleccionar una.",
            InstallText = "Instalar", CancelText = "Cancelar",
            HintText = "Cruceta o Flechas: Elegir   |   LB/RB: Idioma   |   A o Enter: Instalar   |   B o Esc: Cancelar"
        },
        new LocalePack {
            Id = 2, Name = "\u65e5\u672c\u8a9e",
            WindowTitle = "Dynasty Warriors: Gundam 2 - \u30a8\u30c7\u30a3\u30b7\u30e7\u30f3\u9078\u629e",
            Subtitle = "\u30a4\u30f3\u30b9\u30c8\u30fc\u30eb\u3059\u308b\u30a8\u30c7\u30a3\u30b7\u30e7\u30f3\u3092\u9078\u629e\u3057\u3066\u304f\u3060\u3055\u3044:",
            WesternSub = "\u591a\u8a00\u8a9e\u30c6\u30ad\u30b9\u30c8\u304a\u3088\u3073\u30c7\u30e5\u30a2\u30eb\u97f3\u58f0\u306b\u5bfe\u5fdc",
            JpSub = "\u65e5\u672c\u7248\u30aa\u30ea\u30b8\u30ca\u30eb\uff08\u30bb\u30fc\u30d6\u30c7\u30fc\u30bf\u306f\u5225\u7ba1\u7406\uff09",
            WesternNotice = "USA/EU \u306f\u82f1\u8a9e\u3001\u30d5\u30e9\u30f3\u30b9\u8a9e\u3001\u30c9\u30a4\u30c4\u8a9e\u3001\u30a4\u30bf\u30ea\u30a2\u8a9e\u3001\u30b9\u30da\u30a4\u30f3\u8a9e\u306e\u30c6\u30ad\u30b9\u30c8\u3068\u30c7\u30e5\u30a2\u30eb\u97f3\u58f0\u306b\u5bfe\u5fdc\u3057\u3066\u3044\u307e\u3059\uff08game \u30d5\u30a9\u30eb\u30c0\u306b\u65e5\u672c\u7248 ISO \u304c\u3042\u308b\u5834\u5408\u3001\u82f1\u8a9e\u3068\u65e5\u672c\u8a9e\u306e\u97f3\u58f0\u3068\u30e0\u30fc\u30d3\u30fc\u3092\u9078\u629e\u3067\u304d\u307e\u3059\uff09\u3002",
            JpNotice = "\u30ac\u30f3\u30c0\u30e0\u7121\u53cc2\u3092\u65e5\u672c\u8a9e\u306e\u30c6\u30ad\u30b9\u30c8\u3001\u97f3\u58f0\u3001\u30e0\u30fc\u30d3\u30fc\u3067\u8d77\u52d5\u3057\u307e\u3059\u3002\u30bb\u30fc\u30d6\u30c7\u30fc\u30bf\u306f Dynasty Warriors: Gundam 2 \u3068\u306f\u5225\u306b\u4fdd\u5b58\u3055\u308c\u307e\u3059\u3002",
            StatusBoth = "game \u30d5\u30a9\u30eb\u30c0\u306b\u5317\u7c73\u7248\u3068\u6b27\u5dde\u7248\u306e ISO \u304c\u898b\u3064\u304b\u308a\u307e\u3057\u305f\uff08\u65e2\u5b9a\u306f\u5317\u7c73\u7248\uff09\u3002",
            StatusUsa = "game \u30d5\u30a9\u30eb\u30c0\u306b\u5317\u7c73\u7248 ISO \u304c\u898b\u3064\u304b\u308a\u307e\u3057\u305f\u3002",
            StatusEu = "game \u30d5\u30a9\u30eb\u30c0\u306b\u6b27\u5dde\u7248 ISO \u304c\u898b\u3064\u304b\u308a\u307e\u3057\u305f\u3002",
            StatusJp = "game \u30d5\u30a9\u30eb\u30c0\u306b\u65e5\u672c\u7248 ISO \u304c\u898b\u3064\u304b\u308a\u307e\u3057\u305f\u3002",
            StatusNone = "game \u30d5\u30a9\u30eb\u30c0\u306b\u4e00\u81f4\u3059\u308b ISO \u304c\u898b\u3064\u304b\u308a\u307e\u305b\u3093\u3002\u30d5\u30a1\u30a4\u30eb\u3092\u9078\u629e\u3057\u3066\u304f\u3060\u3055\u3044\u3002",
            InstallText = "\u30a4\u30f3\u30b9\u30c8\u30fc\u30eb", CancelText = "\u30ad\u30e3\u30f3\u30bb\u30eb",
            HintText = "\u5341\u5b57\u30ad\u30fc\u307e\u305f\u306f\u77e2\u5370: \u9078\u629e   |   LB/RB: \u8a00\u8a9e   |   A \u307e\u305f\u306f Enter: \u958b\u59cb   |   B \u307e\u305f\u306f Esc: \u623b\u308b"
        }
    };

    sealed class DarkComboBox : ComboBox {
        protected override void WndProc(ref Message m) {
            base.WndProc(ref m);
            if (m.Msg == 0x000F) {
                using (var g = Graphics.FromHwnd(Handle)) PaintChrome(g);
            } else if ((m.Msg == 0x0317 || m.Msg == 0x0318) && m.WParam != IntPtr.Zero) {
                using (var g = Graphics.FromHdc(m.WParam)) PaintChrome(g);
            }
        }
        void PaintChrome(Graphics g) {
            int bw = SystemInformation.VerticalScrollBarWidth;
            var btnRect = new Rectangle(Width - bw - 1, 1, bw, Height - 2);
            using (var bg = new SolidBrush(Color.FromArgb(30, 56, 88))) g.FillRectangle(bg, btnRect);
            using (var sep = new Pen(Color.FromArgb(64, 92, 122))) g.DrawLine(sep, btnRect.Left, 1, btnRect.Left, Height - 2);
            int cx = btnRect.Left + btnRect.Width / 2;
            int cy = btnRect.Top + btnRect.Height / 2;
            using (var arrowBrush = new SolidBrush(Color.FromArgb(230, 184, 92))) {
                g.FillPolygon(arrowBrush, new[] {
                    new Point(cx - 4, cy - 2),
                    new Point(cx + 5, cy - 2),
                    new Point(cx, cy + 3)
                });
            }
            Color border = DroppedDown ? Color.FromArgb(230, 184, 92) : Color.FromArgb(72, 102, 134);
            using (var pen = new Pen(border)) g.DrawRectangle(pen, 0, 0, Width - 1, Height - 1);
            using (var innerPen = new Pen(Color.FromArgb(22, 42, 68))) g.DrawRectangle(innerPen, 1, 1, Width - 3, Height - 3);
        }
    }

    readonly Launcher.PackageScan scan;
    readonly Panel westernCard, jpCard, noticePanel;
    readonly Label headerLabel, subtitleLabel, westernTitle, westernSub, jpTitle, jpSub, noticeLabel, statusLabel, hintLabel;
    readonly DarkComboBox languageCombo;
    readonly Button installButton, cancelButton;
    readonly XInputPoller poller = new XInputPoller();
    readonly System.Windows.Forms.Timer pollTimer = new System.Windows.Forms.Timer { Interval = 30 };
    bool selectedJp, updatingCombo;
    int localeIndex;

    internal bool IsJpSelected { get { return selectedJp; } }
    internal string SelectedEdition { get { return selectedJp ? "jp" : "western"; } }
    internal int SelectedLanguage { get { return Locales[localeIndex].Id; } }
    internal string NoticeText { get { return noticeLabel.Text; } }
    internal string StatusText { get { return statusLabel.Text; } }
    internal string SubtitleText { get { return subtitleLabel.Text; } }
    internal string HintText { get { return hintLabel.Text; } }
    internal string InstallText { get { return installButton.Text; } }
    internal string CancelText { get { return cancelButton.Text; } }
    internal string WesternSubText { get { return westernSub.Text; } }
    internal string JpSubText { get { return jpSub.Text; } }
    internal ComboBox LanguageCombo { get { return languageCombo; } }

    internal EditionSelectDialog(Launcher.PackageScan scan) {
        this.scan = scan ?? new Launcher.PackageScan();
        AutoScaleDimensions = new SizeF(96, 96);
        AutoScaleMode = AutoScaleMode.Dpi;
        StartPosition = FormStartPosition.CenterScreen;
        FormBorderStyle = FormBorderStyle.FixedDialog;
        MaximizeBox = false;
        MinimizeBox = false;
        TopMost = true;
        KeyPreview = true;
        ClientSize = new Size(640, 452);
        BackColor = Color.FromArgb(13, 27, 44);
        ForeColor = Color.FromArgb(241, 245, 250);
        Font = new Font("Segoe UI", 10);

        headerLabel = new Label {
            Text = "DYNASTY WARRIORS: GUNDAM 2",
            Location = new Point(28, 20),
            Size = new Size(424, 26),
            Font = new Font("Segoe UI", 11, FontStyle.Bold),
            ForeColor = Color.FromArgb(230, 184, 92),
            UseMnemonic = false
        };
        languageCombo = new DarkComboBox {
            Location = new Point(468, 18),
            Size = new Size(144, 28),
            DropDownStyle = ComboBoxStyle.DropDownList,
            DrawMode = DrawMode.OwnerDrawFixed,
            FlatStyle = FlatStyle.Flat,
            BackColor = Color.FromArgb(22, 42, 68),
            ForeColor = Color.FromArgb(241, 245, 250),
            Font = new Font("Segoe UI", 9.5f),
            ItemHeight = 22,
            MaxDropDownItems = Locales.Length,
            TabStop = false
        };
        for (int i = 0; i < Locales.Length; i++) languageCombo.Items.Add(Locales[i].Name);
        languageCombo.DrawItem += DrawLanguageItem;
        languageCombo.SelectedIndexChanged += delegate {
            if (!updatingCombo && languageCombo.SelectedIndex >= 0)
                ApplyLocaleIndex(languageCombo.SelectedIndex);
        };
        languageCombo.DropDownClosed += delegate { installButton.Focus(); };

        subtitleLabel = new Label {
            Location = new Point(28, 52),
            Size = new Size(584, 24),
            ForeColor = Color.FromArgb(225, 234, 244),
            UseMnemonic = false
        };

        westernCard = CreateCard(28, 86, out westernTitle, out westernSub,
            "[USA/EU] Dynasty Warriors: Gundam 2", false);
        jpCard = CreateCard(28, 164, out jpTitle, out jpSub,
            "[JAP] Gundam Musou 2", true);

        noticePanel = new Panel {
            Location = new Point(28, 244),
            Size = new Size(584, 114),
            BackColor = Color.FromArgb(18, 35, 56)
        };
        noticePanel.Paint += delegate(object sender, PaintEventArgs e) {
            using (var pen = new Pen(Color.FromArgb(64, 92, 122)))
                e.Graphics.DrawRectangle(pen, 0, 0, noticePanel.Width - 1, noticePanel.Height - 1);
        };
        noticeLabel = new Label {
            Location = new Point(14, 10),
            Size = new Size(556, 68),
            Font = new Font("Segoe UI", 9.5f),
            ForeColor = Color.FromArgb(228, 236, 245),
            UseMnemonic = false
        };
        statusLabel = new Label {
            Location = new Point(14, 82),
            Size = new Size(556, 22),
            Font = new Font("Segoe UI", 9f, FontStyle.Italic),
            ForeColor = Color.FromArgb(179, 196, 213),
            UseMnemonic = false
        };
        noticePanel.Controls.Add(noticeLabel);
        noticePanel.Controls.Add(statusLabel);

        installButton = new Button {
            DialogResult = DialogResult.OK,
            Location = new Point(388, 372),
            Size = new Size(108, 36),
            BackColor = Color.FromArgb(200, 160, 55),
            ForeColor = Color.Black,
            Font = new Font("Segoe UI", 10, FontStyle.Bold),
            FlatStyle = FlatStyle.Flat
        };
        installButton.FlatAppearance.BorderSize = 0;
        cancelButton = new Button {
            DialogResult = DialogResult.Cancel,
            Location = new Point(504, 372),
            Size = new Size(108, 36),
            BackColor = Color.FromArgb(32, 54, 80),
            ForeColor = Color.FromArgb(230, 238, 246),
            FlatStyle = FlatStyle.Flat
        };
        cancelButton.FlatAppearance.BorderColor = Color.FromArgb(72, 102, 134);
        hintLabel = new Label {
            Location = new Point(16, 418),
            Size = new Size(608, 24),
            Font = new Font("Segoe UI", 8.5f),
            ForeColor = Color.FromArgb(150, 170, 192),
            TextAlign = ContentAlignment.MiddleCenter,
            UseMnemonic = false
        };

        Controls.AddRange(new Control[] {
            headerLabel, languageCombo, subtitleLabel,
            westernCard, jpCard, noticePanel, installButton, cancelButton, hintLabel
        });
        AcceptButton = installButton;
        CancelButton = cancelButton;

        pollTimer.Tick += delegate {
            if (!Visible || !ContainsFocus) {
                poller.Step(null, false);
                return;
            }
            ApplyControllerAction(poller.Poll(true));
        };
        Shown += delegate {
            Activate();
            poller.Poll(ContainsFocus);
            pollTimer.Start();
        };
        FormClosing += delegate { pollTimer.Stop(); };

        ApplyLocaleIndex(0);
    }

    void DrawLanguageItem(object sender, DrawItemEventArgs e) {
        if (e.Index < 0 || e.Index >= Locales.Length) return;
        bool inEdit = (e.State & DrawItemState.ComboBoxEdit) != 0;
        bool highlighted = !inEdit && (e.State & DrawItemState.Selected) != 0;
        Color bg = inEdit ? Color.FromArgb(22, 42, 68)
            : (highlighted ? Color.FromArgb(40, 74, 114) : Color.FromArgb(18, 35, 56));
        Color fg = (inEdit || highlighted) ? Color.FromArgb(230, 184, 92) : Color.FromArgb(241, 245, 250);
        using (var brush = new SolidBrush(bg)) e.Graphics.FillRectangle(brush, e.Bounds);
        var textBounds = new Rectangle(e.Bounds.X + 6, e.Bounds.Y, Math.Max(0, e.Bounds.Width - 10), e.Bounds.Height);
        TextRenderer.DrawText(e.Graphics, Locales[e.Index].Name, languageCombo.Font, textBounds, fg,
            TextFormatFlags.VerticalCenter | TextFormatFlags.Left | TextFormatFlags.NoPrefix);
    }

    Panel CreateCard(int x, int y, out Label title, out Label sub, string titleText, bool isJp) {
        var card = new Panel {
            Location = new Point(x, y),
            Size = new Size(584, 68),
            Cursor = Cursors.Hand
        };
        title = new Label {
            Text = titleText,
            Location = new Point(16, 10),
            Size = new Size(552, 24),
            Font = new Font("Segoe UI", 11, FontStyle.Bold),
            Cursor = Cursors.Hand,
            UseMnemonic = false
        };
        sub = new Label {
            Location = new Point(16, 36),
            Size = new Size(552, 20),
            Font = new Font("Segoe UI", 9),
            Cursor = Cursors.Hand,
            UseMnemonic = false
        };
        card.Paint += delegate(object sender, PaintEventArgs e) {
            bool active = (isJp == selectedJp);
            using (var pen = new Pen(active ? Color.FromArgb(230, 184, 92) : Color.FromArgb(72, 102, 134), active ? 2 : 1))
                e.Graphics.DrawRectangle(pen, 0, 0, card.Width - 1, card.Height - 1);
        };
        EventHandler select = delegate { SelectEdition(isJp); };
        EventHandler confirm = delegate { SelectEdition(isJp); ConfirmSelection(); };
        foreach (Control c in new Control[] { card, title, sub }) {
            c.Click += select;
            c.MouseEnter += select;
            c.DoubleClick += confirm;
        }
        card.Controls.Add(title);
        card.Controls.Add(sub);
        return card;
    }

    internal void SelectLanguage(int langId) {
        for (int i = 0; i < Locales.Length; i++) {
            if (Locales[i].Id == langId) {
                ApplyLocaleIndex(i);
                return;
            }
        }
        ApplyLocaleIndex(0);
    }

    void ApplyLocaleIndex(int index) {
        localeIndex = ((index % Locales.Length) + Locales.Length) % Locales.Length;
        updatingCombo = true;
        if (languageCombo.SelectedIndex != localeIndex) languageCombo.SelectedIndex = localeIndex;
        updatingCombo = false;

        LocalePack loc = Locales[localeIndex];
        Text = loc.WindowTitle;
        subtitleLabel.Text = loc.Subtitle;
        westernSub.Text = loc.WesternSub;
        jpSub.Text = loc.JpSub;
        installButton.Text = loc.InstallText;
        cancelButton.Text = loc.CancelText;
        hintLabel.Text = loc.HintText;
        SelectEdition(selectedJp);
    }

    internal void SelectEdition(bool jp) {
        selectedJp = jp;
        westernCard.BackColor = !jp ? Color.FromArgb(30, 56, 88) : Color.FromArgb(18, 35, 56);
        westernTitle.ForeColor = !jp ? Color.FromArgb(230, 184, 92) : Color.FromArgb(230, 238, 246);
        westernSub.ForeColor = !jp ? Color.FromArgb(205, 220, 236) : Color.FromArgb(150, 170, 192);
        jpCard.BackColor = jp ? Color.FromArgb(30, 56, 88) : Color.FromArgb(18, 35, 56);
        jpTitle.ForeColor = jp ? Color.FromArgb(230, 184, 92) : Color.FromArgb(230, 238, 246);
        jpSub.ForeColor = jp ? Color.FromArgb(205, 220, 236) : Color.FromArgb(150, 170, 192);

        LocalePack loc = Locales[localeIndex];
        if (!jp) {
            noticeLabel.Text = loc.WesternNotice;
            if (scan.UsaPath != null && scan.EuPath != null)
                statusLabel.Text = loc.StatusBoth;
            else if (scan.UsaPath != null)
                statusLabel.Text = loc.StatusUsa;
            else if (scan.EuPath != null)
                statusLabel.Text = loc.StatusEu;
            else
                statusLabel.Text = loc.StatusNone;
        } else {
            noticeLabel.Text = loc.JpNotice;
            statusLabel.Text = scan.JpPath != null ? loc.StatusJp : loc.StatusNone;
        }
        westernCard.Invalidate();
        jpCard.Invalidate();
    }

    internal void ConfirmSelection() {
        DialogResult = DialogResult.OK;
        if (Visible) Close();
    }

    internal void CancelSelection() {
        DialogResult = DialogResult.Cancel;
        if (Visible) Close();
    }

    internal EditionInputAction StepController(XInputGamepad[] pads, bool focused) {
        EditionInputAction action = poller.Step(pads, focused);
        ApplyControllerAction(action);
        return action;
    }

    void ApplyControllerAction(EditionInputAction action) {
        if (action == EditionInputAction.Switch) SelectEdition(!selectedJp);
        else if (action == EditionInputAction.PrevLanguage) ApplyLocaleIndex(localeIndex - 1);
        else if (action == EditionInputAction.NextLanguage) ApplyLocaleIndex(localeIndex + 1);
        else if (action == EditionInputAction.Confirm) ConfirmSelection();
        else if (action == EditionInputAction.Cancel) CancelSelection();
    }

    protected override bool ProcessCmdKey(ref Message msg, Keys keyData) {
        if (languageCombo.DroppedDown) return base.ProcessCmdKey(ref msg, keyData);
        if (keyData == Keys.Up || keyData == Keys.Down || keyData == Keys.Left || keyData == Keys.Right || keyData == Keys.Tab) {
            SelectEdition(!selectedJp);
            return true;
        }
        if (keyData == Keys.Enter || keyData == Keys.Space) {
            if (cancelButton.Focused) CancelSelection();
            else ConfirmSelection();
            return true;
        }
        if (keyData == Keys.Escape) {
            CancelSelection();
            return true;
        }
        return base.ProcessCmdKey(ref msg, keyData);
    }

    protected override void Dispose(bool disposing) {
        if (disposing) pollTimer.Dispose();
        base.Dispose(disposing);
    }
}
