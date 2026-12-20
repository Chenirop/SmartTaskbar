Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public class YLInfo {
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern IntPtr FindWindowEx(IntPtr parent,IntPtr prev,string cls,string title);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern IntPtr GetProp(IntPtr h,string name);
 public static void Report() {
 var hwnd=FindWindowEx(new IntPtr(-3),IntPtr.Zero,"SmartTaskbar.XAML.Tray.3",null);
 Console.Write("hwnd="+hwnd);
 foreach(var name in new[]{"Glass","Islands","Lines","Clocks","Samples","MaxPixels","Black","White","Icons","Update","DarkIcons","LightIcons"}) Console.Write(" "+name+"="+GetProp(hwnd,"YL."+name));
 Console.WriteLine();
 }
}
'@
[YLInfo]::Report()


