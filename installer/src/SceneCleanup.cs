using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace MusicOverlayInstaller {
 // OBS 33.0.3 scene collection v1. A strict bounded parser with byte-preserving
 // span edits: only explicitly owned, unshared Browser Source objects and their
 // single direct scene items are removed. Unknown schemas/comments/duplicate keys
 // fail closed; no broad string replacement, no changes to other OBS profiles.
 internal static class SceneCleanup {
  sealed class Node {
   public char Kind; public int Start,End; public string Text;
   public Dictionary<string,Node> Obj; public List<Node> Arr;
   public Node Get(string k){Node v;return Obj!=null&&Obj.TryGetValue(k,out v)?v:null;}
   public string Str(string k){var n=Get(k);return n!=null&&n.Kind=='s'?n.Text:null;}
   public bool Bool(string k,bool value){var n=Get(k);return n!=null&&n.Kind==(value?'t':'f');}
   public long Int(string k,long fallback=-1){var n=Get(k);long v;return n!=null&&n.Kind=='n'&&Int64.TryParse(n.Text,System.Globalization.NumberStyles.AllowLeadingSign,System.Globalization.CultureInfo.InvariantCulture,out v)?v:fallback;}
  }
  sealed class Parser {
   readonly string s;int p,nodes;
   public Parser(string value){s=value;}
   void Ws(){while(p<s.Length&&(s[p]==' '||s[p]=='\t'||s[p]=='\r'||s[p]=='\n'))p++;}
   void Need(char c){Ws();if(p==s.Length||s[p++]!=c)throw new FormatException("Invalid JSON");}
   string StringToken(){
    Need('"');var b=new StringBuilder();
    while(p<s.Length){char c=s[p++];if(c=='"')return b.ToString();if(c<32)throw new FormatException("Control");
     if(c!='\\'){b.Append(c);continue;}if(p>=s.Length)throw new FormatException("Escape");
     c=s[p++];switch(c){case '"':case '\\':case '/':b.Append(c);break;case 'b':b.Append('\b');break;case 'f':b.Append('\f');break;case 'n':b.Append('\n');break;case 'r':b.Append('\r');break;case 't':b.Append('\t');break;
      case 'u':if(p+4>s.Length)throw new FormatException("Unicode");ushort x;if(!UInt16.TryParse(s.Substring(p,4),System.Globalization.NumberStyles.HexNumber,System.Globalization.CultureInfo.InvariantCulture,out x))throw new FormatException("Unicode");b.Append((char)x);p+=4;break;
      default:throw new FormatException("Escape");}
    }throw new FormatException("String");
   }
   Node Value(int depth){
    if(depth>100||++nodes>300000)throw new FormatException("JSON complexity");
    Ws();if(p>=s.Length)throw new FormatException("EOF");int start=p;char c=s[p];var n=new Node{Start=start};
    if(c=='{'){
     n.Kind='{';n.Obj=new Dictionary<string,Node>(StringComparer.Ordinal);p++;Ws();
     if(p<s.Length&&s[p]=='}')p++;else{while(true){string k=StringToken();Need(':');if(n.Obj.ContainsKey(k))throw new FormatException("Duplicate key");n.Obj.Add(k,Value(depth+1));Ws();if(p>=s.Length)throw new FormatException("EOF");if(s[p]=='}'){p++;break;}Need(',');}}
    }else if(c=='['){
     n.Kind='[';n.Arr=new List<Node>();p++;Ws();
     if(p<s.Length&&s[p]==']')p++;else{while(true){n.Arr.Add(Value(depth+1));Ws();if(p>=s.Length)throw new FormatException("EOF");if(s[p]==']'){p++;break;}Need(',');}}
    }else if(c=='"'){n.Kind='s';n.Text=StringToken();}
    else if(c=='t'||c=='f'||c=='n'){string lit=c=='t'?"true":c=='f'?"false":"null";if(p+lit.Length>s.Length||String.CompareOrdinal(s,p,lit,0,lit.Length)!=0)throw new FormatException("Literal");p+=lit.Length;n.Kind=c=='n'?'0':c;}
    else{
     if(c!='-'&&(c<'0'||c>'9'))throw new FormatException("Number");
     int begin=p;if(s[p]=='-')p++;
     if(p>=s.Length)throw new FormatException("Number");if(s[p]=='0')p++;else{if(s[p]<'1'||s[p]>'9')throw new FormatException("Number");while(p<s.Length&&s[p]>='0'&&s[p]<='9')p++;}
     if(p<s.Length&&s[p]=='.'){p++;int d=p;while(p<s.Length&&s[p]>='0'&&s[p]<='9')p++;if(d==p)throw new FormatException("Number");}
     if(p<s.Length&&(s[p]=='e'||s[p]=='E')){p++;if(p<s.Length&&(s[p]=='+'||s[p]=='-'))p++;int d=p;while(p<s.Length&&s[p]>='0'&&s[p]<='9')p++;if(d==p)throw new FormatException("Number");}
     n.Kind='n';n.Text=s.Substring(begin,p-begin);
    }n.End=p;return n;
   }
   public Node Parse(){var n=Value(0);Ws();if(p!=s.Length)throw new FormatException("Trailing data");return n;}
  }
  sealed class Edit {public int Start,End;}
  sealed class Change {public string File,Hash,Backup,Temp,NewHash;public byte[] Old,New;public bool Applied;}
  internal sealed class Plan {
   readonly List<Change> changes=new List<Change>();public int Removed,Preserved,Unverified;
   public string Summary(){return " Собственных источников удалено: "+Removed+". Неоднозначных оставлено: "+Preserved+". Непроверенных коллекций: "+Unverified+". Настройки, очередь и профили сохранены."+(changes.Count>0?" Резервные копии изменённых коллекций сохранены в plugin_config/music-overlay-native/uninstall-backups.":"");}
   internal void Add(string file,byte[] old,byte[] next){using(var a=new MemoryStream(old))using(var b=new MemoryStream(next))changes.Add(new Change{File=file,Old=old,New=next,Hash=Paths.Hash(a),NewHash=Paths.Hash(b)});}
   public void Apply(Target target){
    if(changes.Count==0)return;
    string config=ConfigRoot(target),back=Paths.Join(config,"plugin_config/music-overlay-native/uninstall-backups");Paths.AssertNoReparse(back);Directory.CreateDirectory(back);
    try{
     foreach(var c in changes){
      Engine.EnsureObsClosed(target);Paths.AssertNoReparse(c.File);if(Paths.HashFile(c.File)!=c.Hash)throw new IOException("Коллекция OBS изменилась во время удаления.");
      c.Temp=Paths.Join(Path.GetDirectoryName(c.File),".music-overlay-stage-"+Guid.NewGuid().ToString("N")+".tmp");
      c.Backup=Paths.Join(back,Path.GetFileName(c.File)+"."+Guid.NewGuid().ToString("N")+".bak");
      Paths.AssertNoReparse(c.Temp);Paths.AssertNoReparse(c.Backup);
      using(var f=new FileStream(c.Temp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){f.Write(c.New,0,c.New.Length);f.Flush(true);}
      File.Replace(c.Temp,c.File,c.Backup);c.Applied=true;
      if(Paths.HashFile(c.File)!=c.NewHash||Paths.HashFile(c.Backup)!=c.Hash)throw new IOException("Контрольная сумма коллекции после записи не совпала.");
     }
    }catch{Rollback();throw;}
   }
   public void Rollback(){
    foreach(var c in changes.AsEnumerable().Reverse()){
     if(c.Applied){
      Paths.AssertNoReparse(c.File);Paths.AssertNoReparse(c.Backup);
      // Restore only if our just-written version is still present. Never overwrite another editor.
      if(!File.Exists(c.File)||Paths.HashFile(c.File)!=c.NewHash||!File.Exists(c.Backup)||Paths.HashFile(c.Backup)!=c.Hash)throw new IOException("Коллекция изменилась извне; резервная копия сохранена: "+c.Backup);
      string restore=Paths.Join(Path.GetDirectoryName(c.File),".music-overlay-restore-"+Guid.NewGuid().ToString("N")+".tmp");
      File.Copy(c.Backup,restore,false);File.Replace(restore,c.File,null);
      if(Paths.HashFile(c.File)!=c.Hash)throw new IOException("Не удалось восстановить коллекцию: "+c.Backup);
      c.Applied=false;
     }
     if(c.Temp!=null&&File.Exists(c.Temp)){Paths.AssertNoReparse(c.Temp);if(Paths.HashFile(c.Temp)==c.NewHash)File.Delete(c.Temp);}
    }
   }
  }
  static string ConfigRoot(Target t){return t.Portable?Paths.Join(t.Root,"config/obs-studio"):Paths.Join(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),"obs-studio");}
  static bool Eq(Node n,string a){return n!=null&&n.Kind=='s'&&String.Equals(n.Text,a,StringComparison.Ordinal);}
  static bool GuidString(string s){Guid g;return s!=null&&Guid.TryParseExact(s,"D",out g);}
  static bool EmptyArray(Node n){return n==null||n.Arr!=null&&n.Arr.Count==0;}
  static bool Owned(Node s,out string name,out string uuid){
   name=s.Str("name");uuid=s.Str("uuid");
   var m=s.Get("private_settings");var cfg=s.Get("settings");
   if(m==null||m.Str("musicOverlayOwner")!="music-overlay-native"||cfg==null||cfg.Obj==null||!GuidString(uuid)||name==null)return false;
   string kind=m.Str("musicOverlayKind");long port=m.Int("musicOverlayPort");
   if((kind!="player"&&kind!="overlay"&&kind!="next")||port<17831||port>17931||s.Str("id")!="browser_source"||s.Str("versioned_id")!="browser_source")return false;
   string expected="MusicOverlay — "+(kind=="player"?"Плеер":kind=="next"?"Следующий трек":"Плашка");
   if(name!=expected&&!Regex.IsMatch(name,"^"+Regex.Escape(expected)+@" \(([2-9]|[1-9][0-9]|100)\)$"))return false;
   string ownedUuid=m.Str("musicOverlayOwnedUuid"),created=m.Str("musicOverlayCreatedVersion");
   bool legacy=ownedUuid==null&&created==null;
   if(kind=="next"&&(legacy||(created!="4.2.5"&&created!="4.2.6"&&created!="4.2.7"&&created!="4.2.8"&&created!="4.2.9"&&created!="4.2.10"&&created!="4.2.11"&&created!="4.2.12"&&created!="4.2.13"&&created!="4.2.14"&&created!="4.2.15"&&created!="4.2.16")))return false;
   if(!legacy&&(ownedUuid!=uuid||(created!="4.2.2"&&created!="4.2.3"&&created!="4.2.4"&&created!="4.2.5"&&created!="4.2.6"&&created!="4.2.7"&&created!="4.2.8"&&created!="4.2.9"&&created!="4.2.10"&&created!="4.2.11"&&created!="4.2.12"&&created!="4.2.13"&&created!="4.2.14"&&created!="4.2.15"&&created!="4.2.16")))return false;
   var mk=new HashSet<string>(new[]{"musicOverlayOwner","musicOverlayKind","musicOverlayPort","musicOverlayOwnedUuid","musicOverlayCreatedVersion"},StringComparer.Ordinal);
   if(m.Obj==null||m.Obj.Keys.Any(x=>!mk.Contains(x)))return false;
   var keys=new HashSet<string>(new[]{"is_local_file","url","width","height","shutdown","restart_when_active","webpage_control_level","reroute_audio"},StringComparer.Ordinal);
   if(cfg.Obj.Count!=keys.Count||cfg.Obj.Keys.Any(x=>!keys.Contains(x)))return false;
   if(cfg.Str("url")!="http://127.0.0.1:"+port.ToString(System.Globalization.CultureInfo.InvariantCulture)+"/"+kind||!cfg.Bool("is_local_file",false)||!cfg.Bool("shutdown",true)||!cfg.Bool("restart_when_active",false)||cfg.Int("webpage_control_level")!=0||!cfg.Bool("reroute_audio",kind=="player"))return false;
   if(cfg.Int("width")<200||cfg.Int("width")>8192||cfg.Int("height")<(kind=="next"?64:200)||cfg.Int("height")>8192)return false;
   if(!EmptyArray(s.Get("filters")))return false;
   var hot=s.Get("hotkeys");if(hot!=null&&(hot.Obj==null||hot.Obj.Values.Any(n=>!EmptyArray(n))))return false;
   return true;
  }
  static bool Reference(Node n,Node skip1,Node skip2,string uuid,string name){
   if(n==skip1||n==skip2)return false;
   if(n.Kind=='s'&&(n.Text==uuid||n.Text==name))return true;
   if(n.Obj!=null){foreach(var kv in n.Obj){if(kv.Key==uuid||kv.Key==name||Reference(kv.Value,skip1,skip2,uuid,name))return true;}}
   if(n.Arr!=null){foreach(var v in n.Arr)if(Reference(v,skip1,skip2,uuid,name))return true;}
   return false;
  }
  static void RemoveSpans(Node array,HashSet<Node> remove,List<Edit> edits){
   var a=array.Arr;for(int i=0;i<a.Count;){if(!remove.Contains(a[i])){i++;continue;}int first=i;while(i<a.Count&&remove.Contains(a[i]))i++;int last=i-1;
    if(first==0&&last==a.Count-1){edits.Add(new Edit{Start=array.Start+1,End=array.End-1});}
    else if(i<a.Count)edits.Add(new Edit{Start=a[first].Start,End=a[i].Start});
    else edits.Add(new Edit{Start=a[first-1].End,End=a[last].End});
   }
  }
  public static Plan Build(Target target){
   var plan=new Plan();string dir=Paths.Join(ConfigRoot(target),"basic/scenes");if(!Directory.Exists(dir))return plan;
   Paths.AssertNoReparse(dir);
   foreach(string file in Directory.GetFiles(dir,"*.json",SearchOption.TopDirectoryOnly)){
    try{
     Paths.AssertNoReparse(file);var fi=new FileInfo(file);if(fi.Length<2||fi.Length>20*1024*1024){plan.Unverified++;continue;}
     byte[] original=File.ReadAllBytes(file);bool bom=original.Length>=3&&original[0]==239&&original[1]==187&&original[2]==191;
     var utf8=new UTF8Encoding(false,true);string text=utf8.GetString(original,bom?3:0,original.Length-(bom?3:0));
     var root=new Parser(text).Parse();var sources=root.Get("sources");var groups=root.Get("groups");
     if(root.Int("version")!=1||sources==null||sources.Arr==null||groups==null||groups.Arr==null){plan.Unverified++;continue;}
     var edits=new List<Edit>();var removedSources=new HashSet<Node>();var removals=new Dictionary<Node,HashSet<Node>>();
     foreach(var source in sources.Arr){
      var own=source.Get("private_settings");if(own==null||own.Str("musicOverlayOwner")!="music-overlay-native")continue;
      string name,uuid;if(!Owned(source,out name,out uuid)){plan.Preserved++;continue;}
      if(sources.Arr.Count(n=>n.Str("uuid")==uuid||n.Str("name")==name)!=1){plan.Preserved++;continue;}
      var refs=new List<Tuple<Node,Node>>();
      foreach(var scene in sources.Arr.Where(n=>n.Str("id")=="scene")){
       var settings=scene.Get("settings");var items=settings==null?null:settings.Get("items");if(items==null||items.Arr==null)continue;
       foreach(var item in items.Arr)if(item.Str("source_uuid")==uuid&&item.Str("name")==name)refs.Add(Tuple.Create(items,item));
      }
      if(refs.Count!=1||Reference(root,source,refs.Count==1?refs[0].Item2:null,uuid,name)){plan.Preserved++;continue;}
      var a=refs[0].Item1;var b=refs[0].Item2;HashSet<Node> set;if(!removals.TryGetValue(a,out set)){set=new HashSet<Node>();removals.Add(a,set);}set.Add(b);removedSources.Add(source);
     }
     if(removedSources.Count==0)continue;
     RemoveSpans(sources,removedSources,edits);foreach(var kv in removals)RemoveSpans(kv.Key,kv.Value,edits);
     var result=new StringBuilder(text);int end=text.Length;
     foreach(var e in edits.OrderByDescending(x=>x.Start)){if(e.Start<0||e.End>end||e.Start>=e.End)throw new FormatException("Overlapping edits");result.Remove(e.Start,e.End-e.Start);end=e.Start;}
     string updated=result.ToString();var verified=new Parser(updated).Parse();var vsrc=verified.Get("sources");
     if(vsrc==null||vsrc.Arr==null||vsrc.Arr.Count!=sources.Arr.Count-removedSources.Count)throw new FormatException("Verification");
     foreach(var x in removedSources)if(Reference(verified,null,null,x.Str("uuid"),x.Str("name")))throw new FormatException("Remaining ownership reference");
     byte[] bytes=utf8.GetBytes(updated);if(bom)bytes=new byte[]{239,187,191}.Concat(bytes).ToArray();
     plan.Add(file,original,bytes);plan.Removed+=removedSources.Count;
    }catch(Exception e){if(e is OutOfMemoryException)throw;plan.Unverified++;}
   }
   return plan;
  }
 }
}
