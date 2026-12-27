using System;
using System.Collections.Generic;
using System.IO.MemoryMappedFiles;
using Kiln;

namespace DeshroudedControls;
#pragma warning disable KILNX033
public sealed class ShroudRootsOptions
{
    [Comment("Off: The Shroud comes back when the root grows back or you load the world again.\nOn: The Shroud a destroyed Shroud Root cleared stays gone, and you can build there.\nOnly the patch around the root itself, for roots destroyed since this version.\nOn a server, the server needs it as well.")]
    [PreviewImage("previews/cleared-shroud.png")]
    public bool ClearedShroudStaysGone { get; set; } = false;
    [Comment("Off: A destroyed Shroud Root clears only a small patch around it.\nOn: Every Shroud Root you destroy clears its whole area for good, on the map too. The more you destroy, the more of the world is free of Shroud.\nAll 79 roots count, the 23 in Elixir Wells too. A place with several roots clears once all of them are destroyed. If you turn this off, the Shroud returns, but your progress is kept.\nOn a server, the server needs it as well.")]
    [PreviewImage("previews/root-areas.png")]
    public bool ShroudRootProgress { get; set; } = false;
    [Comment("Off: Everyone starts fresh. Only Shroud Roots destroyed since you have this mod count.\nOn: Roots that the players in the world destroyed before that count too, and their areas clear at once.\nIt goes by each character, whichever world they did it in: one player who has destroyed them all clears it all. Turning it off takes those areas back.\nNeeds Shroud Root Progress. On a server, the server needs it as well.")]
    [PreviewImage("previews/earlier-roots.png")]
    public bool CountEarlierRoots { get; set; } = false;
}

public sealed class VisibilityOptions
{
    [Comment("How much fog you see in the Shroud: 100% is the game's own, 0% is none. Only the look changes, not the timer or the enemies.\nBelow 2% you can set it in tenths. Not used while Map only or No Shroud at all is on.")]
    [PreviewImage("previews/fog.png")]
    [Range(0, 100, 0.1, Unit = "%")] public double WorldFog { get; set; } = 30;
    [Comment("How much Shroud the HD Map and minimap of The Worst Map Mod show: 100% is all of it, 0% is none.\nThe map settings share this value.")]
    [PreviewImage("previews/map-shroud.png")]
    [Range(0, 100, 1, Unit = "%")] public int MapShroud { get; set; } = 50;
}

public sealed class TimeAndTravelOptions
{
    [Comment("Off: The timer runs down as usual.\nOn: The timer stays full, so the Shroud doesn't hurt you.\nOn a server, the server needs it as well.")]
    public bool UnlimitedTime { get; set; } = true;
    [Comment("Off: Deadly Shroud, above your Flame level, still kills you within seconds.\nOn: The unlimited time counts in deadly Shroud too.\nNeeds Unlimited time.\nOn a server, the server needs it as well.")]
    public bool IncludeDeadlyShroud { get; set; } = false;
    [Comment("Off: No fast travel from inside the Shroud, as in the game.\nOn: You can fast travel out of the Shroud.\nFalling and being under water still prevent it.\nOn a server, the server needs it as well.")]
    public bool FastTravelInShroud { get; set; } = true;
}

public sealed class Preferences
{
[Comment("Off: The Shroud is as the game has it. Your settings are kept.\nOn: The settings below apply.\nA host's rules still apply. Disable both launcher entries to skip loading next time.")]
    public bool Enabled { get; set; } = true;
    [Comment("Off: The settings below decide.\nOn: No fog, no timer even in deadly Shroud, no Shroud sounds, and none on the map. You can fast travel and build in it.\nOverrides the settings below and Map only. On a server without Deshrouded, or with this off there, only the fog goes; Alt+F7 in game says so.")]
    [PreviewImage("previews/no-shroud.png")]
    public bool NoShroud { get; set; } = false;
    [Comment("Off: Deshrouded works in the world and on the map.\nOn: Only the map changes. The world keeps its fog, its timer and its fast travel rule.\nThis is for the HD Map and minimap of The Worst Map Mod.")]
    [PreviewImage("previews/map-only.png")]
    public bool MapOnly { get; set; } = false;
    public ShroudRootsOptions ShroudRoots { get; set; } = new();
    public VisibilityOptions Visibility { get; set; } = new();
    public TimeAndTravelOptions TimeAndTravel { get; set; } = new();
}

#pragma warning restore KILNX033
public sealed class Companion : Mod
{

    static readonly string Id = "deshrouded", Title = "Deshrouded";
    internal record Field(Func<Preferences,int> Read, Action<Preferences,int> Write, int Min, int Max);
    internal static readonly Field[] Fields = {
new(s=>s.Enabled?1:0,(s,v)=>s.Enabled=v!=0,0,1),
        new(s=>s.TimeAndTravel.UnlimitedTime?1:0,(s,v)=>s.TimeAndTravel.UnlimitedTime=v!=0,0,1),
        new(s=>s.TimeAndTravel.IncludeDeadlyShroud?1:0,(s,v)=>s.TimeAndTravel.IncludeDeadlyShroud=v!=0,0,1),
        new(s=>s.TimeAndTravel.FastTravelInShroud?1:0,(s,v)=>s.TimeAndTravel.FastTravelInShroud=v!=0,0,1),
        new(s=>s.MapOnly?1:0,(s,v)=>s.MapOnly=v!=0,0,1),
        new(s=>(int)Math.Round(s.Visibility.WorldFog*10),(s,v)=>s.Visibility.WorldFog=v/10.0,0,1000),
        new(s=>s.Visibility.MapShroud,(s,v)=>s.Visibility.MapShroud=v,0,100),
        new(s=>s.NoShroud?1:0,(s,v)=>s.NoShroud=v!=0,0,1),
        new(s=>s.ShroudRoots.ClearedShroudStaysGone?1:0,(s,v)=>s.ShroudRoots.ClearedShroudStaysGone=v!=0,0,1),
        new(s=>s.ShroudRoots.ShroudRootProgress?1:0,(s,v)=>s.ShroudRoots.ShroudRootProgress=v!=0,0,1),
        new(s=>s.ShroudRoots.CountEarlierRoots?1:0,(s,v)=>s.ShroudRoots.CountEarlierRoots=v!=0,0,1)
    };
    internal static readonly (string id,string label)[] Actions = {
("Toggle","Shroud toggle"),
        ("Menu","Open Shroud settings")
    };
    readonly List<KeyBinding> keys = new();
    readonly List<int> defaults = new();
    readonly int[] last = new int[Fields.Length];
    MemoryMappedFile? file;
    MemoryMappedViewAccessor view = null!;
    ModConfig<Preferences> config = null!;
    long next;
    bool initial = true;
    string written = "";

    public override void OnLoad()
    {
        config=Config.Register<Preferences>(ConfigKind.Client);
        for(int i=0;i<Fields.Length;i++) last[i]=Fields[i].Read(config.Value);
        bool off=last[0]==0;
        int[] saved=LoadSynced();
        ApplySynced(last,saved);
        
        
        file=MemoryMappedFile.CreateOrOpen(@"Local\Greeneye."+Id+".Controls.1."+Environment.ProcessId,1536);
        view=file.CreateViewAccessor(0,1536);
        // A fault-disabled instance can leave its mapping alive until GC.
        // Discard pending requests and key overrides before the new handshake.
        view.WriteArray(0,new byte[1536],0,1536);
        if(off) view.Write(132,1);
        Context.Tick.Pre+=Tick;
    }

    internal static string DefaultKey(int k)
    {
        // Kiln reserves primary mouse clicks for its UI. An empty Kiln
        // binding inherits the native gesture until a replacement is chosen.
        if (k == 0 || (k & 255) is 1 or 2) return "None";
        uint vk = (uint)(k & 255);
        int mods = k >> 8;
        if (vk == 0) {
            int bit = mods & -mods;
            vk = bit == 1 ? 17u : bit == 2 ? 16u : 18u;
            mods &= ~bit;
        }
        string text=new KeyChord(vk,(KeyMods)mods).ToString();
        try { KeyChord.Parse(text); return text; }
        catch(FormatException){ return "None"; }
    }

    internal static int Keyboard(KeyChord c)
    {
        if (c.VirtualKey > 255) return 0; // wheel events belong to map zoom
        int mod = c.VirtualKey switch { 16 => 2, 17 => 1, 18 => 4, _ => 0 };
        return 1 + ((mod == 0 ? (int)c.VirtualKey : 0) | (((int)c.Mods | mod) << 8));
    }

    internal static int Pad(KeyChord c)
    {
        if (!c.IsPad) return 0;
        int bits = 1 << ((int)c.VirtualKey-0x200);
        if ((c.Mods & KeyMods.PadLB)!=0) bits |= 0x100;
        if ((c.Mods & KeyMods.PadRB)!=0) bits |= 0x200;
        if ((c.Mods & KeyMods.PadLT)!=0) bits |= 0x10000;
        if ((c.Mods & KeyMods.PadRT)!=0) bits |= 0x20000;
        return bits;
    }

    internal static bool Sync(MemoryMappedViewAccessor view, Preferences prefs, int[] last, bool initial, bool separateColor=false)
    {
        bool dirty=false;
        for(int i=0;i<Fields.Length;i++){
            if(separateColor && i>=6 && i<=8)continue;
            var f=Fields[i];
            int want=f.Read(prefs), offset=4*(i+1);
            if(want!=last[i] || (initial && i==0 && want==0) ||
               (initial && Id=="continue" && i==1 && want==1)){ // a hidden address stays hidden
                view.Write(128+offset,Math.Clamp(want,f.Min,f.Max)-f.Min+1);
                last[i]=want;
            } else if(view.ReadInt32(128+offset)==0){
                int got=view.ReadInt32(offset);
                if(got==want || got<f.Min || got>f.Max)continue;
                f.Write(prefs,got);
                last[i]=got;
                dirty=true;
            }
        }
        return dirty;
    }

    // The values the native mod last confirmed, kept between game starts in this mod's Kiln data
    // folder. A setting changed in the Kiln launcher while the game was closed differs from them,
    // so the first sync sends it to the mod; a setting that did not change in Kiln follows the
    // mod's own file, as before. With no file yet (first start of this version) the mod's file
    // wins for every setting, so existing settings and hand edits stay.
    const string SyncedHeader = "synced 1";
    string SyncedPath => System.IO.Path.Combine(Context.DataDirectory,"synced-"+PathKey(config.FilePath)+".txt");
    // One memory per settings file: Kiln profiles keep their own settings but share the data folder.
    internal static string PathKey(string path)
    {
        uint h=2166136261;
        foreach(char c in path.ToUpperInvariant()) h=(h^c)*16777619;
        return h.ToString("x8");
    }

    internal static int[] ParseSynced(string text)
    {
        var parts=text.Split((char[]?)null,StringSplitOptions.RemoveEmptyEntries);
        if(parts.Length<2 || parts[0]+" "+parts[1]!=SyncedHeader) return Array.Empty<int>();
        var values=new int[parts.Length-2];
        for(int i=0;i<values.Length;i++)
            if(!int.TryParse(parts[i+2],out values[i])) return Array.Empty<int>();
        return values;
    }

    internal static void ApplySynced(int[] last, int[] saved)
    {
        for(int i=0;i<last.Length && i<saved.Length;i++)
            if(saved[i]>=Fields[i].Min && saved[i]<=Fields[i].Max) last[i]=saved[i];
    }

    // null while a request still waits for the mod's answer: only confirmed values are kept.
    internal static string? Synced(MemoryMappedViewAccessor view, int[] last, List<int>? extra=null)
    {
        for(int i=0;i<last.Length;i++){
            int offset=4*(i+1); // the same slots as Sync
            if(view.ReadInt32(128+offset)!=0) return null;
        }
        var values=new List<int>(last);
        if(extra!=null) values.AddRange(extra);
        return SyncedHeader+" "+string.Join(" ",values);
    }

    int[] LoadSynced()
    {
        try{
            var path=SyncedPath;
            if(!System.IO.File.Exists(path)) return Array.Empty<int>();
            written=System.IO.File.ReadAllText(path).Trim();
            return ParseSynced(written);
        }catch(Exception e){ Log.Warn("Could not read the last synced settings: "+e.Message); return Array.Empty<int>(); }
    }

    void SaveSynced()
    {
        var extra=new List<int>();
        
        string? text=Synced(view,last,extra);
        if(text==null || text==written) return;
        try{ System.IO.Directory.CreateDirectory(Context.DataDirectory); System.IO.File.WriteAllText(SyncedPath,text); written=text; }
        catch(Exception e){ Log.Warn("Could not keep the synced settings: "+e.Message); written=text; }
    }

    void Tick(in TickInfo tick)
    {
        long now=Environment.TickCount64;
        if(now<next)return;
        next=now+150;
        if(view.ReadInt32(0)!=1)return;
        bool dirty=Sync(view,config.Value,last,initial,Id=="radiance");
        
        initial=false;
        if(dirty)config.Save();
        SaveSynced();
        while(keys.Count<Actions.Length){
            int i=keys.Count;
            var a=Actions[i];
            int code=view.ReadInt32(256+i*4);
            var bytes=new byte[128];
            view.ReadArray(1024+i*128,bytes,0,128);
            string extra=System.Text.Encoding.UTF8.GetString(bytes).TrimEnd('\0');
            string primary=DefaultKey(code);
            extra=extra.Replace("Pad:","").Replace("NoPad","").TrimEnd(',', ' ');
            if(primary=="None" && code!=0){
                string native=(code==513?"Shift+Mouse1":"native key");
                extra=native+(extra.Length>0?", "+extra:"");
            }
            string label=a.label+(extra.Length>0?" ("+extra+")":"");
            var key=KeyBindings.Register(Id+"."+a.id,primary,null,label,Title);
            keys.Add(key);
            defaults.Add(primary=="None"?0:code);
        }
        for(int i=0;i<keys.Count;i++){
            var key=keys[i];
            int k=Keyboard(key.KeyboardKey);
            view.Write(512+i*4,k==defaults[i]+1?0:k);
            view.Write(768+i*4,Pad(key.PadKey));
        }
    }

    public override void OnUnload()
    {
        Context.Tick.Pre-=Tick;
        foreach(var key in keys)key.Dispose();
        keys.Clear();
        defaults.Clear();
        view?.Dispose();
        file?.Dispose();
        initial=true;
    }
}


