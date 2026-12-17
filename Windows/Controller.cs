// Regaining Control | Optional Windows companion for EMG_Background.ino
// The board alone sends clicks. This controller never moves the pointer.
using System;
using System.Diagnostics;
using System.Drawing;
using System.IO.Ports;
using System.Management;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;
using System.Threading.Tasks;
using System.Windows.Forms;

sealed class Controller : Form
{
    [DllImport("user32.dll")] static extern bool SetProcessDPIAware();
    [DllImport("user32.dll")] static extern bool RegisterHotKey(IntPtr window, int id, uint modifiers, uint key);
    [DllImport("user32.dll")] static extern bool UnregisterHotKey(IntPtr window, int id);
    const int StopKey = 4108;
    const string WrongBoard = "Check the firmware. This controller requires EMG_Background.ino.";
    enum Mode { Off, Search, Opening, Starting, Waiting, Live }
    Mode state;
    readonly Stopwatch clock = new Stopwatch();
    readonly Timer timer = new Timer { Interval = 35 };
    readonly Color ink = Color.FromArgb(17,40,60), teal = Color.FromArgb(0,115,103), red = Color.FromArgb(167,51,38);
    readonly Label title, note, data;
    readonly Button start, stop;
    readonly float scale;
    SerialPort port;
    int generation, clicks;
    long beat, reading;
    string pending = "";
    bool hotkey;

    [STAThread] static void Main()
    {
        SetProcessDPIAware();
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        using(var window = new Controller())
        {
            Application.ThreadException += delegate { window.Disable("Controller error. Check the setup before restarting."); };
            try { Application.Run(window); } finally { window.Disconnect(); }
        }
    }

    int U(int n) { return (int)Math.Round(n * scale); }
    T Make<T>(string text, int x, int y, int w, int h, int px, bool bold) where T : Control, new()
    {
        var c = new T { Text=text, AutoSize=false, ForeColor=ink, Bounds=new Rectangle(U(x),U(y),U(w),U(h)),
            Font=new Font("Segoe UI",U(px),bold ? FontStyle.Bold : FontStyle.Regular,GraphicsUnit.Pixel) };
        if(c is Label) (c as Label).TextAlign=ContentAlignment.MiddleLeft;
        if(c is Button) {
            var b=c as Button; b.FlatStyle=FlatStyle.Flat; b.FlatAppearance.BorderSize=0;
            b.Cursor=Cursors.Hand; b.ForeColor=Color.White;
        }
        Controls.Add(c);
        return c;
    }
    Controller()
    {
        using(var g=CreateGraphics()) scale=Math.Min(g.DpiX/96f, Screen.PrimaryScreen.WorkingArea.Width/510f);
        AutoScaleMode=AutoScaleMode.None;
        FormBorderStyle=FormBorderStyle.FixedSingle; MaximizeBox=false;
        StartPosition=FormStartPosition.CenterScreen; ClientSize=new Size(U(466),U(336));
        Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
        BackColor=Color.White;
        var top=Make<Label>("     Regaining Control     /     Background EMG",0,0,466,46,16,true);
        top.BackColor=ink; top.ForeColor=Color.White;
        title=Make<Label>("",22,56,422,38,23,true);
        note=Make<Label>("",22,96,422,52,15,false);
        data=Make<Label>("",22,156,422,26,15,true);
        start=Make<Button>("Start",22,194,200,44,16,true);
        stop=Make<Button>("Stop",238,194,206,44,16,true);
        Make<Label>("Stop from any app with Ctrl + Alt + F8",22,249,422,29,16,true);
        Make<Label>("Use the approved setup on battery power. Disconnect electrodes before charging or changing cables.",22,279,422,47,13,false);
        timer.Tick += delegate { Poll(); };
        start.Click += delegate { Begin(); };
        stop.Click += delegate { Disable("Control stopped. Start again only when ready."); };
        FormClosing += delegate { Disconnect(); };
        Disable("Start when ready. An EMG pulse will click at the current pointer position, even in other apps.");
    }
    protected override void WndProc(ref Message m)
    {
        if(hotkey && ((m.Msg==0x312 && m.WParam.ToInt32()==StopKey) ||
           (m.Msg==0x218 && m.WParam.ToInt32()==4) || m.Msg==0x11))
            Disable("Control stopped. Start again only when ready.");
        base.WndProc(ref m);
    }
    static string FindPort()
    {
        string found=null;
        using(var search=new ManagementObjectSearcher("SELECT Name, DeviceID FROM Win32_PnPEntity WHERE PNPClass='Ports' AND Status='OK'"))
        using(var results=search.Get())
        foreach(ManagementBaseObject d in results)
        using(d)
        {
            if(!Regex.IsMatch(Convert.ToString(d["DeviceID"]),@"^USB\\VID_2341&PID_8036[&\\]",RegexOptions.IgnoreCase)) continue;
            var match=Regex.Match(Convert.ToString(d["Name"]),@"\((COM[1-9]\d*)\)$");
            if(!match.Success) continue;
            if(found!=null) throw new ApplicationException("Connect only one Leonardo.");
            found=match.Groups[1].Value;
        }
        if(found==null) throw new ApplicationException("Leonardo not found. Check the USB connection.");
        return found;
    }
    static void CheckPower()
    {
        var b=SystemInformation.PowerStatus;
        if(b.PowerLineStatus!=PowerLineStatus.Offline ||
           (b.BatteryChargeStatus & (BatteryChargeStatus.Charging|BatteryChargeStatus.NoSystemBattery|BatteryChargeStatus.Critical))!=0 ||
           !(b.BatteryLifePercent>=.06f && b.BatteryLifePercent<=1f))
            throw new ApplicationException("Battery power required. Disconnect electrodes before checking power or charging.");
    }
    void Status(Mode next,string heading,string hint)
    {
        state=next;
        Text="EMG  |  "+heading;
        title.Text=heading; title.ForeColor=next==Mode.Live ? red : next==Mode.Off ? ink : teal;
        note.Text=hint;
        start.Enabled=next==Mode.Off; stop.Enabled=!start.Enabled;
        start.BackColor=start.Enabled?teal:Color.Gainsboro;
        stop.BackColor=stop.Enabled?red:Color.Gainsboro;
    }
    async void Begin()
    {
        if(state!=Mode.Off)return;
        int id=++generation;
        try {
            CheckPower();
            hotkey=RegisterHotKey(Handle,StopKey,0x4003,(uint)Keys.F8); // no repeat, Ctrl + Alt
            if(!hotkey) throw new ApplicationException("Ctrl + Alt + F8 is unavailable. Close any other controller and try again.");
            Status(Mode.Search,"Finding Leonardo","Keep your arm relaxed.");
            clock.Restart(); timer.Start();
            string name=await Task.Run<string>(()=>FindPort());
            if(id!=generation || IsDisposed)return;
            CheckPower();
            port=new SerialPort(name,9600){WriteTimeout=100,ReadTimeout=100,DtrEnable=true};
            port.Open();
            pending=""; clicks=0;
            Status(Mode.Opening,"Checking "+name,"Waiting for the background firmware.");
            clock.Restart();
        }catch(Exception ex){
            if(id==generation) Disable(ex is ApplicationException?ex.Message:"Cannot open the board. Close Serial Monitor and any other test window.");
        }
    }
    void Poll()
    {
        if(state==Mode.Off)return;
        try {
            CheckPower();
            long now=clock.ElapsedMilliseconds;
            if(state==Mode.Search) { if(now>8000) Disable("Device search timed out.");return; }
            if(state==Mode.Opening) { if(now>3500){Disable(WrongBoard);return;} }
            else if(now-beat>=900 || now-reading>=1350){Disable("Connection timed out. Check the board.");return;}
            pending+=port.ReadExisting();
            if(pending.Length>1024){Disable("Unexpected serial data.");return;}
            int end;
            while((end=pending.IndexOf('\n'))>=0){
                string line=pending.Substring(0,end).TrimEnd('\r');
                pending=pending.Substring(end+1);
                if(line.Length==0) continue;
                if(line=="OFF CLIP"){Disable("A0 near full scale. Disconnect electrodes and check the circuit.");return;}
                if(state==Mode.Opening) {
                    if(line!="BG4 OFF"){Disable(WrongBoard);return;}
                    Status(Mode.Starting,"Preparing","Relax before the first click.");
                    port.Write("w"); reading=beat=now;
                }else if(line=="WAIT" && state==Mode.Starting) {
                    Status(Mode.Waiting,"Relax to begin","Keep still until the status changes to Live.");
                }else if(line=="LIVE" && state==Mode.Waiting) {
                    Status(Mode.Live,"Live across all apps","Flex once to left-click, then relax. Move the pointer normally. You can minimise this window.");
                }else if(line=="CLICK" && state==Mode.Live){
                    ++clicks;
                }else if(Regex.IsMatch(line,@"^ADC=\d{1,4}$")){
                    int adc=Int32.Parse(line.Substring(4));
                    if(adc>=970){Disable("High A0 input. Disconnect electrodes and check the circuit.");return;}
                    reading=now;
                    data.Text=port.PortName+"     /     A0   "+adc+"     /     Clicks   "+clicks;
                }else {Disable(line=="OFF TIMEOUT"?"Board timed out.":"Board stopped or sent an unexpected reply.");return;}
            }
            if(state==Mode.Starting && now>5000){Disable("Board did not confirm the start request.");return;}
            if(state!=Mode.Opening && now-beat>=200){port.Write(".");beat=now;}
        }catch(Exception ex){Disable(ex is ApplicationException?ex.Message:"Serial connection interrupted. Check the setup.");}
    }
    void Disconnect()
    {
        ++generation;
        timer.Stop();
        var p=port;port=null;
        if(p!=null) {
            try {if(p.IsOpen && state!=Mode.Opening)p.Write("x");}catch{}
            try {p.DtrEnable=false;}catch{}
            try {p.Dispose();}catch{}
        }
        if(hotkey && IsHandleCreated)UnregisterHotKey(Handle,StopKey);
        hotkey=false;
    }
    void Disable(string hint)
    {
        Disconnect();data.Text="Mouse control off";
        Status(Mode.Off,"Off",hint);
    }
}
