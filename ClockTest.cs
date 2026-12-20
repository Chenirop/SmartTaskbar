using System;
using System.Drawing;
using System.Diagnostics;
using System.Threading;
using System.Windows.Forms;
using System.Runtime.InteropServices;

static class ClockTest
{
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern IntPtr FindWindowEx(IntPtr parent,IntPtr prev,string cls,string title);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern IntPtr GetProp(IntPtr h,string name);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out Rectangle rect);
    [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h,IntPtr after,int x,int y,int w,int height,int flags);
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeout(IntPtr hwnd,uint msg,IntPtr p,IntPtr l,uint flags,uint timeout,out IntPtr result);
    sealed class Field : Form
    {
        protected override bool ShowWithoutActivation => true;
        protected override CreateParams CreateParams
        {
            get { var p=base.CreateParams; p.ExStyle |= 0x08000080; return p; }
        }
    }
    static bool Ready(IntPtr bar, Rectangle screen)
    {
        GetWindowRect(bar,out Rectangle raw);
        return raw.Height==screen.Bottom && raw.Width==screen.Right && raw.Y<screen.Bottom-20;
    }
    static void Pump(int ms)
    {
        var sw = Stopwatch.StartNew();
        while(sw.ElapsedMilliseconds<ms){Application.DoEvents();Thread.Sleep(8);}
    }
    [STAThread] static int Main(string[] args)
    {
        Point original = Cursor.Position;
        Point bottom = new Point(Screen.PrimaryScreen.Bounds.Right-580,Screen.PrimaryScreen.Bounds.Bottom-1);
        bool moved=false;
        try {
            if(args.Length==1 && args[0]=="--hover"){
                Thread.Sleep(850);
                if(Cursor.Position!=original || Control.MouseButtons!=MouseButtons.None) { Console.WriteLine("Pointer active, waiting for normal reveal."); }
                else { Cursor.Position=bottom; moved=true; }
            }
            return Measure(moved?3500:45000);
        } finally { if(moved && Cursor.Position==bottom)Cursor.Position=original; }
    }
    static int Measure(int limit)
    {
        var bar=FindWindowEx(IntPtr.Zero,IntPtr.Zero,"Shell_TrayWnd",null);
        var sensor=FindWindowEx(new IntPtr(-3),IntPtr.Zero,"SmartTaskbar.XAML.Tray.3",null);
        if(bar==IntPtr.Zero || sensor==IntPtr.Zero)return 1;
        var screen=Screen.FromHandle(bar).Bounds;
        var wait=Stopwatch.StartNew();
        for(int attempt=0;attempt<2 && wait.ElapsedMilliseconds<limit;attempt++) {
            while(!Ready(bar,screen) && wait.ElapsedMilliseconds<limit)Thread.Sleep(80);
            if(!Ready(bar,screen))break;
            GetWindowRect(bar,out Rectangle r);
            // Physical offsets measured for this machine's 2560 px primary screen.
            var target=new Rectangle(screen.Right-420,r.Y,420,screen.Bottom-r.Y);
            using(var f = new Field { FormBorderStyle=FormBorderStyle.None, StartPosition=FormStartPosition.Manual,Bounds=target,ShowInTaskbar=false,BackColor=Color.White })
            using(var bmp=new Bitmap(420,target.Height-8))
            using(var g=Graphics.FromImage(bmp)) {
                f.Show();
                SetWindowPos(f.Handle,bar,0,0,0,0,0x13);
                int passed=0;
                foreach(bool white in new[]{true,false}) {
                    f.BackColor=white ? Color.White : Color.Black;
                    Pump(510);
                    if(!Ready(bar,screen))break;
                    g.CopyFromScreen(target.Left,r.Y+4,0,0,bmp.Size);
                    int[] offsets={389,229,197,165,133,105};
                    string[] names={"chevron","update","keyboard","ime","wifi","volume"};
                    bool icons=true;
                    for (int i=0;i<offsets.Length;i++){
                        int ink=0,red=0;
                        for(int y=bmp.Height/2-8;y<bmp.Height/2+8;y++)
                            for(int x=420-offsets[i]-8;x<420-offsets[i]+8;x++){
                                var c=bmp.GetPixel(x,y);
                                if(c.R>c.G+45 && c.R>c.B+45) red++;
                                else if(white?c.R<110:c.R>145) ink++;
                            }
                        Console.WriteLine("{0} {1} ink={2} red={3}",white?"light":"dark",names[i],ink,red);
                        if(ink<6 || (i==1 && red<8))icons=false;
                    }
                    int foreground=0, background=0;
                    for(int y=0;y<bmp.Height;y++) for(int x=311;x<411;x++){
                        int value=bmp.GetPixel(x,y).G;
                        if(white?value<55:value>200) foreground++;
                        if(white?value>235:value<25) background++;
                    }
                    var timings=new double[20];
                    for(int i=0;i<timings.Length;i++){
                        var sw=Stopwatch.StartNew();
                        var ok=SendMessageTimeout(bar,0,IntPtr.Zero,IntPtr.Zero,2,100,out _);
                        timings[i]=ok==IntPtr.Zero ? 100 : sw.Elapsed.TotalMilliseconds;
                        Pump(5);
                    }
                    Array.Sort(timings);
                    Console.WriteLine("Background {0} foreground-pixels={1} unchanged-background-pixels={2} WM_NULL median {3:F2}ms max {4:F2}ms, Black {5}, White {6}",
                        white?"white":"black",foreground,background,timings[10],timings[19],GetProp(sensor,"YL.Black"),GetProp(sensor,"YL.White"));
                    if(icons && foreground>=40 && background>=1000)passed++;
                }
                if(passed==2)return 0;
            }
        }
        Console.WriteLine("No complete test while native bar was open");
        return 2;
    }
}

