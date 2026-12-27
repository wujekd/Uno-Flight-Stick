using HidSharp;
using System.Buffers.Binary;
using System.Runtime.InteropServices;

static class Program
{
    // Native x64 SimConnect C API. The client DLL ships beside the app.
    const string Lib = "SimConnect.dll";
    [DllImport(Lib)] static extern int SimConnect_Open(out IntPtr h, string name, IntPtr wnd, uint msg, IntPtr evt, uint config);
    [DllImport(Lib)] static extern int SimConnect_Close(IntPtr h);
    [DllImport(Lib)] static extern int SimConnect_AddToDataDefinition(IntPtr h, uint definition, string variable, string unit, uint type, float epsilon, uint id);
    [DllImport(Lib)] static extern int SimConnect_RequestDataOnSimObject(IntPtr h, uint request, uint definition, uint obj, uint period, uint flags, uint origin, uint interval, uint limit);
    [DllImport(Lib)] static extern int SimConnect_GetNextDispatch(IntPtr h, out IntPtr data, out uint size);

    static byte[] Report(double bank, double pitch, double throttle)
    {
        byte[] report = new byte[6]; // HidSharp reserves index zero for the unnumbered report ID.
        BinaryPrimitives.WriteInt16LittleEndian(report.AsSpan(1), (short)Math.Round(Math.Clamp(bank,-180,180)*10));
        BinaryPrimitives.WriteInt16LittleEndian(report.AsSpan(3), (short)Math.Round(Math.Clamp(pitch,-90,90)*10));
        report[5]=(byte)Math.Round(Math.Clamp(throttle,0,100));
        return report;
    }

    static HidStream? FindStick()
    {
        foreach (var dev in DeviceList.Local.GetHidDevices(0x1209,0x0001))
        {
            if (dev.GetProductName()=="Uno Flight Stick" && dev.GetMaxFeatureReportLength()==6 &&
                dev.GetMaxInputReportLength()==6 && dev.TryOpen(out HidStream stream)) return stream;
        }
        return null;
    }

    static string step = "Startup";
    static string? logPath;
    static void Log(string message)
    {
        string line = $"[{DateTime.Now:HH:mm:ss}] {message}";
        Console.WriteLine(line);
        if (logPath == null) return;
        try { File.AppendAllText(logPath,line+Environment.NewLine); }
        catch (Exception ex) { logPath=null; Console.WriteLine($"Log unavailable: {ex.Message}"); }
    }

    // Preserve the actual return code, including nonstandard native HRESULTs.
    static void Check(int result)
    {
        if(result<0) throw new COMException("Native call failed",result);
    }
    static string Diagnostic(Exception e) =>
        $"{step} failed | HRESULT 0x{e.HResult:X8} | {e.GetType().Name}: {e.Message}";

    static void Run(HidStream usb)
    {
        step="SimConnect_Open (config 0)";
        Check(SimConnect_Open(out var sim,"Uno Flight Stick",IntPtr.Zero,0,IntPtr.Zero,0));
        try
        {
            Log("SimConnect_Open succeeded.");
            const uint Float64=4, SimFrame=3;
            foreach (var (name,unit) in new[] {("PLANE BANK DEGREES","degrees"),("PLANE PITCH DEGREES","degrees"),
                                               ("GENERAL ENG THROTTLE LEVER POSITION:1","percent")})
            {
                step=$"SimConnect_AddToDataDefinition ({name}, {unit})";
                Check(SimConnect_AddToDataDefinition(sim,1,name,unit,Float64,0,uint.MaxValue));
            }
            step="SimConnect_RequestDataOnSimObject (user aircraft)";
            Check(SimConnect_RequestDataOnSimObject(sim,1,1,0,SimFrame,0,0,0,0));
            Log("Telemetry requested. Waiting for aircraft data.");
            int lastPoll=0;
            bool received=false;
            long lastData=Environment.TickCount64, sent=0;
            var values=new double[3];
            byte[]? pending=null;
            while (Environment.TickCount64-lastData<10000)
            {
                for (int i=0;i<128;i++)
                {
                    step="SimConnect_GetNextDispatch";
                    lastPoll=SimConnect_GetNextDispatch(sim,out var p,out var size);
                    // An empty dispatch queue can also return E_FAIL.
                    if(lastPoll!=0 || p==IntPtr.Zero || size<12) break;
                    int kind=Marshal.ReadInt32(p,8);
                    if (kind==2) { Log("Simulator acknowledged the connection."); continue; }
                    if (kind==3) { Log("Simulator closed. Waiting to reconnect."); return; }
                    if (kind==1 && size>=16)
                    {
                        string detail=size>=24 ? $" sendID={Marshal.ReadInt32(p,16)} index={Marshal.ReadInt32(p,20)}" : "";
                        Log($"SimConnect server exception {Marshal.ReadInt32(p,12)}{detail}. Retrying.");
                        return;
                    }
                    // SIMCONNECT_RECV_SIMOBJECT_DATA starts with ten 32-bit fields.
                    if (kind!=8 || size<64 || Marshal.ReadInt32(p,12)!=1 || Marshal.ReadInt32(p,36)!=3) continue;
                    Marshal.Copy(p+40,values,0,3);
                    if (!values.All(double.IsFinite)) continue;
                    if(!received) Log($"Telemetry received: bank {values[0]:F1} deg, pitch {values[1]:F1} deg, throttle {values[2]:F0}%.");
                    received=true;
                    lastData=Environment.TickCount64;
                    pending=Report(values[0],values[1],values[2]);
                }
                if (pending!=null && Environment.TickCount64-sent>=33)
                {
                    step="USB SetFeature (aircraft telemetry)";
                    usb.SetFeature(pending);
                    if (sent==0) Log("USB telemetry sent to Uno Flight Stick.");
                    sent=Environment.TickCount64;
                    pending=null;
                }
                Thread.Sleep(8);
            }
            Log($"No aircraft data for 10 seconds. Last dispatch poll 0x{lastPoll:X8} (queue may be empty). Retrying.");
        }
        finally { SimConnect_Close(sim); }
    }

    static int Main(string[] args)
    {
        if(args.Contains("--self-test"))
        {
            if (!Report(-12.5,8,61).SequenceEqual(new byte[]{0,131,255,80,0,61}) ||
                !Report(200,-100,110).SequenceEqual(new byte[]{0,8,7,124,252,100})) return 1;
            Console.WriteLine("Telemetry encoding passed.");
            step="SimConnect_Open (config 0)";
            try { Check(unchecked((int)0x80004005)); return 1; }
            catch(COMException e) {
                if(!Diagnostic(e).Contains("SimConnect_Open (config 0) failed | HRESULT 0x80004005")) return 1;
            }
            Check(0);
            Console.WriteLine("Diagnostic formatting passed.");
            return 0;
        }
        if(!OperatingSystem.IsWindows()) return 2;
        using var mutex=new Mutex(true,@"Local\UnoFlightStickBridge",out var first);
        if (!first) { Console.WriteLine("Bridge already running."); return 0; }
        if(args.Contains("--diagnose"))
            logPath=Path.Combine(AppContext.BaseDirectory,"FlightBridge-diagnostics.txt");
        Log("FlightBridge diagnostics v2 | Press Ctrl+C to exit.");
        if(logPath!=null) Log("Saving FlightBridge-diagnostics.txt beside the application.");
        Log($"SimConnect.dll beside application: {File.Exists(Path.Combine(AppContext.BaseDirectory,Lib))}");
        bool? found=null;
        int attempt=0;
        while(true)
        {
            try
            {
                step="USB discovery and open";
                using var usb=FindStick();
                if(usb==null)
                {
                    if(found!=false) Log("Waiting for Uno Flight Stick. No matching HID device opened.");
                    found=false;
                    attempt=0;
                }
                else
                {
                    if(found!=true) Log("Uno Flight Stick detected and opened (1209:0001).");
                    found=true;
                    attempt++;
                    if(args.Contains("--demo"))
                    {
                        step="USB demo";
                        for(int i=0;i<300;i++) {
                            usb.SetFeature(Report(45*Math.Sin(i/30.0),10*Math.Cos(i/30.0),i%101));
                            Thread.Sleep(33);
                        }
                        return 0;
                    }
                    Log($"Attempt {attempt}: connecting to Flight Simulator.");
                    Run(usb);
                }
            }
            catch(Exception e)
            {
                Log(Diagnostic(e));
                if(step.StartsWith("SimConnect_Open") && attempt==1)
                    Log("Check that MSFS is running on this PC. Load a flight and leave this window open.");
                Log("Retrying in 2 seconds.");
            }
            Thread.Sleep(2000);
        }
    }
}
