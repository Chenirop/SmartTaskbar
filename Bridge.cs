using System;
using System.IO;
using System.Diagnostics;
using System.Security.Cryptography;
using System.Threading;
using System.Reflection;
using System.Runtime.InteropServices;

internal static class Bridge {
    [DllImport("user32.dll",CharSet=CharSet.Unicode)]
    static extern IntPtr FindWindowEx(IntPtr parent,IntPtr prev,string cls,string title);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)]
    internal static extern IntPtr GetProp(IntPtr h,string name);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr window,out int pid);
    [DllImport("user32.dll")] static extern IntPtr GetShellWindow();
    [DllImport("Windows.UI.Xaml.dll", ExactSpelling=true,CharSet=CharSet.Unicode)]
    [DefaultDllImportSearchPaths(DllImportSearchPath.System32)]
    static extern int InitializeXamlDiagnosticsEx(string endpoint,int pid,string diagnostics,string component,Guid cls,string data);
    internal static IntPtr Sensor=>FindWindowEx(new IntPtr(-3),IntPtr.Zero,"SmartTaskbar.XAML.Tray.3",null);
    internal static bool OldVersion=>
        FindWindowEx(new IntPtr(-3),IntPtr.Zero,"Windhawk.YingLan.Sampler",null)!=IntPtr.Zero ||
        FindWindowEx(new IntPtr(-3),IntPtr.Zero,"YingLan.XAML.Tray.3",null)!=IntPtr.Zero;
    internal static bool OtherTool=>FindWindowEx(IntPtr.Zero,IntPtr.Zero,"TrayWindow","TranslucentTB")!=IntPtr.Zero;
    internal static int Shell {
        get {
            int pid,shell;
            GetWindowThreadProcessId(FindWindowEx(IntPtr.Zero,IntPtr.Zero,"Shell_TrayWnd",null),out pid);
            GetWindowThreadProcessId(GetShellWindow(),out shell);
            return pid>0 && pid==shell ? pid:0;
        }
    }
    internal const string Key=@"Local\SmartTaskbar.Tray.3.";
    internal static EventWaitHandle Alive,Enabled,Clear;
    internal static void Start() {
        Alive=new EventWaitHandle(true,EventResetMode.ManualReset,Key+"Alive");
        Enabled=new EventWaitHandle(true,EventResetMode.ManualReset,Key+"Enabled");
        Clear=new EventWaitHandle(true,EventResetMode.ManualReset,Key+"Clear");
        Alive.Set(); Enabled.Set(); Clear.Set();
    }
    internal static void Stop() {
        Enabled.Reset(); Clear.Reset(); Alive.Reset();
        for (int i=0;i<40 && Sensor!=IntPtr.Zero;i++)Thread.Sleep(35);
        Alive.Dispose(); Enabled.Dispose(); Clear.Dispose();
    }
    internal static string Cache=>Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"SmartTaskbar","3");
    internal static byte[] Asset(string key) {
        using(var source=Assembly.GetExecutingAssembly().GetManifestResourceStream(key))
        using(var m=new MemoryStream()) { source.CopyTo(m);return m.ToArray(); }
    }
    static string Id(byte[] data) {
        using(var hash=SHA256.Create()) return BitConverter.ToString(hash.ComputeHash(data)).Replace("-","");
    }
    static FileStream Component() {
        var bytes=Asset("SmartTaskbar.Xaml.dll");
        string digest=Id(bytes);
        Directory.CreateDirectory(Cache);
        string path=Path.Combine(Cache,"SmartTaskbar.Xaml."+digest.Substring(0,16)+".dll");
        if (!File.Exists(path)) {
            string temp=Path.Combine(Cache,Guid.NewGuid().ToString("N")+".tmp");
            using(var s=new FileStream(temp,FileMode.CreateNew,FileAccess.Write,FileShare.None))s.Write(bytes,0,bytes.Length);
            File.Move(temp,path);
        }
        var file=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read);
        if(Id(File.ReadAllBytes(path))!=digest) { file.Dispose();throw new InvalidDataException("内置组件校验失败。"); }
        return file;
    }
    internal static int Attach() {
        int pid=Shell;
        if(pid==0 || OtherTool || OldVersion)return unchecked((int)0x800700aa);
        using(var proc=Process.GetProcessById(pid)) {
            string explorer=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows),"explorer.exe");
            if(!string.Equals(proc.MainModule.FileName,explorer,StringComparison.OrdinalIgnoreCase))throw new InvalidOperationException("当前桌面未使用系统资源管理器。");
        }
        var cls=new Guid("dd062c21-b476-4fb6-947f-73a2f5458513");
        using(var file=Component()) {
            int result=0;
            for(int i=1;i<=64 && Shell==pid && Alive.WaitOne(0);i++) {
                result=InitializeXamlDiagnosticsEx("VisualDiagConnection"+i,pid,"",file.Name,cls,"SmartTaskbar.Tray.3");
                if(result!=unchecked((int)0x80070490)) return result;
            }
            return result;
        }
    }
}
