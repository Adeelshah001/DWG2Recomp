using System;
using System.Diagnostics;
using System.IO;
using System.Threading;

// A fresh process is essential: the guest, audio and renderer own process-wide
// state. The event is private to this launcher session and never touches saves.
internal static class GameSession {
    internal const string RestartVariable="DWG2_RESTART_EVENT";
    internal static void Run(ProcessStartInfo info,TextWriter log,Func<string> getArguments=null) {
        Run(info,log,getArguments,null);
    }
    internal static void Run(ProcessStartInfo info,TextWriter log,Func<string> getArguments,Action<ProcessStartInfo> prepareLaunch) {
        string name="Local\\DWG2-Restart-"+Guid.NewGuid().ToString("N");
        using(var updates=new UpdateService(Launcher.Root))
        using(var restart=new EventWaitHandle(false,EventResetMode.ManualReset,name)) {
            info.EnvironmentVariables[RestartVariable]=name;
            info.EnvironmentVariables["DWG2_RELEASE_VERSION"]=Launcher.ResolvedVersion;
            info.EnvironmentVariables[UpdateService.EventVariable]=updates.EventName;
            info.EnvironmentVariables[UpdateService.ModalVariable]=updates.ModalName;
            info.EnvironmentVariables["DWG2_LAUNCHER_PID"]=Process.GetCurrentProcess().Id.ToString();
            updates.Start();
            do {
                restart.Reset();
                if(prepareLaunch!=null)prepareLaunch(info);
                if(getArguments!=null)info.Arguments=getArguments();
                using(var p=new Process()) {
                    object gate=new object();p.StartInfo=info;
                    DataReceivedEventHandler record=delegate(object sender,DataReceivedEventArgs e) {
                        if(e.Data!=null)lock(gate){log.WriteLine(e.Data);log.Flush();}
                    };
                    p.OutputDataReceived+=record;p.ErrorDataReceived+=record;
                    p.Start();updates.SetGame(p);
                    try {p.BeginOutputReadLine();p.BeginErrorReadLine();p.WaitForExit();}
                    finally {updates.SetGame(null);}
                    if(p.ExitCode!=0)throw new InvalidOperationException(
                        "The game exited unexpectedly ("+p.ExitCode+", 0x"+
                        unchecked((uint)p.ExitCode).ToString("X8")+"). See the logs folder.");
                }
            } while(!updates.InstallationQueued&&restart.WaitOne(0));
        }
    }
}
