using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Windows.Forms;
static class Preview {
    [STAThread] static int Main() {
        Application.SetUnhandledExceptionMode(UnhandledExceptionMode.ThrowException);
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        try {
            foreach(int px in new[]{16,20,24,28,32,40,48,64,96,128,256})
            using(var mark=SettingsPanel.AppMark(px)) {
                if(mark.Width!=px || mark.Height!=px) throw new Exception("Icon size mismatch at "+px);
            }
            Console.WriteLine("PASS: all 11 icon sizes are available.");
            using (var panel = new SettingsPanel(preview:true)) {
                panel.Show();
                Application.DoEvents();
                using(var bitmap = new Bitmap(panel.Width,panel.Height)) {
                    panel.DrawToBitmap(bitmap,new Rectangle(Point.Empty,bitmap.Size));
                    bitmap.Save("preview.png",ImageFormat.Png);
                }
                panel.Close();
                Application.DoEvents();
                if (!panel.IsDisposed) throw new Exception("Preview did not close");
            }
            Console.WriteLine("PASS: isolated preview opened, rendered and closed.");
            return 0;
        } catch(Exception e) {Console.Error.WriteLine(e);return 1;}
    }
}
