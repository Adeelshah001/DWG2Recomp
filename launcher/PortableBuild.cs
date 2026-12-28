using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading.Tasks;
using System.Threading;
using System.Web.Script.Serialization;

// Uses only packaged open-source tools. Generated title code never leaves this PC.
internal static class PortableBuild {
    internal sealed class Item { public string path { get; set; } public string sha256 { get; set; } }
    internal sealed class RuntimeItem { public string source { get; set; } public string target { get; set; } }
    internal sealed class RegionSpec {
        public string id { get; set; }
        public string xexSha256 { get; set; }
        public string config { get; set; }
        public string hostLib { get; set; }
    }
    internal sealed class Recipe {
        public int format { get; set; }
        public string buildId { get; set; }
        public string compiler { get; set; }
        public string generator { get; set; }
        public string[] compile { get; set; }
        public string[] link { get; set; }
        public Item[] files { get; set; }
        public RuntimeItem[] runtimeFiles { get; set; }
        public RegionSpec[] regions { get; set; }
    }
    static readonly string CompressedPackage = Path.Combine(Launcher.Root,"preparation");
    static string Package = CompressedPackage;
    internal sealed class ArchiveInfo {
        public int format { get; set; }
        public string sha256 { get; set; }
        public long expandedBytes { get; set; }
    }
    static string Inside(string root,string relative) {
        if(String.IsNullOrWhiteSpace(relative) || Path.IsPathRooted(relative)) throw new InvalidDataException("Invalid portable package path.");
        string full=Path.GetFullPath(Path.Combine(root,relative.Replace('/',Path.DirectorySeparatorChar)));
        if(!full.StartsWith(Path.GetFullPath(root).TrimEnd('\\')+"\\",StringComparison.OrdinalIgnoreCase)) throw new InvalidDataException("Portable package path escapes its folder.");
        return full;
    }
    static readonly object recipeGate = new object();
    static string cachedRecipePath;
    static long cachedRecipeTicks, cachedRecipeLength;
    static Recipe cachedRecipe;

    static Recipe Load() {
        string file = Path.GetFullPath(Path.Combine(Package, "build.json"));
        var fi = new FileInfo(file);
        if (!fi.Exists) throw new FileNotFoundException("Extract the entire player ZIP beside DWG2R.exe. Its preparation folder is required.");
        long ticks = fi.LastWriteTimeUtc.Ticks, length = fi.Length;
        lock (recipeGate) {
            if (cachedRecipe != null && cachedRecipeLength == length && cachedRecipeTicks == ticks &&
                String.Equals(cachedRecipePath, file, StringComparison.OrdinalIgnoreCase))
                return cachedRecipe;
        }
        var recipe = new JavaScriptSerializer { MaxJsonLength = 16 * 1024 * 1024 }.Deserialize<Recipe>(File.ReadAllText(file));
        if (recipe == null || recipe.format != 1 || String.IsNullOrWhiteSpace(recipe.buildId) || recipe.files == null || recipe.compile == null || recipe.link == null || recipe.runtimeFiles == null)
            throw new InvalidDataException("Unsupported portable build package.");
        lock (recipeGate) {
            cachedRecipePath = file;
            cachedRecipeTicks = ticks;
            cachedRecipeLength = length;
            cachedRecipe = recipe;
        }
        return recipe;
    }
    internal static RegionSpec ResolveRegion(Recipe r,string xexHash) {
        if(r.regions!=null && r.regions.Length>0) {
            foreach(var region in r.regions) {
                if(region!=null && String.Equals(region.xexSha256,xexHash,StringComparison.OrdinalIgnoreCase)) {
                    if(String.IsNullOrWhiteSpace(region.config) || String.IsNullOrWhiteSpace(region.hostLib))
                        throw new InvalidDataException("Invalid portable region specification.");
                    return region;
                }
            }
            throw new InvalidDataException("This portable build package does not support the installed game region.");
        }
        if(!String.Equals(xexHash,Launcher.XexHash,StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("This portable build package only supports the USA release.");
        return new RegionSpec {
            id="usa",
            xexSha256=Launcher.XexHash,
            config="config/dwg2.toml",
            hostLib="lib/libdwg2-host.a"
        };
    }
    internal static string[] RegionLinkTemplate(Recipe r,RegionSpec region) {
        string target="{portable}/"+region.hostLib.Replace('\\','/');
        return r.link.Select(x=>x=="{portable}/lib/libdwg2-host.a"?target:x).ToArray();
    }
    internal static bool Ready() {
        return Ready(Launcher.ActiveGameDataDir(), null);
    }
    internal static bool Ready(string gameDataDir) {
        return Ready(gameDataDir, null);
    }
    internal static bool Ready(string gameDataDir, string knownXexHash) {
        if(String.IsNullOrEmpty(gameDataDir)) return false;
        string xex=Path.Combine(gameDataDir,"default.xex");
        if(!File.Exists(xex)) return false;
        string actualHash=knownXexHash ?? Launcher.Hash(xex);
        if(!Launcher.IsSupportedXexHash(actualHash)) return false;
        bool namedJp=Launcher.IsJpSlot(gameDataDir);
        bool namedWestern=Path.GetFileName(Path.GetFullPath(gameDataDir).TrimEnd('\\','/')).Equals("game-data",StringComparison.OrdinalIgnoreCase);
        bool hashIsJp=(actualHash==Launcher.JpXexHash);
        if((namedJp && !hashIsJp) || (namedWestern && hashIsJp)) return false;
        string marker=Path.Combine(Launcher.Root,"bin",hashIsJp?"portable-build-jp.txt":"portable-build.txt");
        string exe=Path.Combine(Launcher.Root,"bin",hashIsJp?"dwg2-jp.exe":"dwg2.exe");
        if(!File.Exists(marker) || !File.Exists(exe)) return false;
        var r=Load();string[] state=File.ReadAllLines(marker);
        if(state.Length!=3 || state[0]!=r.buildId || state[1]!=actualHash) return false;
        string archMarker=Path.Combine(Launcher.Root,"bin",hashIsJp?"portable-arch-jp.txt":"portable-arch.txt");
        if(File.Exists(archMarker) && String.Equals(File.ReadAllText(archMarker).Trim(),"x86-64-v3",StringComparison.OrdinalIgnoreCase) && !SupportsX86_64V3Fast())
            return false;
        return state[2]==Launcher.Hash(exe) &&
            r.runtimeFiles.All(f=>File.Exists(Inside(Path.Combine(Launcher.Root,"bin"),f.target)));
    }
    static string Expand(string text,string work) {
        return text.Replace("{portable}",Package).Replace("{generated}",Path.Combine(work,"generated")).Replace('\\','/');
    }
    static string ResponseQuote(string text) { return "\""+text.Replace("\\","\\\\").Replace("\"","\\\"")+"\""; }
    static void Run(string name,string exe,IEnumerable<string> arguments,string work,Action<string> report) {
        report(name=="finish-game"?"Finalizing your game...":name=="prepare-headers"?"Preparing game resources...":"Preparing your game...");
        string logs=Path.Combine(work,"logs");Directory.CreateDirectory(logs);
        string rsp=Path.Combine(logs,name+".rsp");
        File.WriteAllLines(rsp,arguments.Select(ResponseQuote),new UTF8Encoding(false));
        var info=new ProcessStartInfo(exe,"@"+Launcher.Quote(rsp)) {
            UseShellExecute=false,CreateNoWindow=true,WorkingDirectory=work,RedirectStandardOutput=true,RedirectStandardError=true
        };
        // Do not discover installed compilers, SDKs, Python or Git through PATH/environment.
        info.EnvironmentVariables["PATH"]=Path.GetDirectoryName(exe)+";"+Path.Combine(Package,"runtime")+";"+Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows),"System32");
        foreach(string key in new[]{"INCLUDE","LIB","LIBPATH","CPATH","CPLUS_INCLUDE_PATH","C_INCLUDE_PATH","CL","_CL_","LINK","_LINK_","COMPILER_PATH","GCC_EXEC_PREFIX","SDKROOT"}) info.EnvironmentVariables.Remove(key);
        string temp=Path.Combine(work,"temp");Directory.CreateDirectory(temp);info.EnvironmentVariables["TEMP"]=temp;info.EnvironmentVariables["TMP"]=temp;
        using(var writer=new StreamWriter(Path.Combine(logs,name+".log"),false,new UTF8Encoding(false)))
        using(var child=new Process()) {
            object gate=new object();child.StartInfo=info;
            DataReceivedEventHandler append=delegate(object sender,DataReceivedEventArgs e){if(e.Data!=null) lock(gate) writer.WriteLine(e.Data);};
            child.OutputDataReceived+=append;child.ErrorDataReceived+=append;
            child.Start();child.BeginOutputReadLine();child.BeginErrorReadLine();
            if(!child.WaitForExit(15*60*1000)) { child.Kill();child.WaitForExit();throw new TimeoutException(name+" timed out. Your game and previous build are preserved. See "+logs); }
            child.WaitForExit();
            if(child.ExitCode!=0) throw new InvalidOperationException(name+" failed. Your game and previous build are preserved. See "+Path.Combine(logs,name+".log"));
        }
    }
    const uint PF_AVX2_INSTRUCTIONS_AVAILABLE=40;
    [DllImport("kernel32.dll")]
    static extern bool IsProcessorFeaturePresent(uint processorFeature);
    static readonly string[] X86_64V3Macros={
        "__AVX__","__AVX2__","__BMI__","__BMI2__","__F16C__","__FMA__","__LZCNT__","__MOVBE__"
    };
    internal static bool SupportsX86_64V3Fast() {
        if(String.Equals(Environment.GetEnvironmentVariable("DWG2_CPU_TIER"),"x86-64-v2",StringComparison.OrdinalIgnoreCase))
            return false;
        return IsProcessorFeaturePresent(PF_AVX2_INSTRUCTIONS_AVAILABLE);
    }
    internal static bool HasX86_64V3Macros(string definesOutput) {
        if(String.IsNullOrEmpty(definesOutput)) return false;
        var defined=new HashSet<string>(StringComparer.Ordinal);
        using(var reader=new StringReader(definesOutput)) {
            string line;
            while((line=reader.ReadLine())!=null) {
                var parts=line.Split((char[])null,StringSplitOptions.RemoveEmptyEntries);
                if(parts.Length>=2 && parts[0]=="#define") defined.Add(parts[1]);
            }
        }
        return X86_64V3Macros.All(m=>defined.Contains(m));
    }
    static bool ProbeCompilerX86_64V3(string compiler,string work) {
        if(!SupportsX86_64V3Fast()) return false;
        try {
            string probe=Path.Combine(work,"cpu-probe.c");
            File.WriteAllText(probe,"",new UTF8Encoding(false));
            var info=new ProcessStartInfo(compiler,"-march=native -dM -E -x c "+Launcher.Quote(probe)) {
                UseShellExecute=false,CreateNoWindow=true,WorkingDirectory=work,RedirectStandardOutput=true,RedirectStandardError=true
            };
            info.EnvironmentVariables["PATH"]=Path.GetDirectoryName(compiler)+";"+Path.Combine(Package,"runtime")+";"+Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows),"System32");
            foreach(string key in new[]{"INCLUDE","LIB","LIBPATH","CPATH","CPLUS_INCLUDE_PATH","C_INCLUDE_PATH","CL","_CL_","LINK","_LINK_","COMPILER_PATH","GCC_EXEC_PREFIX","SDKROOT"}) info.EnvironmentVariables.Remove(key);
            string temp=Path.Combine(work,"temp");Directory.CreateDirectory(temp);info.EnvironmentVariables["TEMP"]=temp;info.EnvironmentVariables["TMP"]=temp;
            using(var child=new Process()) {
                var stdout=new StringBuilder();
                object gate=new object();child.StartInfo=info;
                child.OutputDataReceived+=delegate(object sender,DataReceivedEventArgs e){if(e.Data!=null) lock(gate) stdout.AppendLine(e.Data);};
                child.ErrorDataReceived+=delegate(object sender,DataReceivedEventArgs e){};
                child.Start();child.BeginOutputReadLine();child.BeginErrorReadLine();
                if(!child.WaitForExit(15000)) { try{child.Kill();}catch{} child.WaitForExit(); return false; }
                child.WaitForExit();
                return child.ExitCode==0 && HasX86_64V3Macros(stdout.ToString());
            }
        } catch {
            return false;
        }
    }
    internal static string[] EffectiveCompileFlags(string[] compile,bool supportsV3) {
        if(compile==null) return new string[0];
        if(supportsV3) {
            bool hasV2=compile.Contains("-march=x86-64-v2",StringComparer.Ordinal);
            bool hasV3=compile.Contains("-march=x86-64-v3",StringComparer.Ordinal);
            if(!hasV2 && !hasV3) return compile.ToArray();
            var list=new List<string>(compile.Length);
            foreach(string flag in compile) {
                if(flag=="-march=x86-64-v2") list.Add("-march=x86-64-v3");
                else if(flag=="-msse4.1") continue;
                else list.Add(flag);
            }
            return list.ToArray();
        } else {
            bool hasSse41=compile.Contains("-msse4.1",StringComparer.Ordinal);
            var list=new List<string>(compile.Length+1);
            foreach(string flag in compile) {
                if(flag=="-march=x86-64-v3") {
                    list.Add("-march=x86-64-v2");
                    if(!hasSse41) { list.Add("-msse4.1"); hasSse41=true; }
                } else {
                    list.Add(flag);
                }
            }
            return list.ToArray();
        }
    }
    internal static void Prepare(Action<string> report,SetupProgress progress=null) {
        Prepare(Launcher.ActiveGameDataDir() ?? Launcher.Game,report,progress);
    }
    sealed class ArchiveEntryPlan {
        internal int Index;
        internal string Name;
        internal string Output;
        internal string Sha256;
        internal long Length;
    }
    internal static void ExtractVerifiedToolsArchive(string archive, string metadataPath, string buildJsonPath, string temporary, SetupProgress progress = null) {
        var info = new JavaScriptSerializer().Deserialize<ArchiveInfo>(File.ReadAllText(metadataPath));
        if (info == null || info.format != 1 || info.expandedBytes < 0 || Launcher.Hash(archive) != info.sha256)
            throw new InvalidDataException("The compressed preparation tools are damaged. Extract the complete player ZIP again.");
        var recipe = new JavaScriptSerializer { MaxJsonLength = 16 * 1024 * 1024 }.Deserialize<Recipe>(File.ReadAllText(buildJsonPath));
        if (recipe == null || recipe.format != 1 || String.IsNullOrWhiteSpace(recipe.buildId) || recipe.files == null || recipe.compile == null || recipe.link == null || recipe.runtimeFiles == null)
            throw new InvalidDataException("Unsupported portable build package.");
        string packageDir = Path.GetDirectoryName(buildJsonPath);
        var expected = BuildExpectedToolsMap(recipe, packageDir, buildJsonPath);
        ExtractVerifiedToolsArchive(archive, info, expected, temporary, progress);
    }
    static Dictionary<string, Item> BuildExpectedToolsMap(Recipe recipe, string packageDir, string buildJsonPath) {
        var expected = new Dictionary<string, Item>(StringComparer.OrdinalIgnoreCase);
        foreach (var file in recipe.files) {
            Inside(packageDir, file.path);
            if (expected.ContainsKey(file.path)) throw new InvalidDataException("Duplicate preparation entry.");
            expected.Add(file.path, file);
        }
        expected.Add("build.json", new Item { path = "build.json", sha256 = Launcher.Hash(buildJsonPath) });
        return expected;
    }
    static void ExtractVerifiedToolsArchive(string archive, ArchiveInfo info, Dictionary<string, Item> expected, string temporary, SetupProgress progress) {
        var entries = new List<ArchiveEntryPlan>();
        var dirs = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        long total = 0;
        using (var zip = ZipFile.OpenRead(archive)) {
            for (int idx = 0; idx < zip.Entries.Count; idx++) {
                var entry = zip.Entries[idx];
                string name = entry.FullName;
                if (name.Contains("\\") || name.Contains(":") || name.Split('/').Any(x => x == "" || x == "." || x == "..") || !expected.ContainsKey(name) || !seen.Add(name))
                    throw new InvalidDataException("Unexpected preparation archive entry.");
                if (entry.Length < 0 || total > info.expandedBytes - entry.Length)
                    throw new InvalidDataException("Preparation archive size differs.");
                string output = Inside(temporary, name);
                dirs.Add(Path.GetDirectoryName(output));
                total += entry.Length;
                entries.Add(new ArchiveEntryPlan { Index = idx, Name = name, Output = output, Sha256 = expected[name].sha256, Length = entry.Length });
            }
        }
        if (total != info.expandedBytes || seen.Count != expected.Count)
            throw new InvalidDataException("Incomplete preparation archive.");
        foreach (string dir in dirs) Directory.CreateDirectory(dir);
        if (entries.Count == 0) return;

        int workers = Math.Min(Math.Max(2, Math.Min(Environment.ProcessorCount, 8)), entries.Count);
        long extractedTotal = 0, verifiedTotal = 0, nextReportMs = 0;
        var sw = Stopwatch.StartNew();
        bool failed = false;
        try {
            Parallel.For(0, workers, new ParallelOptions { MaxDegreeOfParallelism = workers }, workerId => {
                byte[] buffer = new byte[256 * 1024];
                byte[] empty = new byte[0];
                try {
                    using (var sha = System.Security.Cryptography.SHA256.Create())
                    using (var zip = ZipFile.OpenRead(archive)) {
                        for (int i = workerId; i < entries.Count && !Volatile.Read(ref failed); i += workers) {
                            var item = entries[i];
                            var entry = zip.Entries[item.Index];
                            if (entry.FullName != item.Name)
                                throw new InvalidDataException("Unexpected preparation archive entry.");
                            sha.Initialize();
                            long entryBytes = 0;
                            using (var input = entry.Open())
                            using (var stream = new FileStream(item.Output, FileMode.CreateNew, FileAccess.Write, FileShare.None, 256 * 1024)) {
                                int count;
                                while ((count = input.Read(buffer, 0, buffer.Length)) != 0) {
                                    if (Volatile.Read(ref failed)) return;
                                    sha.TransformBlock(buffer, 0, count, null, 0);
                                    stream.Write(buffer, 0, count);
                                    entryBytes += count;
                                    long done = Interlocked.Add(ref extractedTotal, count);
                                    if (progress != null) {
                                        long nowMs = sw.ElapsedMilliseconds, prev = Interlocked.Read(ref nextReportMs);
                                        if (nowMs >= prev && Interlocked.CompareExchange(ref nextReportMs, nowMs + 50, prev) == prev)
                                            progress.Report(0.03 + 0.17 * done / Math.Max(1, info.expandedBytes), "Expanding temporary preparation tools...");
                                    }
                                }
                            }
                            sha.TransformFinalBlock(empty, 0, 0);
                            string digest = BitConverter.ToString(sha.Hash).Replace("-", "").ToLowerInvariant();
                            if (entryBytes != item.Length)
                                throw new InvalidDataException("Unexpected preparation archive entry size: " + item.Name);
                            if (digest != item.Sha256)
                                throw new InvalidDataException("Damaged preparation component: " + item.Name);
                            Interlocked.Add(ref verifiedTotal, entryBytes);
                        }
                    }
                } catch {
                    Volatile.Write(ref failed, true);
                    throw;
                }
            });
        } catch (AggregateException ae) {
            Volatile.Write(ref failed, true);
            if (ae.InnerExceptions.Count > 0)
                System.Runtime.ExceptionServices.ExceptionDispatchInfo.Capture(ae.InnerExceptions[0]).Throw();
            throw;
        }
        if (verifiedTotal != info.expandedBytes)
            throw new InvalidDataException("Incomplete preparation archive.");
    }
    internal static void Prepare(string gameDataDir,Action<string> report,SetupProgress progress=null) {
        if(progress!=null) progress.Report(0,"Checking setup package...");
        var recipe=Load();
        string archive=Path.Combine(CompressedPackage,"tools.zip");
        string metadata=Path.Combine(CompressedPackage,"package.json");
        if(!File.Exists(archive) || !File.Exists(metadata)) throw new FileNotFoundException("The compressed preparation tools are missing. Extract the complete player ZIP again.");
        var info=new JavaScriptSerializer().Deserialize<ArchiveInfo>(File.ReadAllText(metadata));
        if(info==null || info.format!=1 || info.expandedBytes<0 || Launcher.Hash(archive)!=info.sha256) throw new InvalidDataException("The compressed preparation tools are damaged. Extract the complete player ZIP again.");
        if(progress!=null) progress.Report(0.03,"Expanding temporary preparation tools...");
        var expected=BuildExpectedToolsMap(recipe,CompressedPackage,Path.Combine(CompressedPackage,"build.json"));
        string parent=Path.Combine(Launcher.Root,".local-build");Directory.CreateDirectory(parent);
        if((File.GetAttributes(parent)&FileAttributes.ReparsePoint)!=0) throw new IOException("The local preparation folder must not be a link.");
        string temporary=Path.Combine(parent,"tools-"+Guid.NewGuid().ToString("N"));Directory.CreateDirectory(temporary);
        try {
            report("Expanding temporary preparation tools...");
            ExtractVerifiedToolsArchive(archive,info,expected,temporary,progress);
            Package=temporary;
            PrepareExpanded(gameDataDir,report,progress==null?null:progress.Range(0.20,0.98),true);
        } finally {
            Package=CompressedPackage;
            // Only this unique owned tools directory is removed; imported games and saves are outside it.
            try { Directory.Delete(temporary,true); } catch(IOException) {} catch(UnauthorizedAccessException) {}
        }
        if(progress!=null) progress.Report(1,"Preparation finished.");
    }
    internal static void InstallStagedBin(string staged,string bin) {
        Directory.CreateDirectory(bin);
        string backupDir=null;
        var installed=new List<KeyValuePair<string,string>>();
        try {
            foreach(string src in Directory.GetFiles(staged)) {
                string name=Path.GetFileName(src);
                string dest=Path.Combine(bin,name);
                string temp=Path.Combine(bin,"."+name+"."+Guid.NewGuid().ToString("N")+".tmp");
                try {
                    File.Copy(src,temp,true);
                    if(File.Exists(dest)) {
                        if(backupDir==null) {
                            string backups=Path.Combine(Launcher.Root,"bin-backups");
                            Directory.CreateDirectory(backups);
                            backupDir=Path.Combine(backups,DateTime.UtcNow.ToString("yyyyMMdd-HHmmss")+"-"+Guid.NewGuid().ToString("N"));
                            Directory.CreateDirectory(backupDir);
                        }
                        string backupFile=Path.Combine(backupDir,name);
                        File.Replace(temp,dest,backupFile);
                        installed.Add(new KeyValuePair<string,string>(dest,backupFile));
                    } else {
                        File.Move(temp,dest);
                        installed.Add(new KeyValuePair<string,string>(dest,null));
                    }
                } finally { if(File.Exists(temp)) File.Delete(temp); }
            }
        } catch {
            for(int i=installed.Count-1;i>=0;i--) {
                string dest=installed[i].Key,backupFile=installed[i].Value;
                try {
                    if(backupFile==null) { if(File.Exists(dest)) File.Delete(dest); }
                    else if(File.Exists(backupFile)) {
                        if(File.Exists(dest)) File.Replace(backupFile,dest,null);
                        else File.Move(backupFile,dest);
                    }
                } catch {}
            }
            throw;
        }
    }
    static void PrepareExpanded(string gameDataDir,Action<string> report,SetupProgress progress,bool alreadyVerified=false) {
        var r=Load();report("Checking bundled preparation tools...");
        var seen=new HashSet<string>(StringComparer.OrdinalIgnoreCase);int checkedFiles=0;
        foreach(var f in r.files) {
            if(!seen.Add(f.path)) throw new InvalidDataException("Duplicate portable package entry.");
            string path=Inside(Package,f.path);
            if(!File.Exists(path) || (!alreadyVerified && Launcher.Hash(path)!=f.sha256)) throw new InvalidDataException("The release package is missing or damaged: "+f.path+". Extract the player ZIP again.");
            checkedFiles++;if(progress!=null) progress.Report(0.04*checkedFiles/Math.Max(1,r.files.Length),"Checking preparation tools...");
        }
        string compiler=Inside(Package,r.compiler),generator=Inside(Package,r.generator);
        if(!seen.Contains(r.compiler) || !seen.Contains(r.generator)) throw new InvalidDataException("Unverified preparation tools.");
        foreach(var file in r.runtimeFiles) {
            if(!seen.Contains(file.source) || Path.GetFileName(file.target)!=file.target) throw new InvalidDataException("Unverified runtime payload.");
        }
        string parent=Path.Combine(Launcher.Root,".local-build");Directory.CreateDirectory(parent);
        if((File.GetAttributes(parent)&FileAttributes.ReparsePoint)!=0) throw new IOException("The local preparation folder must not be a link.");
        string work=Path.Combine(parent,"prepare-"+Guid.NewGuid().ToString("N"));Directory.CreateDirectory(work);
        string input=Path.Combine(work,"input");Directory.CreateDirectory(input);
        string inputHash=Launcher.InstalledXexHash(gameDataDir);
        File.Copy(Path.Combine(gameDataDir,"default.xex"),Path.Combine(input,"default.xex"));
        if(Launcher.Hash(Path.Combine(input,"default.xex"))!=inputHash) throw new IOException("Installed game executable changed during preparation.");
        var region=ResolveRegion(r,inputHash);
        bool isJp=String.Equals(region.id,"jp",StringComparison.OrdinalIgnoreCase) || inputHash==Launcher.JpXexHash;
        string exeName=isJp?"dwg2-jp.exe":"dwg2.exe";
        string markerName=isJp?"portable-build-jp.txt":"portable-build.txt";
        string configRel=region.config.Replace('\\','/'),hostLibRel=region.hostLib.Replace('\\','/');
        string config=Inside(Package,configRel);Inside(Package,hostLibRel);
        if(!seen.Contains(configRel)) throw new InvalidDataException("Unverified game configuration: "+configRel);
        if(!seen.Contains(hostLibRel)) throw new InvalidDataException("Unverified host library: "+hostLibRel);
        File.Copy(config,Path.Combine(work,"dwg2.toml"));
        string generated=Path.Combine(work,"generated"),objects=Path.Combine(work,"objects");Directory.CreateDirectory(objects);
        using(var cache=new LocalBuildCache(parent,generated,Package,report)) {
        string generationKey=LocalBuildCache.Key(new[]{"generated-source-v1",inputHash}.Concat(r.files.Where(f=>f.path.StartsWith("codegen/",StringComparison.Ordinal)||f.path.Equals(configRel,StringComparison.OrdinalIgnoreCase)).OrderBy(f=>f.path,StringComparer.Ordinal).Select(f=>f.path+":"+f.sha256)).ToArray());
        bool generationReused=cache.RestoreGeneration(generationKey,generated);
        if(!generationReused) {
        report("Preparing your game locally...");
        var gen=new ProcessStartInfo(generator,Launcher.Quote(Path.Combine(work,"dwg2.toml"))) {
            UseShellExecute=false,CreateNoWindow=true,WorkingDirectory=work,RedirectStandardOutput=true,RedirectStandardError=true
        };
        gen.EnvironmentVariables["PATH"]=Path.GetDirectoryName(generator)+";"+Path.Combine(Package,"runtime")+";"+Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows),"System32");
        using(var writer=new StreamWriter(Path.Combine(work,"generator.log")))
        using(var child=new Process()) {
            object gate=new object();child.StartInfo=gen;
            DataReceivedEventHandler append=delegate(object sender,DataReceivedEventArgs e){if(e.Data!=null) lock(gate) writer.WriteLine(e.Data);};
            child.OutputDataReceived+=append;child.ErrorDataReceived+=append;child.Start();child.BeginOutputReadLine();child.BeginErrorReadLine();
            if(!child.WaitForExit(15*60*1000)) { child.Kill();child.WaitForExit();throw new TimeoutException("Game preparation timed out. Your import is preserved. See "+work); }
            child.WaitForExit();if(child.ExitCode!=0) throw new InvalidOperationException("Could not prepare this game. Your import is preserved. See "+work);
        }
        cache.StoreGeneration(generationKey,generated);
        } else report("Reusing previously generated game source...");
        if(progress!=null) progress.Report(0.08,"Checking cached game parts...");
        string[] sources=Directory.GetFiles(generated,"*.cpp");Array.Sort(sources,StringComparer.Ordinal);
        if(sources.Length<2)throw new InvalidDataException("The generator produced no complete game translation.");
        bool useV3=ProbeCompilerX86_64V3(compiler,work);
        string cpuTier=useV3?"x86-64-v3":"x86-64-v2";
        var effectiveCompile=EffectiveCompileFlags(r.compile,useV3);
        string pch=Path.Combine(objects,"game.pch"),pchDependencies=Path.Combine(objects,"headers.d");
        var common=effectiveCompile.Select(x=>Expand(x,work)).Concat(new[]{"-ffile-prefix-map="+work+"=DWG2-local","-ffile-prefix-map="+Package+"=DWG2-preparation"}).ToArray();
        // Dependency scans are cheap; PCH binaries contain temporary paths and are
        // rebuilt only when a game unit actually needs compiling, never reused.
        Run("scan-headers",compiler,common.Concat(new[]{"-M","-MF",pchDependencies,"-MT","headers","-x","c++-header",Path.Combine(generated,"dwg2_pch.h")}),work,report);
        var pchDeps=cache.Dependencies(pchDependencies,null);cache.SharedDependencies(pchDeps);
        string compilerIdentity=LocalBuildCache.Key(r.files.Where(f=>f.path.StartsWith("toolchain/",StringComparison.Ordinal)||f.path=="runtime/libc++.dll"||f.path=="runtime/libunwind.dll"||f.path=="runtime/libwinpthread-1.dll").OrderBy(f=>f.path,StringComparer.Ordinal).Select(f=>f.path+":"+f.sha256).ToArray());
        string headerInventory=LocalBuildCache.Key(r.files.Where(f=>f.path.StartsWith("include/",StringComparison.Ordinal)||f.path.StartsWith("headers/",StringComparison.Ordinal)).Select(f=>f.path).OrderBy(x=>x,StringComparer.Ordinal).Concat(Directory.GetFiles(generated,"*.h").Select(Path.GetFileName).OrderBy(x=>x,StringComparer.Ordinal)).ToArray());
        string context=LocalBuildCache.Key("compile-cache-v1",compilerIdentity,headerInventory,String.Join("\n",effectiveCompile),"stable-prefix-map-v1",LocalBuildCache.DependencyKey(pchDeps));
        var outputs=new string[sources.Length];var keys=new string[sources.Length];var pending=new List<int>();int reused=0;
        var hitFlags=new bool[sources.Length];
        int workers=Math.Max(2,Math.Min(Environment.ProcessorCount,16));
        Parallel.For(0,sources.Length,new ParallelOptions{MaxDegreeOfParallelism=workers},i=>{
            keys[i]=LocalBuildCache.Key(context,Path.GetFileName(sources[i]),cache.Hash(sources[i]));
            hitFlags[i]=cache.Reuse(keys[i],out outputs[i]);
        });
        for(int i=0;i<sources.Length;++i){if(hitFlags[i])++reused;else pending.Add(i);}
        report("Build cache ("+cpuTier+"): reusing "+reused+" of "+sources.Length+" game parts; compiling "+pending.Count+".");
        if(pending.Count>0)Run("prepare-headers",compiler,common.Concat(new[]{"-x","c++-header",Path.Combine(generated,"dwg2_pch.h"),"-o",pch}),work,report);
        int completed=reused;
        Parallel.ForEach(pending,new ParallelOptions{MaxDegreeOfParallelism=workers},i=>{
            string output=Path.Combine(objects,i+".obj"),depfile=Path.Combine(objects,i+".d");outputs[i]=output;
            Run("prepare-part-"+i,compiler,common.Concat(new[]{"-include-pch",pch,"-MD","-MF",depfile,"-MT","unit","-c",sources[i],"-o",output}),work,report);
            cache.Store(keys[i],output,cache.UnitDependencies(cache.Dependencies(depfile,pch)));
            int finished=Interlocked.Increment(ref completed);if(progress!=null)progress.Report(0.18+0.75*finished/sources.Length,"Preparing changed game parts...");
        });
        if(progress!=null)progress.Report(0.94,"Linking updated game...");
        var summary=new {format=1,cpuTier=cpuTier,generationReused=generationReused,reusedUnits=reused,compiledUnits=pending.Count,totalUnits=sources.Length,compileContext=context,rebuiltSources=pending.Select(i=>Path.GetFileName(sources[i])).ToArray()};
        File.WriteAllText(Path.Combine(work,"build-cache-summary.json"),new JavaScriptSerializer().Serialize(summary));
        string cacheLogs=Path.Combine(Launcher.Root,"logs");Directory.CreateDirectory(cacheLogs);
        File.WriteAllText(Path.Combine(cacheLogs,"build-cache-"+DateTime.UtcNow.ToString("yyyyMMdd-HHmmss-fffffff")+".json"),new JavaScriptSerializer().Serialize(summary));
        string staged=Path.Combine(work,"bin");Directory.CreateDirectory(staged);
        Run("finish-game",compiler,outputs.Concat(RegionLinkTemplate(r,region).Select(x=>Expand(x,work))).Concat(new[]{"-o",Path.Combine(staged,exeName)}),work,report);
        if(progress!=null) progress.Report(0.97,"Installing your game executable...");
        foreach(var f in r.runtimeFiles) File.Copy(Inside(Package,f.source),Inside(staged,f.target));
        File.WriteAllLines(Path.Combine(staged,markerName),new[]{r.buildId,inputHash,Launcher.Hash(Path.Combine(staged,exeName))});
        string archMarkerName=isJp?"portable-arch-jp.txt":"portable-arch.txt";
        File.WriteAllLines(Path.Combine(staged,archMarkerName),new[]{cpuTier});
        InstallStagedBin(staged,Path.Combine(Launcher.Root,"bin"));
        if(progress!=null) progress.Report(0.99,"Removing temporary preparation files...");
        report("Game prepared. Retained private build cache for future incremental updates.");
        // This unique owned workspace contains only transient generated output.
        try { Directory.Delete(work,true); } catch(IOException) {} catch(UnauthorizedAccessException) {}
        if(progress!=null) progress.Report(1,"Game prepared.");
        } // Cache lease; successful parts survive failed future preparations.
    }
}

// Private, content-checked game build outputs. Never include this cache in releases.
internal sealed class LocalBuildCache : System.IDisposable {
    internal sealed class Dependency { public string path; public string hash; }
    internal sealed class Unit { public int format=1; public string key; public string objectHash; public string seal; public Dependency[] dependencies; }
    internal sealed class GeneratedFile { public string name; public string hash; }
    internal sealed class Generation { public int format=1; public string key; public string seal; public GeneratedFile[] files; }
    readonly string root, generated, portable;
    readonly System.Action<string> report;
    readonly System.IO.FileStream lease;
    readonly System.Collections.Concurrent.ConcurrentDictionary<string,string> hashes=new System.Collections.Concurrent.ConcurrentDictionary<string,string>(System.StringComparer.OrdinalIgnoreCase);
    readonly System.Collections.Concurrent.ConcurrentDictionary<string,string> resolved=new System.Collections.Concurrent.ConcurrentDictionary<string,string>(System.StringComparer.OrdinalIgnoreCase);
    readonly System.Collections.Generic.Dictionary<string,string> shared=new System.Collections.Generic.Dictionary<string,string>(System.StringComparer.OrdinalIgnoreCase);
    internal void SharedDependencies(Dependency[] deps){foreach(var d in deps)shared[d.path]=d.hash;}
    internal Dependency[] UnitDependencies(Dependency[] deps){return deps.Where(d=>!shared.ContainsKey(d.path)).ToArray();}
    static readonly System.Web.Script.Serialization.JavaScriptSerializer json=new System.Web.Script.Serialization.JavaScriptSerializer { MaxJsonLength=16*1024*1024 };
    internal LocalBuildCache(string parent,string generatedRoot,string portableRoot,System.Action<string> log) {
        root=System.IO.Path.Combine(parent,"compile-cache-v1");generated=System.IO.Path.GetFullPath(generatedRoot);portable=System.IO.Path.GetFullPath(portableRoot);report=log;
        Check(parent);System.IO.Directory.CreateDirectory(root);Check(root);
        foreach(string name in new[]{"units","objects","generations","blobs"}) { var p=System.IO.Path.Combine(root,name);System.IO.Directory.CreateDirectory(p);Check(p); }
        var lockPath=System.IO.Path.Combine(root,"cache.lock");Check(lockPath);
        lease=new System.IO.FileStream(lockPath,System.IO.FileMode.OpenOrCreate,System.IO.FileAccess.ReadWrite,System.IO.FileShare.None);
    }
    public void Dispose(){lease.Dispose();}
    static void Check(string path) {
        for(string p=System.IO.Path.GetFullPath(path);p!=null;p=System.IO.Path.GetDirectoryName(p))
            if((System.IO.File.Exists(p)||System.IO.Directory.Exists(p))&&(System.IO.File.GetAttributes(p)&System.IO.FileAttributes.ReparsePoint)!=0)
                throw new System.IO.IOException("Build-cache paths must not be links: "+p);
    }
    static bool Hex(string s){return s!=null&&s.Length==64&&s.All(c=>(c>='0'&&c<='9')||(c>='a'&&c<='f'));}
    internal static string Key(params string[] parts) {
        string input=System.String.Concat(parts.Select(x=>(x??"").Length+":"+(x??"")));
        using(var sha=System.Security.Cryptography.SHA256.Create())return System.BitConverter.ToString(sha.ComputeHash(System.Text.Encoding.UTF8.GetBytes(input))).Replace("-","").ToLowerInvariant();
    }
    internal string Hash(string path){return hashes.GetOrAdd(System.IO.Path.GetFullPath(path),p=>Launcher.Hash(p));}
    string At(string folder,string key,string suffix){if(!Hex(key))throw new System.IO.InvalidDataException("Invalid build cache key.");string p=System.IO.Path.Combine(root,folder,key+suffix);Check(p);return p;}
    static void Atomic(string destination,System.Action<string> write) {
        Check(destination);string temp=System.IO.Path.Combine(System.IO.Path.GetDirectoryName(destination),"."+System.Guid.NewGuid().ToString("N")+".tmp");
        try { write(temp);if(System.IO.File.Exists(destination))System.IO.File.Replace(temp,destination,null);else System.IO.File.Move(temp,destination); }
        finally {if(System.IO.File.Exists(temp))System.IO.File.Delete(temp);}
    }
    string Blob(string folder,string source,string suffix) {
        string digest=Launcher.Hash(source),destination=At(folder,digest,suffix);
        if(!System.IO.File.Exists(destination)||Launcher.Hash(destination)!=digest) {
            try { Atomic(destination,temp=>{System.IO.File.Copy(source,temp);if(Launcher.Hash(temp)!=digest)throw new System.IO.IOException("Build cache copy changed.");}); }
            catch(System.IO.IOException){if(!System.IO.File.Exists(destination)||Launcher.Hash(destination)!=digest)throw;}
        }
        return digest;
    }
    static bool CacheFault(System.Exception e){var agg=e as System.AggregateException;if(agg!=null)return agg.InnerExceptions.Count>0&&agg.InnerExceptions.All(CacheFault);return e is System.IO.IOException||e is System.UnauthorizedAccessException||e is System.ArgumentException||e is System.InvalidOperationException;}
    static bool FileName(string n){return !System.String.IsNullOrEmpty(n)&&n==System.IO.Path.GetFileName(n)&&n.IndexOfAny(new[]{'\\','/',':'})<0;}
    internal bool RestoreGeneration(string key,string destination) {
        bool copying=false;
        try {
            string index=At("generations",key,".json");if(!System.IO.File.Exists(index))return false;
            var entry=json.Deserialize<Generation>(System.IO.File.ReadAllText(index));
            if(entry==null||entry.format!=1||entry.key!=key||entry.files==null||entry.files.Length<3)return false;
            var names=new System.Collections.Generic.HashSet<string>(System.StringComparer.OrdinalIgnoreCase);
            foreach(var f in entry.files) {
                if(f==null||!FileName(f.name)||!(f.name.EndsWith(".cpp")||f.name.EndsWith(".h"))||!names.Add(f.name)||!Hex(f.hash))return false;
            }
            if(entry.seal!=Key(new[]{"generation-v1",key}.Concat(entry.files.Select(f=>f.name+":"+f.hash)).ToArray()))return false;
            if(!names.Contains("dwg2_pch.h")||entry.files.Count(x=>x.name.EndsWith(".cpp"))<2)return false;
            int workers=System.Math.Max(2,System.Math.Min(System.Environment.ProcessorCount,16));
            int valid=1;
            System.Threading.Tasks.Parallel.ForEach(entry.files,new System.Threading.Tasks.ParallelOptions{MaxDegreeOfParallelism=workers},f=>{
                if(System.Threading.Interlocked.CompareExchange(ref valid,0,0)==0)return;
                string blob=At("blobs",f.hash,".blob");
                if(!System.IO.File.Exists(blob)||Launcher.Hash(blob)!=f.hash)System.Threading.Interlocked.Exchange(ref valid,0);
            });
            if(valid==0)return false;
            System.IO.Directory.CreateDirectory(destination);
            // Validate every blob before copying anything into the new build workspace.
            copying=true;
            System.Threading.Tasks.Parallel.ForEach(entry.files,new System.Threading.Tasks.ParallelOptions{MaxDegreeOfParallelism=workers},f=>{
                System.IO.File.Copy(At("blobs",f.hash,".blob"),System.IO.Path.Combine(destination,f.name),false);
            });
            return true;
        } catch(System.Exception e) {if(copying||!CacheFault(e))throw;report("Generated-source cache unavailable; preparing fresh source.");return false;}
    }
    internal void StoreGeneration(string key,string directory) {
        try {
            string[] paths=System.IO.Directory.GetFiles(directory).Where(p=>p.EndsWith(".cpp")||p.EndsWith(".h")).OrderBy(p=>p,System.StringComparer.Ordinal).ToArray();
            var files=new GeneratedFile[paths.Length];
            int workers=System.Math.Max(2,System.Math.Min(System.Environment.ProcessorCount,16));
            System.Threading.Tasks.Parallel.For(0,paths.Length,new System.Threading.Tasks.ParallelOptions{MaxDegreeOfParallelism=workers},i=>{
                files[i]=new GeneratedFile{name=System.IO.Path.GetFileName(paths[i]),hash=Blob("blobs",paths[i],".blob")};
            });
            var entry=new Generation{key=key,files=files,seal=Key(new[]{"generation-v1",key}.Concat(files.Select(f=>f.name+":"+f.hash)).ToArray())};Atomic(At("generations",key,".json"),p=>System.IO.File.WriteAllText(p,json.Serialize(entry),new System.Text.UTF8Encoding(false)));
        } catch(System.Exception e){if(!CacheFault(e))throw;report("Could not retain generated-source cache; the game build can continue.");}
    }
    string Resolve(string name) {
        string existing;if(name!=null&&resolved.TryGetValue(name,out existing))return existing;
        if(System.String.IsNullOrEmpty(name))throw new System.IO.InvalidDataException("Empty cache dependency.");
        string basePath,relative;
        if(name.StartsWith("G/")){basePath=generated;relative=name.Substring(2);}else if(name.StartsWith("P/")){basePath=portable;relative=name.Substring(2);}else throw new System.IO.InvalidDataException("Unknown cache dependency root.");
        if(relative.Length==0||relative.Contains(":")||relative.Contains("\\")||relative.Split('/').Any(x=>x==""||x=="."||x==".."))throw new System.IO.InvalidDataException("Unsafe cache dependency.");
        string path=System.IO.Path.GetFullPath(System.IO.Path.Combine(basePath,relative.Replace('/',System.IO.Path.DirectorySeparatorChar)));Check(path);resolved.TryAdd(name,path);return path;
    }
    string Name(string path) {
        path=System.IO.Path.GetFullPath(path);
        foreach(var pair in new[]{new[]{generated,"G/"},new[]{portable,"P/"}})
            if(path.StartsWith(pair[0].TrimEnd('\\')+"\\",System.StringComparison.OrdinalIgnoreCase))return pair[1]+path.Substring(pair[0].TrimEnd('\\').Length+1).Replace('\\','/');
        throw new System.IO.InvalidDataException("Untracked compiler dependency outside bundled/generated files: "+path);
    }
    internal Dependency[] Dependencies(string depfile,string pch) {
        string text=System.IO.File.ReadAllText(depfile).Replace("\\\r\n","").Replace("\\\n","");int colon=text.IndexOf(':');if(colon<0)throw new System.IO.InvalidDataException("Invalid compiler dependency file.");
        var paths=new System.Collections.Generic.List<string>();var token=new System.Text.StringBuilder();
        for(int i=colon+1;i<=text.Length;++i) {
            char c=i==text.Length?' ':text[i];
            if(c=='\\'&&i+1<text.Length&&(System.Char.IsWhiteSpace(text[i+1])||text[i+1]=='\\'||text[i+1]=='#'||text[i+1]==':'||text[i+1]=='$')){token.Append(text[++i]);continue;}
            if(c=='$'&&i+1<text.Length&&text[i+1]=='$'){token.Append('$');++i;continue;}
            if(System.Char.IsWhiteSpace(c)){if(token.Length>0){paths.Add(token.ToString());token.Clear();}}else token.Append(c);
        }
        var names=new System.Collections.Generic.HashSet<string>(System.StringComparer.OrdinalIgnoreCase);
        foreach(var path in paths) {var full=System.IO.Path.GetFullPath(path);if(pch!=null&&System.String.Equals(full,System.IO.Path.GetFullPath(pch),System.StringComparison.OrdinalIgnoreCase))continue;names.Add(Name(full));}
        if(names.Count==0)throw new System.IO.InvalidDataException("Compiler reported no tracked dependencies.");
        return names.OrderBy(x=>x,System.StringComparer.Ordinal).Select(n=>new Dependency{path=n,hash=Hash(Resolve(n))}).ToArray();
    }
    internal static string DependencyKey(Dependency[] deps){return Key(deps.Select(x=>x.path+":"+x.hash).ToArray());}
    internal bool Reuse(string key,out string output) {
        output=null;
        try {
            string index=At("units",key,".json");if(!System.IO.File.Exists(index))return false;
            Unit entry;lock(json)entry=json.Deserialize<Unit>(System.IO.File.ReadAllText(index));
            if(entry==null||entry.format!=1||entry.key!=key||!Hex(entry.objectHash)||entry.dependencies==null||entry.dependencies.Length==0)return false;
            if(entry.dependencies.Any(d=>d==null||System.String.IsNullOrEmpty(d.path)||!Hex(d.hash))||entry.seal!=Key("unit-v1",key,entry.objectHash,DependencyKey(entry.dependencies)))return false;
            foreach(var d in entry.dependencies) {
                string known;if(shared.TryGetValue(d.path,out known)){if(known!=d.hash)return false;continue;}
                string path=Resolve(d.path);if(!System.IO.File.Exists(path)||Hash(path)!=d.hash)return false;
            }
            string obj=At("objects",entry.objectHash,".obj");if(!System.IO.File.Exists(obj)||Launcher.Hash(obj)!=entry.objectHash)return false;
            output=obj;return true;
        } catch(System.Exception e){if(!CacheFault(e))throw;report("Ignoring an invalid cached game part; it will be rebuilt.");return false;}
    }
    internal void Store(string key,string output,Dependency[] dependencies) {
        try {
            var entry=new Unit{key=key,objectHash=Blob("objects",output,".obj"),dependencies=dependencies};entry.seal=Key("unit-v1",key,entry.objectHash,DependencyKey(dependencies));string text;lock(json)text=json.Serialize(entry);
            Atomic(At("units",key,".json"),p=>System.IO.File.WriteAllText(p,text,new System.Text.UTF8Encoding(false)));
        } catch(System.Exception e){if(!CacheFault(e))throw;report("Could not cache a prepared game part; the completed build can still be installed.");}
    }
}
