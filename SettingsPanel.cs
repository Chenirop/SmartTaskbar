using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Runtime.InteropServices;
using System.Windows.Forms;

internal static class PaintKit
{
    internal static readonly Color Base = Color.FromArgb(19,24,33);
    internal static readonly Color Board = Color.FromArgb(30,37,49);
    internal static readonly Color Ink = Color.FromArgb(242,246,251);
    internal static readonly Color Muted = Color.FromArgb(166,181,200);
    internal static readonly Color Mint = Color.FromArgb(101,233,209);
    internal static void Box(Graphics g, Color color, float x, float y, float w, float h, float r)
    {
        float d = 2*r;
        using(var path = new GraphicsPath())
        using(var brush = new SolidBrush(color))
        {
            path.AddArc(x,y,d,d,180,90);
            path.AddArc(x+w-d,y,d,d,270,90);
            path.AddArc(x+w-d,y+h-d,d,d,0,90);
            path.AddArc(x,y+h-d,d,d,90,90);
            path.CloseFigure();
            g.FillPath(brush,path);
        }
    }

    internal static void Label(Graphics g,string s,float x,float y,float size,Color color,
        bool bold = false,bool center = false,string face="Microsoft YaHei UI")
    {
        using(var f = new Font(face,size,bold ? FontStyle.Bold : FontStyle.Regular, GraphicsUnit.Pixel))
        using(var b = new SolidBrush(color))
        using(var fmt = new StringFormat(StringFormat.GenericTypographic))
        {
            fmt.Alignment = center ? StringAlignment.Center : StringAlignment.Near;
            fmt.LineAlignment = StringAlignment.Center;
            g.DrawString(s,f,b,new PointF(x,y),fmt);
        }
    }
}

internal sealed class Pill : Button
{
    public bool Selected, Toggle;
    bool over;
    internal Pill(string name)
    {
        AccessibleName = Text = name;
        Cursor = Cursors.Hand;
        TabStop = true;
        FlatStyle = FlatStyle.Flat;
        FlatAppearance.BorderSize = 0;
        BackColor = PaintKit.Base;
        DoubleBuffered = true;
    }
    protected override void OnMouseEnter(EventArgs e) { over=true; Invalidate(); base.OnMouseEnter(e); }
    protected override void OnMouseLeave(EventArgs e) { over=false; Invalidate(); base.OnMouseLeave(e); }
    protected override void OnPaint(PaintEventArgs e)
    {
        var g = e.Graphics;
        g.SmoothingMode = SmoothingMode.AntiAlias;
        g.TextRenderingHint = System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
        g.Clear(BackColor);
        float z = Height / (Toggle ? 26f : 36f);
        g.ScaleTransform(z,z);
        float w = Width / z;
        Color active = over ? Color.FromArgb(143,246,227) : PaintKit.Mint;
        Color other = over ? Color.FromArgb(58,71,90) : Color.FromArgb(39,48,63);
        if (Toggle)
        {
            PaintKit.Box(g,Selected ? active : Color.FromArgb(78,91,110),0,0,w,26,13);
            using(var b = new SolidBrush(Selected ? PaintKit.Base : PaintKit.Ink))
                g.FillEllipse(b,Selected ? w-22 : 4,4,18,18);
        }
        else
        {
            PaintKit.Box(g,Selected ? active : other,0,0,w,36,9);
            PaintKit.Label(g,Text,w/2,17.5f,14,Selected ? PaintKit.Base : PaintKit.Ink,Selected,true);
        }
        if (Focused && ShowFocusCues)
            ControlPaint.DrawFocusRectangle(g,new Rectangle(4,4,(int)w-8,Toggle ? 18 : 28));
    }
}

internal sealed class SettingsPanel : Form
{
    [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h,int attr,ref int val,int size);

    [DllImport("user32.dll")] static extern uint GetDpiForWindow(IntPtr h);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern IntPtr FindWindow(string cls,string title);
    [DllImport("user32.dll")] static extern int GetSystemMetricsForDpi(int metric,uint dpi);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern uint PrivateExtractIcons(
        string path,int index,int width,int height,out IntPtr handle,IntPtr ids,uint count,uint flags);
    [DllImport("user32.dll")] static extern bool DestroyIcon(IntPtr handle);
    internal static Icon AppMark(int size)
    {
        IntPtr handle;
        if (PrivateExtractIcons(Application.ExecutablePath,0,size,size,out handle,IntPtr.Zero,1,0)==1 &&
            handle!=IntPtr.Zero)
        {
            try { using(var icon=Icon.FromHandle(handle)) return (Icon)icon.Clone(); }
            finally { DestroyIcon(handle); }
        }
        return Icon.ExtractAssociatedIcon(Application.ExecutablePath);
    }
    readonly Icon trayMark;
    float scale=1;
    readonly Pill toggle = new Pill("自动变色") { Toggle=true };
    readonly Pill glass = new Pill("透明任务栏") { Toggle=true };
    readonly Pill stop = new Pill("退出程序");
    readonly Timer refresh = new Timer {Interval=850};
    readonly NotifyIcon tray;
    readonly ContextMenuStrip menu = new ContextMenuStrip();
    string status="正在检查任务栏";
    bool active;
    internal SettingsPanel(bool preview=false)
    {
        Text="SmartTaskbar  ·  独立版";
        Icon=AppMark(32);
        FormBorderStyle=FormBorderStyle.FixedSingle;
        MinimizeBox=MaximizeBox=false;
        StartPosition=FormStartPosition.CenterScreen;
        AutoScaleMode=AutoScaleMode.None;
        BackColor=PaintKit.Base;
        DoubleBuffered=true;
        ClientSize=new Size(432,366);
        Controls.AddRange(new Control[]{toggle,glass,stop});
        if(preview)
        {
            // Rendering tests have no controller, IPC events or tray icon.
            Opacity=0;
            ShowInTaskbar=false;
            Shown+=(o,e)=>UpdateState();
            FormClosed+=(o,e)=>{refresh.Dispose();menu.Dispose();};
            return;
        }
        toggle.Click+=(o,e)=>{ Program.Toggle(); UpdateState(); };
        glass.Click+=(o,e)=>{ Program.ChangeGlass();UpdateState(); };
        stop.Click+=(o,e)=>ExitApp();
        uint dpi=GetDpiForWindow(FindWindow("Shell_TrayWnd",null));
        trayMark=AppMark(Math.Max(16,GetSystemMetricsForDpi(49,dpi==0?96u:dpi)));
        tray=new NotifyIcon{Icon=trayMark,Text="SmartTaskbar · 自适应透明任务栏",ContextMenuStrip=menu};
        tray.MouseClick+=(o,e)=>{if(e.Button==MouseButtons.Left)Open();};
        menu.Items.Add("打开 SmartTaskbar",null,(o,e)=>Open());
        var pause=menu.Items.Add("暂停",null,(o,e)=>{Program.Toggle();UpdateState();});
        menu.Opening+=(o,e)=>pause.Text=Program.Active?"暂停并恢复原样":"继续运行";
        menu.Items.Add("导出源码与许可",null,(o,e)=>Program.Export());
        menu.Items.Add(new ToolStripSeparator());
        menu.Items.Add("退出 SmartTaskbar",null,(o,e)=>ExitApp());
        refresh.Tick+=(o,e)=>{ Program.Check(this);if(!IsDisposed && Visible)UpdateState(); };
        Shown+=(o,e)=>{
            tray.Visible=true;
            if(Program.Quiet)Hide();
            Program.Check(this);
            UpdateState();
            refresh.Start();
        };
        FormClosing+=(o,e)=>{if(!Program.Closing && e.CloseReason==CloseReason.UserClosing){e.Cancel=true;Hide();}};
        FormClosed+=(o,e)=>{refresh.Dispose();tray.Visible=false;tray.Dispose();trayMark.Dispose();menu.Dispose();};
    }
    internal void Open(){Show();Activate();UpdateState();}
    internal void ExitApp(){Program.Closing=true;Close();}
    void UpdateState()
    {
        IntPtr h=Bridge.Sensor;
        active=Program.Active;
        int clocks=Bridge.GetProp(h,"YL.Clocks").ToInt32();
        int icons=Bridge.GetProp(h,"YL.Icons").ToInt32();
        int clear=Bridge.GetProp(h,"YL.Glass").ToInt32();
        status= !active ? "已暂停，使用 Windows 原有外观" :
          Bridge.OldVersion ? "请先退出旧版任务栏工具" :
          Bridge.OtherTool ? "请先退出 TranslucentTB，本程序已内置透明效果" :
          h==IntPtr.Zero ? Program.Error??"正在连接 Windows 任务栏…" :
          clocks==0 ? "正在识别控件，请检查系统版本和高对比度设置" :
          Program.Clear && clear==0 ? "已连接，未检测到可调整的任务栏背景" :
          "已识别 "+clocks+" 个时间和日期控件  ·  "+icons+" 个系统图标";
        toggle.Selected=active;
        toggle.AccessibleDescription=active?"已开启":"已关闭";
        glass.Selected=Program.Clear && active;
        glass.Enabled=active;
        glass.AccessibleDescription=glass.Selected?"已开启":"已关闭";
        Invalidate(true);
    }
    protected override void OnHandleCreated(EventArgs e)
    {
        base.OnHandleCreated(e);
        int dark=1;
        DwmSetWindowAttribute(Handle,20,ref dark,4);
        LayoutAt(GetDpiForWindow(Handle));
    }
    protected override void WndProc(ref Message m)
    {
        base.WndProc(ref m);
        if(m.Msg==0x2e0)LayoutAt((uint)(m.WParam.ToInt64()&65535));
    }
    void LayoutAt(uint dpi)
    {
        scale=dpi/96f;
        ClientSize=new Size((int)(432*scale),(int)(366*scale));
        glass.Bounds=Rectangle.Round(new RectangleF(358*scale,244*scale,48*scale,26*scale));
        stop.Bounds=Rectangle.Round(new RectangleF(308*scale,308*scale,98*scale,36*scale));
        toggle.Bounds=Rectangle.Round(new RectangleF(358*scale,32*scale,48*scale,26*scale));
    }
    protected override void OnPaint(PaintEventArgs e)
    {
        base.OnPaint(e);
        var g=e.Graphics;
        g.ScaleTransform(scale,scale);
        g.SmoothingMode=SmoothingMode.AntiAlias;
        g.TextRenderingHint=System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
        var muted=PaintKit.Muted;
        PaintKit.Label(g,"时钟与图标自动变色",26,32,21,PaintKit.Ink,true);
        PaintKit.Label(g,status,26,64,13,active ? PaintKit.Mint : muted);
        PaintKit.Box(g,PaintKit.Board,26,92,380,125,14);
        var now=DateTime.Now;
        for(int i=0;i<2;i++){
            int x=42+180*i;
            var ink=i==0 ? Color.Black : Color.White;
            PaintKit.Label(g,i==0?"浅色背景 · 黑字":"深色背景 · 白字",x,115,13,muted);
            PaintKit.Box(g,i==0?Color.White:Color.FromArgb(9,12,20),x,135,168,66,10);
            PaintKit.Label(g,"\uE971",x+17,168,13,ink,false,true,"Segoe Fluent Icons");
            PaintKit.Label(g,"\uE701",x+39,168,16,ink,false,true,"Segoe Fluent Icons");
            PaintKit.Label(g,"\uE767",x+61,168,16,ink,false,true,"Segoe Fluent Icons");
            PaintKit.Label(g,now.ToString("HH:mm"),x+117,155,17,ink,true,true,"Segoe UI");
            PaintKit.Label(g,now.ToString("yyyy/MM/dd"),x+117,181,13,ink,false,true,"Segoe UI");
        }
        PaintKit.Label(g,"透明任务栏",26,246,16,PaintKit.Ink,true);
        PaintKit.Label(g,"关闭后恢复系统底色，时钟与图标继续变色。",26,272,13,muted);
        PaintKit.Label(g,"关闭窗口后，程序会在托盘继续运行。",26,326,13,muted);
    }
}
