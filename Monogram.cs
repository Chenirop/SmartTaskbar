using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;

// Design grid in logical pixels. Draw outlines, not system fonts, for stable
// counters at all sizes. Rebuild with an ordinary C# compiler and System.Drawing.
internal static class Monogram
{
    static Color Hex(string c) => ColorTranslator.FromHtml("#"+c);
    static readonly Color Lead=Hex("27282C"), Paper=Hex("FFFDF4");
    static GraphicsPath Script()
    {
        var p=new GraphicsPath();
        p.AddBezier(23.5f,3.1f,20.5f,.9f,13.8f,1.1f,10.4f,4.1f);
        p.AddBezier(10.4f,4.1f,6.6f,7.6f,9,11.1f,14,12.2f);
        p.AddBezier(14,12.2f,22,14,15,18.1f,9.7f,14.2f);
        p.AddLine(9.7f,14.2f,6.8f,17.7f);
        p.AddBezier(6.8f,17.7f,10,21.4f,17.6f,21,21,17.4f);
        p.AddBezier(21,17.4f,24.6f,13.3f,21.2f,10,16.9f,8.9f);
        p.AddBezier(16.9f,8.9f,9,7,16.9f,4.1f,21.5f,6.9f);
        p.CloseFigure();return p;
    }
    static GraphicsPath Dock()
    {
        var p=new GraphicsPath();
        p.AddBezier(4,23,12,22.8f,20,23.3f,27.5f,22.9f);
        p.AddBezier(27.5f,22.9f,30.4f,22.8f,30,29.3f,28,29.3f);
        p.AddBezier(28,29.3f,21,29.2f,12,29.6f,4,29.3f);
        p.AddBezier(4,29.3f,1.6f,29.3f,1.6f,23.1f,4,23);
        p.CloseFigure();return p;
    }
    static void Trace(Graphics g,GraphicsPath path,float weight,Color c)
    {
        using(var pen=new Pen(c,weight){ LineJoin=LineJoin.Round,StartCap=LineCap.Round,EndCap=LineCap.Round })
            g.DrawPath(pen,path);
    }
    static void Pencil(Graphics g,GraphicsPath path,int n,int seed)
    {
        var rng=new Random(seed);
        Func<float> noise=()=>(float)(rng.NextDouble()-.5);
        float w=n<=20?1.75f:n<=32?1.35f:n<64?1.04f:.72f;
        using(var side=(GraphicsPath)path.Clone())
        using(var tr=new Matrix())
        using(var white=new SolidBrush(Paper))
        using(var gray=new SolidBrush(Hex("D6D3CC")))
        {
            tr.Translate(n>=40?1.05f:.4f,n>=40?1.05f:.5f);
            side.Transform(tr);
            Trace(g,side,w+1.25f,Paper);Trace(g,path,w+1.25f,Paper);
            g.FillPath(gray,side);
            if(n>=40){
                var state=g.Save();g.SetClip(side);
                using(var h=new Pen(Lead,.23f))for(float i=-16;i<36;i+=.69f)
                    g.DrawLine(h,i,0,i+21+noise(),32);
                g.Restore(state);
            }
            Trace(g,side,w*.82f,Lead);
            g.FillPath(white,path);
            if(n>=48){
                var state=g.Save();g.SetClip(path);
                using(var h=new Pen(Color.FromArgb(133,Lead),.145f)){
                    for(float i=0;i<64;i+=.62f){
                        var target=path.GetBounds().Bottom;
                        g.DrawLine(h,i-target,target+.2f,i-target+2.35f+noise(),target-1.15f+noise());
                        if(seed==1)g.DrawLine(h,i,9.25f+noise(),i-2.5f,11+noise());
                    }
                }
                g.Restore(state);
                using(var line=(GraphicsPath)path.Clone()){
                    line.Flatten(null,.045f);
                    var pts=line.PathPoints;
                    for(int j=0;j<3;j++){
                        var q=new PointF[pts.Length];
                        for(int i=0;i<pts.Length;i++)q[i]=new PointF(pts[i].X+noise()*.98f,pts[i].Y+noise()*.92f);
                        using(var h=new Pen(Color.FromArgb(144,Lead),.18f){LineJoin=LineJoin.Round})g.DrawPolygon(h,q);
                    }
                }
            }
            Trace(g,path,w,Lead);
        }
    }
    static void Draw(Graphics g,int n)
    {
        using(var s=Script()) Pencil(g,s,n,1);
        using(var bar=Dock()) Pencil(g,bar,n,2);
        using(var ink=new SolidBrush(Lead))
        for(int i=0;i<3;i++){
            float x=16+(i-1)*6;
            if(n<=32)g.FillRectangle(ink,x-1.7f,24.7f,3.4f,3);
            else {
                var state=g.Save();g.TranslateTransform(x,26);g.RotateTransform(i==1?4:-4);
                g.FillRectangle(ink,-1.45f,-1.38f,2.9f,2.76f);
                g.Restore(state);
            }
        }
        if(n>=28){
            using(var mark=new GraphicsPath()){
                mark.AddBezier(27,8,27.2f,10.4f,27.8f,11,29.8f,11.2f);
                mark.AddBezier(29.8f,11.2f,27.6f,11.5f,27.3f,12.3f,27,14.5f);
                mark.AddBezier(27,14.5f,26.7f,12.2f,26,11.5f,24.4f,11.2f);
                mark.AddBezier(24.4f,11.2f,26.4f,10.9f,26.8f,10,27,8);
                using(var w=new SolidBrush(Paper))g.FillPath(w,mark);
                Trace(g,mark,1.55f,Paper);Trace(g,mark,.65f,Lead);
            }
            using(var accent=new GraphicsPath()){
                accent.AddLine(3.2f,7.5f,5.8f,8.6f);accent.StartFigure();
                accent.AddLine(4.5f,4.3f,6.6f,6.2f);accent.StartFigure();
                accent.AddLine(3,11.3f,5.6f,11.1f);
                Trace(g,accent,1.8f,Paper);Trace(g,accent,.78f,Lead);
            }
        }
    }
    static Bitmap Render(int n)
    {
        const int aa=8;
        var result=new Bitmap(n,n,PixelFormat.Format32bppArgb);
        using(var work=new Bitmap(n*aa,n*aa,PixelFormat.Format32bppPArgb))
        using(var g=Graphics.FromImage(work))
        {
            g.ScaleTransform(n*aa/32f,n*aa/32f);
            g.PixelOffsetMode=PixelOffsetMode.Half;
            Draw(g,n);
            // Area downsample on a premultiplied surface so strokes retain
            // their original edge colors over both dark and light desktops.
            for(int y=0;y<n;y++)for(int x=0;x<n;x++)
            {
                int a=0,r=0,green=0,blue=0;
                for(int j=0;j<aa;j++)for(int i=0;i<aa;i++){
                    Color c=work.GetPixel(x*aa+i,y*aa+j);
                    a+=c.A;r+=c.R*c.A;green+=c.G*c.A;blue+=c.B*c.A;
                }
                if(a>0)result.SetPixel(x,y,Color.FromArgb((a+32)/64,r/a,green/a,blue/a));
            }
        }
        return result;
    }
    static void Main()
    {
        int[] sizes={16,20,24,28,32,40,48,64,96,128,256};
        var blobs=new List<byte[]>();
        using(var strip=new Bitmap(600,224))
        using(var g=Graphics.FromImage(strip))
        using(var w=new BinaryWriter(File.Create("app.ico")))
        {
            w.Write((short)0);w.Write((short)1);w.Write((short)sizes.Length);
            int offset=6+sizes.Length*16;
            g.Clear(Hex("252525"));g.FillRectangle(Brushes.White,300,0,300,224);
            foreach(int size in sizes)
            using(var icon=Render(size))
            using(var ms=new MemoryStream())
            {
                icon.Save(ms,ImageFormat.Png);
                var bytes=ms.ToArray();blobs.Add(bytes);
                w.Write((byte)size);w.Write((byte)size);w.Write((short)0);
                w.Write((short)1);w.Write((short)32);w.Write(bytes.Length);w.Write(offset);
                offset+=bytes.Length;
                if(size==128 || size==48 || size==32 || size==24 || size==16) {
                    int cx=size==128?150:size==48?57:size==32?131:size==24?193:248;
                    int cy=size==128?78:182;
                    for(int k=0;k<2;k++)g.DrawImageUnscaled(icon,300*k+cx-size/2,cy-size/2);
                }
            }
            foreach(var bytes in blobs)w.Write(bytes);
            strip.Save("out/monogram.png",ImageFormat.Png);
        }
    }
}




