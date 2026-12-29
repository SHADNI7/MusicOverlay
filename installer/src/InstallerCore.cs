using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Reflection;
using System.Security.Cryptography;
using System.Text;
using Microsoft.Win32;

namespace MusicOverlayInstaller {
 public sealed class Item {
  public string Relative,Hash; public long Bytes;
 }
 public sealed class Payload {
  public const string Plugin="music-overlay-native";
  public const string Release="4.2.16";
  public const string CompatibleVersion="33.0.3";
  public const string Ownership=".music-overlay-install.tsv";
  public byte[] Manifest, Archive, PreviousManifest;
  public readonly Dictionary<string,Item> Items=new Dictionary<string,Item>(StringComparer.OrdinalIgnoreCase);
  public readonly Dictionary<string,Item> PreviousItems=new Dictionary<string,Item>(StringComparer.OrdinalIgnoreCase);
  public sealed class OwnershipSpec {
   public string Version; public byte[] Manifest; public Dictionary<string,Item> Items;
  }
  public OwnershipSpec Current {get{return new OwnershipSpec{Version=Release,Manifest=Manifest,Items=Items};}}
  public OwnershipSpec Previous {get{return new OwnershipSpec{Version="4.2.15",Manifest=PreviousManifest,Items=PreviousItems};}}
  static byte[] Resource(string n) {
   using(Stream s=Assembly.GetExecutingAssembly().GetManifestResourceStream(n)){
    if(s==null)throw new InvalidDataException("Пакет установщика неполный: "+n);
    using(var m=new MemoryStream()){s.CopyTo(m);return m.ToArray();}
   }
  }
  static void ParseManifest(byte[] bytes,string version,Dictionary<string,Item> items){
   string[] rows=new UTF8Encoding(false,true).GetString(bytes).Split('\n');
   if(rows.Length<2||rows[0].TrimEnd('\r')!="MusicOverlayOBS/"+version+"/33.0.3/windows-x64")throw new InvalidDataException("Неверная версия пакета.");
   foreach(string raw in rows.Skip(1)){
    string line=raw.TrimEnd('\r'); if(line.Length==0)continue;
    string[] p=line.Split('\t');long n;
    if(p.Length!=3||p[0].Length!=64||!p[0].All(c=>Uri.IsHexDigit(c))||!long.TryParse(p[1],out n)||n<0||n>250000000)throw new InvalidDataException("Повреждён манифест.");
    string rel=Paths.ValidRelative(p[2]); if(rel.Equals(Ownership,StringComparison.OrdinalIgnoreCase)||items.ContainsKey(rel))throw new InvalidDataException("Повторный путь.");
    items.Add(rel,new Item{Relative=rel,Hash=p[0].ToLowerInvariant(),Bytes=n});
   }
   if(!items.ContainsKey(Plugin+".dll")||!items.ContainsKey("data/app/server.cjs")||!items.ContainsKey("data/runtime/node.exe")||items.Count<4)throw new InvalidDataException("Не хватает обязательных компонентов.");
  }
  public Payload(){
   Manifest=Resource("MusicOverlay.PayloadManifest");Archive=Resource("MusicOverlay.PayloadZip");PreviousManifest=Resource("MusicOverlay.PreviousManifest");
   using(var m=new MemoryStream(PreviousManifest,false)){
    if(Paths.Hash(m)!="5f0e5aa62b06a86624b8d8b10d0c2beedba2c070361f08e8401fccea269abcda")throw new InvalidDataException("Манифест предыдущей версии не совпадает с проверенным.");
   }
   ParseManifest(Manifest,Release,Items);ParseManifest(PreviousManifest,"4.2.15",PreviousItems);
   using(var z=new ZipArchive(new MemoryStream(Archive,false),ZipArchiveMode.Read,false)){
    var seen=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
    foreach(var e in z.Entries){
     string n=Paths.ValidRelative(e.FullName);Item item;
     if(!Items.TryGetValue(n,out item)||!seen.Add(n)||e.Length!=item.Bytes)throw new InvalidDataException("Архив не совпадает с манифестом.");
     using(var s=e.Open()){if(Paths.Hash(s)!=item.Hash)throw new InvalidDataException("Контрольная сумма пакета не совпала: "+n);}
    }
    if(seen.Count!=Items.Count)throw new InvalidDataException("Архив неполон.");
   }
  }
  public void Extract(string dest,bool onlyMissing) {
   Paths.AssertNoReparse(dest);
   using(var z=new ZipArchive(new MemoryStream(Archive,false),ZipArchiveMode.Read,false)){
    foreach(var e in z.Entries){
     Item item=Items[e.FullName];string file=Paths.Join(dest,item.Relative);
     if(onlyMissing&&File.Exists(file)){Paths.CheckFile(file,item);continue;}
     string parent=Path.GetDirectoryName(file);Paths.AssertNoReparse(parent);Directory.CreateDirectory(parent);Paths.AssertNoReparse(parent);
     using(Stream a=e.Open())using(var b=new FileStream(file,FileMode.CreateNew,FileAccess.Write,FileShare.None)){a.CopyTo(b);b.Flush(true);}
     Paths.CheckFile(file,item);
    }
   }
   string owner=Paths.Join(dest,Ownership);
   if(onlyMissing&&File.Exists(owner)){if(!File.ReadAllBytes(owner).SequenceEqual(Manifest))throw new IOException("Изменён файл учёта.");}
   else using(var f=new FileStream(owner,FileMode.CreateNew,FileAccess.Write,FileShare.None)){f.Write(Manifest,0,Manifest.Length);f.Flush(true);}
  }
 }
 public static class Paths {
  public static string ValidRelative(string rel){
   if(String.IsNullOrEmpty(rel)||rel.Contains("\\")||rel.StartsWith("/")||rel.Contains(":")||rel.Length>200)throw new InvalidDataException("Недопустимый путь.");
   foreach(string p in rel.Split('/')){
    if(p==""||p=="."||p==".."||p.EndsWith(".")||p.EndsWith(" ")||p.IndexOfAny(Path.GetInvalidFileNameChars())>=0)throw new InvalidDataException("Недопустимый путь.");
    string bare=p.Split('.')[0].ToUpperInvariant();
    if(new[]{"CON","PRN","AUX","NUL","COM1","COM2","COM3","COM4","COM5","COM6","COM7","COM8","COM9","LPT1","LPT2","LPT3","LPT4","LPT5","LPT6","LPT7","LPT8","LPT9"}.Contains(bare))throw new InvalidDataException("Зарезервированный путь.");
   }return rel;
  }
  public static string Full(string p){
   string n=Path.GetFullPath(p);
   if(n.StartsWith(@"\\")||!Path.IsPathRooted(n))throw new IOException("Сетевые и специальные пути не поддерживаются.");
   return n.TrimEnd(Path.DirectorySeparatorChar);
  }
  public static string Join(string root,string relative){
   string basePath=Full(root);string n=Full(Path.Combine(basePath,ValidRelative(relative).Replace('/',Path.DirectorySeparatorChar)));
   if(!n.StartsWith(basePath+Path.DirectorySeparatorChar,StringComparison.OrdinalIgnoreCase))throw new IOException("Выход за пределы пакета.");
   return n;
  }
  public static void AssertNoReparse(string p){
   string n=Full(p);
   for(string cur=n;!String.IsNullOrEmpty(cur);cur=Path.GetDirectoryName(cur)){
    try{
     if((File.GetAttributes(cur)&FileAttributes.ReparsePoint)!=0)throw new IOException("Символьные ссылки и точки перенаправления не поддерживаются: "+cur);
    }catch(FileNotFoundException){}catch(DirectoryNotFoundException){}
   }
  }
  public static string Hash(Stream s){using(var h=SHA256.Create()){return BitConverter.ToString(h.ComputeHash(s)).Replace("-","").ToLowerInvariant();}}
  public static string HashFile(string p){using(var s=new FileStream(p,FileMode.Open,FileAccess.Read,FileShare.Read)){return Hash(s);}}
  public static void CheckFile(string p,Item item){
   AssertNoReparse(p);var f=new FileInfo(p);
   if(!f.Exists||f.Length!=item.Bytes||HashFile(p)!=item.Hash)throw new IOException("Файл отсутствует или изменён: "+item.Relative);
  }
  public static List<string> Files(string dir){
   AssertNoReparse(dir);var files=new List<string>();
   foreach(string p in Directory.GetFiles(dir)){AssertNoReparse(p);files.Add(p);}
   foreach(string p in Directory.GetDirectories(dir)){AssertNoReparse(p);files.AddRange(Files(p));}
   return files;
  }
  public static List<string> Directories(string dir){
   AssertNoReparse(dir);var list=new List<string>();
   foreach(string p in Directory.GetDirectories(dir)){AssertNoReparse(p);list.AddRange(Directories(p));list.Add(p);}return list;
  }
  public static ushort Machine(string p){
   using(var f=File.OpenRead(p))using(var b=new BinaryReader(f)){
    if(f.Length<64||b.ReadUInt16()!=0x5a4d)return 0;f.Position=0x3c;int pe=b.ReadInt32();
    if(pe<64||pe>f.Length-6)return 0;f.Position=pe;if(b.ReadUInt32()!=0x4550)return 0;return b.ReadUInt16();
   }
  }
 }
 public sealed class Target {
  public string Root,Exe,Version,Destination; public bool Portable;
  public static Target From(string input,bool portableOverride) {
   if(String.IsNullOrWhiteSpace(input))throw new IOException("Выберите папку OBS Studio или obs64.exe.");
   string full=Paths.Full(input.Trim().Trim('"'));
   if(File.Exists(full)){
    if(!Path.GetFileName(full).Equals("obs64.exe",StringComparison.OrdinalIgnoreCase)||!Path.GetFileName(Path.GetDirectoryName(full)).Equals("64bit",StringComparison.OrdinalIgnoreCase)||!Path.GetFileName(Path.GetDirectoryName(Path.GetDirectoryName(full))).Equals("bin",StringComparison.OrdinalIgnoreCase))throw new IOException("Нужен файл OBS bin\\64bit\\obs64.exe.");
    full=Paths.Full(Path.GetDirectoryName(Path.GetDirectoryName(Path.GetDirectoryName(full))));
   }
   if(!Directory.Exists(full))throw new IOException("Папка OBS не найдена.");
   Paths.AssertNoReparse(full);
   string exe=Paths.Join(full,"bin/64bit/obs64.exe"),lib=Paths.Join(full,"bin/64bit/obs.dll");
   if(!File.Exists(exe)||!File.Exists(lib))throw new IOException("Нужна полная установка OBS Studio, а не ярлык.");
   Paths.AssertNoReparse(exe);Paths.AssertNoReparse(lib);
   if(Paths.Machine(exe)!=0x8664||Paths.Machine(lib)!=0x8664)throw new IOException("Поддерживается только Windows x64, а не ARM64 или x86.");
   string version=FileVersionInfo.GetVersionInfo(exe).ProductVersion;
   string libVersion=FileVersionInfo.GetVersionInfo(lib).ProductVersion;
   if(!Compatible(version)||!Compatible(libVersion))throw new IOException("Непроверенная версия OBS: "+version+". Поддерживается проверенная "+Payload.CompatibleVersion+" x64.");
   bool portable=portableOverride||File.Exists(Paths.Join(full,"portable_mode"))||File.Exists(Paths.Join(full,"portable_mode.txt"));
   string baseDir=portable?Paths.Join(full,"plugins"):Paths.Join(Environment.GetFolderPath(Environment.SpecialFolder.CommonApplicationData),"obs-studio/plugins");
   Paths.AssertNoReparse(baseDir);
   return new Target{Root=full,Exe=exe,Version=version,Portable=portable,Destination=Paths.Join(baseDir,Payload.Plugin)};
  }
  static bool Compatible(string s){return s==Payload.CompatibleVersion||s==Payload.CompatibleVersion+".0";}
  public static string[] Detect(){
   var candidates=new List<string>();
   foreach(var p in Process.GetProcessesByName("obs64")){
    try{candidates.Add(p.MainModule.FileName);}catch{}finally{p.Dispose();}
   }
   foreach(var hive in new[]{RegistryHive.LocalMachine,RegistryHive.CurrentUser})
    foreach(var view in new[]{RegistryView.Registry64,RegistryView.Registry32})
     try{using(var key=RegistryKey.OpenBaseKey(hive,view)){
      using(var obs=key.OpenSubKey(@"SOFTWARE\OBS Studio"))if(obs!=null){var v=obs.GetValue(null) as string;if(!String.IsNullOrWhiteSpace(v))candidates.Add(v);}
      using(var un=key.OpenSubKey(@"SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall"))if(un!=null)
       foreach(string n in un.GetSubKeyNames())using(var row=un.OpenSubKey(n))if(row!=null&&(row.GetValue("DisplayName","") as string??"").StartsWith("OBS Studio",StringComparison.OrdinalIgnoreCase)){
        string p=row.GetValue("InstallLocation") as string;if(!String.IsNullOrWhiteSpace(p))candidates.Add(p);
       }
     }}catch{}
   foreach(string home in new[]{Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles),Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData)})
    if(!String.IsNullOrEmpty(home))candidates.Add(Path.Combine(home,"obs-studio"));
   var found=new List<string>();
   foreach(var p in candidates)try{var t=From(p,false);if(!found.Contains(t.Root,StringComparer.OrdinalIgnoreCase))found.Add(t.Root);}catch{}
   return found.ToArray();
  }
 }
 public sealed class Engine {
  readonly Payload payload;
  public Engine(Payload p){payload=p;}
  public static void EnsureObsClosed(Target target){
   var processes=Process.GetProcessesByName("obs64");
   try{
    foreach(var proc in processes){
     bool blocks=true;
     // Ordinary ProgramData installation is shared by all regular OBS instances.
     // A portable installation uses its own private plugin folder; another executable
     // path cannot be using the selected instance's plugin directory normally.
     if(target.Portable)try{string running=Paths.Full(proc.MainModule.FileName);blocks=running.Equals(target.Exe,StringComparison.OrdinalIgnoreCase);}catch{blocks=true;}
     if(blocks)throw new IOException("OBS Studio запущен. Закройте выбранный экземпляр OBS обычным способом и повторите. Установщик не завершает OBS принудительно.");
    }
   }finally{foreach(var p in processes)p.Dispose();}
   string ownedNode=Paths.Join(target.Destination,"data/runtime/node.exe");
   var nodes=Process.GetProcessesByName("node");
   try{
    foreach(var proc in nodes){
     string running=null;try{running=Paths.Full(proc.MainModule.FileName);}catch{}
     if(running!=null&&running.Equals(ownedNode,StringComparison.OrdinalIgnoreCase))throw new IOException("Локальный MusicOverlay ещё работает. Закройте OBS или его старый экземпляр обычным способом. Установщик не завершает процессы принудительно.");
    }
   }finally{foreach(var proc in nodes)proc.Dispose();}
  }
  Payload.OwnershipSpec Identify(string dir){
   Paths.AssertNoReparse(dir);
   if(!Directory.Exists(dir))throw new DirectoryNotFoundException("Папка плагина отсутствует.");
   string owner=Paths.Join(dir,Payload.Ownership);if(!File.Exists(owner))throw new IOException("Папка не принадлежит установщику. Ничего не изменено.");
   Paths.AssertNoReparse(owner);byte[] bytes=File.ReadAllBytes(owner);
   foreach(var spec in new[]{payload.Current,payload.Previous})if(bytes.SequenceEqual(spec.Manifest)){VerifyTree(dir,spec);return spec;}
   throw new IOException("Неизвестная или изменённая установка. Ничего не изменено.");
  }
  void VerifyTree(string dir,Payload.OwnershipSpec spec){
   Paths.AssertNoReparse(dir);
   if(!Directory.Exists(dir))throw new DirectoryNotFoundException("Папка плагина отсутствует.");
   string owner=Paths.Join(dir,Payload.Ownership);
   if(!File.Exists(owner)||!File.ReadAllBytes(owner).SequenceEqual(spec.Manifest))throw new IOException("Неизвестная установка. Ничего не изменено.");
   foreach(var item in spec.Items.Values)Paths.CheckFile(Paths.Join(dir,item.Relative),item);
   var known=new HashSet<string>(spec.Items.Keys.Select(n=>Paths.Join(dir,n)),StringComparer.OrdinalIgnoreCase);known.Add(owner);
   var files=Paths.Files(dir);
   if(files.Count!=known.Count||files.Any(n=>!known.Contains(n)))throw new IOException("В папке обнаружены посторонние файлы. Ничего не изменено.");
   var allowedDirs=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
   foreach(string f in known){for(string p=Path.GetDirectoryName(f);!p.Equals(dir,StringComparison.OrdinalIgnoreCase);p=Path.GetDirectoryName(p))allowedDirs.Add(p);}
   if(Paths.Directories(dir).Any(p=>!allowedDirs.Contains(p)))throw new IOException("В папке обнаружены посторонние каталоги. Ничего не изменено.");
  }
  string Temporary(string parent,string kind){return Paths.Join(parent,"."+Payload.Plugin+"-"+kind+"-"+Guid.NewGuid().ToString("N"));}
  void DeleteVerifiedTree(string dir,Payload.OwnershipSpec spec){
   VerifyTree(dir,spec);
   foreach(var item in spec.Items.Values){string p=Paths.Join(dir,item.Relative);Paths.CheckFile(p,item);File.Delete(p);}
   string owner=Paths.Join(dir,Payload.Ownership);
   if(!File.ReadAllBytes(owner).SequenceEqual(spec.Manifest))throw new IOException("Изменён файл учёта.");
   File.Delete(owner);
   foreach(string p in Paths.Directories(dir))Directory.Delete(p,false);
   Directory.Delete(dir,false);
  }
  void ClearPartial(string dir,Payload.OwnershipSpec spec){
   if(!Directory.Exists(dir))return;
   foreach(var item in spec.Items.Values){
    string p=Paths.Join(dir,item.Relative);
    if(File.Exists(p))try{Paths.CheckFile(p,item);File.Delete(p);}catch{}
   }
   string owner=Paths.Join(dir,Payload.Ownership);
   if(File.Exists(owner))try{Paths.AssertNoReparse(owner);if(File.ReadAllBytes(owner).SequenceEqual(spec.Manifest))File.Delete(owner);}catch{}
   foreach(string p in Paths.Directories(dir))try{Directory.Delete(p,false);}catch{}
   try{Directory.Delete(dir,false);}catch{}
  }
  void CopyVerifiedTree(string from,string to,Payload.OwnershipSpec spec,bool onlyMissing){
   VerifyTree(from,spec);Paths.AssertNoReparse(to);Directory.CreateDirectory(to);
   foreach(var item in spec.Items.Values){
    string source=Paths.Join(from,item.Relative),dest=Paths.Join(to,item.Relative);
    if(onlyMissing&&File.Exists(dest)){Paths.CheckFile(dest,item);continue;}
    Paths.CheckFile(source,item);string parent=Path.GetDirectoryName(dest);Paths.AssertNoReparse(parent);Directory.CreateDirectory(parent);Paths.AssertNoReparse(parent);
    using(var a=new FileStream(source,FileMode.Open,FileAccess.Read,FileShare.Read))
    using(var b=new FileStream(dest,FileMode.CreateNew,FileAccess.Write,FileShare.None)){a.CopyTo(b);b.Flush(true);}
    Paths.CheckFile(dest,item);
   }
   string owner=Paths.Join(to,Payload.Ownership);
   if(onlyMissing&&File.Exists(owner)){if(!File.ReadAllBytes(owner).SequenceEqual(spec.Manifest))throw new IOException("Изменён файл учёта.");}
   else using(var f=new FileStream(owner,FileMode.CreateNew,FileAccess.Write,FileShare.None)){f.Write(spec.Manifest,0,spec.Manifest.Length);f.Flush(true);}
   VerifyTree(to,spec);
  }
  public string Status(Target target){
   if(!Directory.Exists(target.Destination))return "Не установлен";
   try{var spec=Identify(target.Destination);return "Установлен MusicOverlay "+spec.Version+(spec.Version!=Payload.Release?" · доступно обновление":"");}
   catch{return "Обнаружена конфликтующая или изменённая папка. Не будет перезаписана.";}
  }
  public string Install(Target target,Action<string> progress=null){
   if(progress!=null)progress("Проверка выбранного OBS и установленных файлов…");
   EnsureObsClosed(target);string dest=target.Destination;Paths.AssertNoReparse(dest);
   Payload.OwnershipSpec old=null;
   if(Directory.Exists(dest)){old=Identify(dest);if(old.Version==Payload.Release)return "Плагин "+Payload.Release+" уже установлен. Файлы проверены.";}
   else if(File.Exists(dest))throw new IOException("Целевой путь занят файлом.");
   string parent=Path.GetDirectoryName(dest);Directory.CreateDirectory(parent);Paths.AssertNoReparse(parent);
   string tmp=Temporary(parent,"stage");Directory.CreateDirectory(tmp);string backup=null;
   try{
    if(progress!=null)progress("Распаковка и проверка контрольных сумм пакета…");payload.Extract(tmp,false);VerifyTree(tmp,payload.Current);if(progress!=null)progress("Пакет проверен. Выполняется безопасная замена файлов…");EnsureObsClosed(target);Paths.AssertNoReparse(parent);
    if(old!=null){
     VerifyTree(dest,old);backup=Temporary(parent,"previous");Directory.Move(dest,backup);
     try{if(Directory.Exists(dest)||File.Exists(dest))throw new IOException("Целевой путь занят.");Directory.Move(tmp,dest);}
     catch(Exception failure){
      try{if(Directory.Exists(dest)||File.Exists(dest))throw new IOException("Путь занят.");Directory.Move(backup,dest);}
      catch{throw new IOException("Обновление не завершилось; предыдущая версия сохранена: "+backup,failure);}
      throw new IOException("Обновление не удалось; точная предыдущая версия восстановлена.",failure);
     }
    }else{
     if(Directory.Exists(dest)||File.Exists(dest))throw new IOException("Целевой путь занят.");Directory.Move(tmp,dest);
    }
   }catch{ClearPartial(tmp,payload.Current);throw;}
   if(progress!=null)progress("Проверен результат. Удаление только старых файлов плагина…");if(backup!=null)try{DeleteVerifiedTree(backup,old);}catch{return "MusicOverlay "+Payload.Release+" установлен. Резерв предыдущей версии остался в "+backup+"; неизвестные файлы не удалены.";}
   return old==null?"Готово. Запустите OBS Studio и откройте «Док-панели → MusicOverlay».":"MusicOverlay обновлён с "+old.Version+" до "+Payload.Release+". Настройки и очередь сохранены.";
  }
  public string Uninstall(Target target,Action<string> progress=null){
   if(progress!=null)progress("Проверка принадлежащих плагину файлов…");
   EnsureObsClosed(target);string dest=target.Destination;Paths.AssertNoReparse(dest);
   if(!Directory.Exists(dest)){if(File.Exists(dest))throw new IOException("Целевой путь занят посторонним файлом.");return "Плагин не установлен. Настройки не удалены.";}
   var spec=Identify(dest);var cleanup=SceneCleanup.Build(target);string parent=Path.GetDirectoryName(dest),tmp=Temporary(parent,"remove"),backup=Temporary(parent,"rollback");
   try{if(progress!=null)progress("Создание проверенной резервной копии для отката…");Directory.CreateDirectory(backup);CopyVerifiedTree(dest,backup,spec,false);EnsureObsClosed(target);VerifyTree(dest,spec);Directory.Move(dest,tmp);}
   catch{ClearPartial(backup,spec);throw;}
   try{if(progress!=null)progress("Удаление только собственных уникальных источников закрытой OBS…");cleanup.Apply(target);EnsureObsClosed(target);if(progress!=null)progress("Удаление только проверенных файлов плагина…");DeleteVerifiedTree(tmp,spec);}
   catch(Exception failure){
    Exception sceneRollback=null;try{cleanup.Rollback();}catch(Exception e){sceneRollback=e;}
    try{
     if(!Directory.Exists(tmp))Directory.CreateDirectory(tmp);
     CopyVerifiedTree(backup,tmp,spec,true);if(Directory.Exists(dest)||File.Exists(dest))throw new IOException("Путь занят.");Directory.Move(tmp,dest);
    }catch{throw new IOException("Удаление не завершилось; резервная копия сохранена: "+backup,failure);}
    try{DeleteVerifiedTree(backup,spec);}catch{}
    if(sceneRollback!=null)throw new IOException("Удаление не завершилось; плагин восстановлен, резервная копия коллекции сохранена. "+sceneRollback.Message,failure);
    throw new IOException("Удаление не удалось; точная предыдущая установка и коллекции восстановлены.",failure);
   }
   try{DeleteVerifiedTree(backup,spec);}catch{return "Плагин удалён. Резерв файлов остался в "+backup+"."+cleanup.Summary();}
   return "Плагин удалён."+cleanup.Summary();
  }
 }
}
