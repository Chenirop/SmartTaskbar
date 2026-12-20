using System;
using System.Threading;
static class Check {
    [MTAThread] static int Main(){
        Bridge.Start();
        try {
            Console.WriteLine("Shell {0}, old {1}, other {2}",Bridge.Shell,Bridge.OldVersion,Bridge.OtherTool);
            int result=Bridge.Attach();
            Console.WriteLine("Result={0:X8}",result);
            if(result<0)return 1;
            for(int i=0;i<12;i++) {
                Thread.Sleep(500);
                IntPtr h=Bridge.Sensor;
                Console.Write("h={0} ",h);
                foreach(string s in new[]{"Islands","Glass","Clocks","Icons","Samples"})Console.Write(s+"="+Bridge.GetProp(h,"YL."+s)+" ");
                Console.WriteLine();
                if(i==6)Bridge.Enabled.Reset();
                if(i==8)Bridge.Enabled.Set();
            }
            return 0;
        } finally { Bridge.Stop(); Console.WriteLine("Exited, h={0}",Bridge.Sensor); }
    }
}
