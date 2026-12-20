using System;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Reflection;
using System.Threading;
using System.Windows.Forms;

[assembly: AssemblyTitle("SmartTaskbar · 自适应透明任务栏")]
[assembly: AssemblyProduct("SmartTaskbar")]
[assembly: AssemblyCopyright("GPL-3.0-only · see included sources")]
[assembly: AssemblyVersion("3.0.0.0")]

internal static class Program
{
    internal static bool Active=true, Clear=true;
    internal static bool Closing;
    internal static volatile string Error;
    internal static volatile bool Connecting;
    internal static bool Quiet;
    static int attempted;
    static long started;
    static EventWaitHandle show, quit;
    static readonly Stopwatch clock=Stopwatch.StartNew();
    internal static bool HasConflict=>Bridge.OldVersion || Bridge.OtherTool;
    internal static void Toggle()
    {
        Active=!Active;
        if(Active) {Bridge.Enabled.Set(); if(Bridge.Sensor==IntPtr.Zero)attempted=0;}
        else Bridge.Enabled.Reset();
    }
    internal static void ChangeGlass()
    {
        Clear=!Clear;
        if(Clear)Bridge.Clear.Set(); else Bridge.Clear.Reset();
    }
    internal static void Check(SettingsPanel panel)
    {
        if(quit.WaitOne(0)) {panel.ExitApp();return;}
        if(show.WaitOne(0))panel.Open();
        int pid=Bridge.Shell;
        if(pid==0 || Connecting || !Active || Bridge.Sensor!=IntPtr.Zero || HasConflict)return;
        // Don't create a restart loop if Explorer exits during attachment.
        if(attempted!=0 && pid!=attempted && clock.ElapsedMilliseconds-started<30000) {
            attempted=pid;
            Error="资源管理器刚刚重启，已停止重试。可关闭再打开开关。";
            return;
        }
        if(attempted==pid) {
            if(Error==null && clock.ElapsedMilliseconds-started>8000)Error="未能连接任务栏，请关闭其他美化工具后重试";
            return;
        }
        attempted=pid;
        started=clock.ElapsedMilliseconds;
        Connecting=true; Error=null;
        var thread=new Thread(()=>{
            try {
                int result=Bridge.Attach();
                if(result<0) Error="任务栏连接失败  0x"+result.ToString("X8");
            } catch(Exception e) {
                Error=e is InvalidDataException ? e.Message : "组件加载失败  0x"+e.HResult.ToString("X8");
            } finally {Connecting=false;}
        }){IsBackground=true};
        thread.SetApartmentState(ApartmentState.MTA);
        thread.Start();
    }
    internal static void Export()
    {
        using(var dialog=new SaveFileDialog {FileName="SmartTaskbar-3.0-source.zip",Filter="源代码和许可 (*.zip)|*.zip"})
        if(dialog.ShowDialog()==DialogResult.OK) {
            try{File.WriteAllBytes(dialog.FileName,Bridge.Asset("sources.zip"));}
            catch(Exception e){MessageBox.Show(e.Message,"SmartTaskbar");}
        }
    }
    [STAThread] static void Main(string[] args)
    {
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        string arg=args.Length>0? args[0]:"";
        if(arg=="--export-source"){Export();return;}
        if(Environment.OSVersion.Version.Build<22621 || !Environment.Is64BitOperatingSystem ||
           String.Equals(Environment.GetEnvironmentVariable("PROCESSOR_ARCHITECTURE"),"ARM64",StringComparison.OrdinalIgnoreCase)) {
            MessageBox.Show("SmartTaskbar 适用于 Windows 11 22H2 及更新版本的 x64 电脑。","SmartTaskbar");return;
        }
        Quiet=arg=="--quiet";
        using(show=new EventWaitHandle(false,EventResetMode.AutoReset,Bridge.Key+"Show",out bool first))
        using(quit=new EventWaitHandle(false,EventResetMode.AutoReset,Bridge.Key+"Exit"))
        {
            if(arg=="--exit"){if(!first)quit.Set();return;}
            if(!first){show.Set();return;}
            Bridge.Start();
            try {
                using(var panel=new SettingsPanel())Application.Run(panel);
            }catch(Exception e){MessageBox.Show(e.Message,"SmartTaskbar");}
            finally{Closing=true;Bridge.Stop();}
        }
    }
}
