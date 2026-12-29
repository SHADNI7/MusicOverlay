using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Windows.Forms;
using System.Threading.Tasks;
using System.Reflection;
[assembly:AssemblyTitle("MusicOverlay — установщик плагина OBS")]
[assembly:AssemblyProduct("MusicOverlay")]
[assembly:AssemblyCompany("SHADNI")]
[assembly:AssemblyVersion("4.2.16.0")]
[assembly:AssemblyFileVersion("4.2.16.0")]
namespace MusicOverlayInstaller {
 public static class Shape {
  public static GraphicsPath Round(RectangleF r,float radius) {
   var p=new GraphicsPath();float a=Math.Min(radius*2,Math.Min(r.Width,r.Height));if(a<1){p.AddRectangle(r);return p;}
   p.AddArc(r.X,r.Y,a,a,180,90);p.AddArc(r.Right-a,r.Y,a,a,270,90);p.AddArc(r.Right-a,r.Bottom-a,a,a,0,90);p.AddArc(r.X,r.Bottom-a,a,a,90,90);p.CloseFigure();return p;
  }
  public static Color Tint(Color c,int delta){return Color.FromArgb(Math.Max(0,Math.Min(255,c.R+delta)),Math.Max(0,Math.Min(255,c.G+delta)),Math.Max(0,Math.Min(255,c.B+delta)));}
 }
 public sealed class RoundPanel:Panel {
  public Color Fill=Color.FromArgb(30,40,47), Border=Color.FromArgb(52,68,76);
  public int Radius=14;
  public RoundPanel(){DoubleBuffered=true;ResizeRedraw=true;BackColor=Color.Transparent;}
  protected override void OnPaintBackground(PaintEventArgs e){
   base.OnPaintBackground(e);e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;
   using(var p=Shape.Round(new RectangleF(1,1,Math.Max(1,Width-2),Math.Max(1,Height-2)),Radius))
   using(var b=new SolidBrush(Fill))using(var pen=new Pen(Border,1)){e.Graphics.FillPath(b,p);e.Graphics.DrawPath(pen,p);}
  }
 }
 public sealed class RoundButton:Button {
  public Color Fill=Color.FromArgb(35,119,128),Border=Color.FromArgb(91,163,164);
  bool hover,down;
  public RoundButton(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw|ControlStyles.SupportsTransparentBackColor,true);FlatStyle=FlatStyle.Flat;FlatAppearance.BorderSize=0;UseVisualStyleBackColor=false;Cursor=Cursors.Hand;BackColor=Color.Transparent;}
  protected override void OnPaint(PaintEventArgs e){
   e.Graphics.Clear(Parent is RoundPanel?((RoundPanel)Parent).Fill:(Parent==null?Color.FromArgb(21,27,34):Parent.BackColor));e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;
   Color fill=Enabled?(down?Shape.Tint(Fill,-12):hover?Shape.Tint(Fill,12):Fill):Color.FromArgb(44,52,59);
   Color border=Enabled?Border:Color.FromArgb(64,72,80);
   using(var p=Shape.Round(new RectangleF(1,1,Math.Max(1,Width-2),Math.Max(1,Height-2)),Math.Max(9,Height/3)))
   using(var b=new SolidBrush(fill))using(var pen=new Pen(border)){e.Graphics.FillPath(b,p);e.Graphics.DrawPath(pen,p);}
   Color text=Enabled?ForeColor:Color.FromArgb(161,170,177);
   TextRenderer.DrawText(e.Graphics,Text,Font,ClientRectangle,text,TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter|TextFormatFlags.EndEllipsis|TextFormatFlags.SingleLine);
   if(Focused&&ShowFocusCues&&Enabled){using(var p=Shape.Round(new RectangleF(4,4,Math.Max(1,Width-8),Math.Max(1,Height-8)),8))using(var pen=new Pen(Color.FromArgb(255,215,132))){pen.DashStyle=DashStyle.Dot;e.Graphics.DrawPath(pen,p);}}
  }
  protected override void OnMouseEnter(EventArgs e){hover=true;Invalidate();base.OnMouseEnter(e);}
  protected override void OnMouseLeave(EventArgs e){hover=false;down=false;Invalidate();base.OnMouseLeave(e);}
  protected override void OnMouseDown(MouseEventArgs e){down=true;Invalidate();base.OnMouseDown(e);}
  protected override void OnMouseUp(MouseEventArgs e){down=false;Invalidate();base.OnMouseUp(e);}
  protected override void OnEnabledChanged(EventArgs e){Invalidate();base.OnEnabledChanged(e);}
  protected override void OnGotFocus(EventArgs e){Invalidate();base.OnGotFocus(e);}
  protected override void OnLostFocus(EventArgs e){Invalidate();base.OnLostFocus(e);}
 }
 public sealed class InlineProgress:Control {
  readonly Timer ticker;int phase,value;bool running;
  public InlineProgress(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw|ControlStyles.SupportsTransparentBackColor,true);BackColor=Color.Transparent;TabStop=false;AccessibleRole=AccessibleRole.ProgressBar;AccessibleName="Ход операции";ticker=new Timer{Interval=45};ticker.Tick+=delegate{phase=(phase+Math.Max(2,Width/45))%(Math.Max(1,Width)+Math.Max(10,Width/3));Invalidate();};}
  public int Value{get{return value;}set{this.value=Math.Max(0,Math.Min(100,value));Invalidate();}}
  public bool Busy{get{return running;}set{running=value;phase=0;if(value)ticker.Start();else ticker.Stop();Invalidate();}}
  protected override void OnPaint(PaintEventArgs e){base.OnPaint(e);e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;RectangleF rect=new RectangleF(0,0,Math.Max(1,Width-1),Math.Max(1,Height-1));using(var outline=Shape.Round(rect,Math.Max(2,Height/2F)))using(var back=new SolidBrush(Color.FromArgb(43,58,66)))using(var frame=new Pen(Color.FromArgb(67,83,91))){e.Graphics.FillPath(back,outline);e.Graphics.DrawPath(frame,outline);var clip=e.Graphics.Save();e.Graphics.SetClip(outline);if(running){int span=Math.Max(10,Width/3);using(var b=new SolidBrush(Color.FromArgb(104,207,186)))e.Graphics.FillRectangle(b,phase-span,0,span,Height);}else if(value>0){using(var b=new SolidBrush(value==100?Color.FromArgb(116,204,155):Color.FromArgb(91,179,164)))e.Graphics.FillRectangle(b,0,0,Width*value/100F,Height);}e.Graphics.Restore(clip);}}
  protected override void Dispose(bool disposing){if(disposing)ticker.Dispose();base.Dispose(disposing);}
 }
 // Draw the exact version as a centered glyph outline, independent of the native Label
 // preferred-height/ellipsis behavior at different DPI. Actual ink bounds are measured,
 // then fitted inside the rounded badge with generous physical padding on both axes.
 public sealed class VersionBadge:Control {
  public Color Fill=Color.FromArgb(32,55,59),Border=Color.FromArgb(69,118,117);
  public float LayoutScale=1F;public RectangleF LastInkBounds{get;private set;}public string PaintedText{get;private set;}public float LastFit{get;private set;}
  public VersionBadge(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw|ControlStyles.SupportsTransparentBackColor,true);BackColor=Color.Transparent;TabStop=false;AccessibleRole=AccessibleRole.StaticText;Font=new Font("Segoe UI",10F,FontStyle.Bold);}
  GraphicsPath Glyph(Graphics g){var p=new GraphicsPath();if(!String.IsNullOrEmpty(Text)){using(var format=(StringFormat)StringFormat.GenericTypographic.Clone()){format.FormatFlags|=StringFormatFlags.NoWrap|StringFormatFlags.NoClip;p.AddString(Text,Font.FontFamily,(int)FontStyle.Bold,Math.Max(1F,Font.SizeInPoints*g.DpiY/72F),PointF.Empty,format);}}return p;}
  public Size MeasureBadge(float scale){using(var g=CreateGraphics())using(var glyph=Glyph(g)){RectangleF ink=glyph.GetBounds();return new Size(Math.Max((int)Math.Ceiling(106*scale),(int)Math.Ceiling(ink.Width+28*scale)),Math.Max((int)Math.Ceiling(36*scale),(int)Math.Ceiling(ink.Height+16*scale)));}}
  protected override void OnPaint(PaintEventArgs e){base.OnPaint(e);e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;RectangleF rect=new RectangleF(1,1,Math.Max(1,Width-2),Math.Max(1,Height-2));using(var borderPath=Shape.Round(rect,Math.Max(10F,Height*.37F)))using(var b=new SolidBrush(Fill))using(var pen=new Pen(Border)){e.Graphics.FillPath(b,borderPath);e.Graphics.DrawPath(pen,borderPath);}
   using(var glyph=Glyph(e.Graphics)){RectangleF ink=glyph.GetBounds();if(ink.Width<=0||ink.Height<=0){LastInkBounds=RectangleF.Empty;PaintedText="";LastFit=0;return;}float px=Math.Min(Width/4F,Math.Max(8F,12*LayoutScale)),py=Math.Min(Height/4F,Math.Max(5F,7*LayoutScale));float fit=Math.Min(1F,Math.Min(Math.Max(1F,Width-px*2)/ink.Width,Math.Max(1F,Height-py*2)/ink.Height));float dx=(Width-ink.Width*fit)/2F-ink.X*fit,dy=(Height-ink.Height*fit)/2F-ink.Y*fit;using(var m=new Matrix(fit,0,0,fit,dx,dy))glyph.Transform(m);LastInkBounds=glyph.GetBounds();PaintedText=Text;LastFit=fit;using(var fg=new SolidBrush(ForeColor))e.Graphics.FillPath(fg,glyph);}
  }
  protected override void OnTextChanged(EventArgs e){AccessibleName="Версия "+Text;Invalidate();base.OnTextChanged(e);}
  protected override void OnFontChanged(EventArgs e){Invalidate();base.OnFontChanged(e);}
 }
 public sealed class SetupForm:Form {
  readonly Payload payload;readonly Engine engine;readonly float? layoutScaleOverride;bool layoutDone;const int LogicalWidth=620,LogicalHeight=536;int operationId;bool acceptingFeedback;
  ComboBox path;CheckBox portable;RichTextBox status,destination;Label notice;Panel noticeHost;Label outcomeTitle,brandTitle;VersionBadge versionBadge;RoundButton install,uninstall,browse;
  InlineProgress progress;bool busy;readonly ToolTip tips=new ToolTip();
  static Color Bg=Color.FromArgb(15,23,29),Card=Color.FromArgb(25,36,43),Ink=Color.FromArgb(235,243,246),Dim=Color.FromArgb(172,187,193),Accent=Color.FromArgb(35,123,128),Gold=Color.FromArgb(237,191,106);
  Label MakeLabel(string text,Point p,Size sz,Color c,float fs=10F,bool bold=false){return new Label{Text=text,Location=p,Size=sz,ForeColor=c,Font=new Font("Segoe UI",fs,bold?FontStyle.Bold:FontStyle.Regular),BackColor=Color.Transparent,AutoEllipsis=true};}
  RichTextBox Readout(string text,Point p,Size sz,Color c,float fs,bool bold=false){return new RichTextBox{Text=text,Location=p,Size=sz,ForeColor=c,Font=new Font("Segoe UI",fs,bold?FontStyle.Bold:FontStyle.Regular),BackColor=Card,BorderStyle=BorderStyle.None,ReadOnly=true,Multiline=true,WordWrap=true,DetectUrls=false,HideSelection=true,ScrollBars=RichTextBoxScrollBars.Vertical,TabStop=true};}
  static Image Logo(){using(var s=Assembly.GetExecutingAssembly().GetManifestResourceStream("MusicOverlay.LogoPng")){if(s==null)return null;using(var im=Image.FromStream(s))return new Bitmap(im);}}
  public SetupForm(Payload p,string initialPath=null,bool initialPortable=false,float? testLayoutScale=null){
   payload=p;engine=new Engine(p);layoutScaleOverride=testLayoutScale;
   Text="MusicOverlay 4.2 · Установка плагина OBS";Font=new Font("Segoe UI",10F);BackColor=Bg;ForeColor=Ink;
   AutoScaleMode=AutoScaleMode.None;ClientSize=new Size(LogicalWidth,LogicalHeight);AutoScroll=true;
   StartPosition=FormStartPosition.CenterScreen;FormBorderStyle=FormBorderStyle.FixedDialog;MaximizeBox=false;
   using(var s=Assembly.GetExecutingAssembly().GetManifestResourceStream("MusicOverlay.AppIcon"))if(s!=null)using(var icon=new Icon(s)){Icon=(Icon)icon.Clone();}
   var logo=new PictureBox{Location=new Point(16,12),Size=new Size(50,50),SizeMode=PictureBoxSizeMode.Zoom,Image=Logo(),BackColor=Bg};Controls.Add(logo);
   brandTitle=MakeLabel("MusicOverlay",new Point(77,4),new Size(420,48),Ink,20F,true);brandTitle.AutoEllipsis=false;Controls.Add(brandTitle);
   var subtitle=MakeLabel("Нативная док-панель · автоматическое распознавание музыки",new Point(79,50),new Size(525,24),Dim,9.5F);subtitle.AutoEllipsis=false;Controls.Add(subtitle);
   versionBadge=new VersionBadge{Text="v"+Assembly.GetExecutingAssembly().GetName().Version.ToString(3),Location=new Point(498,12),Size=new Size(106,36),ForeColor=Gold};Controls.Add(versionBadge);
   var panel=new RoundPanel{Location=new Point(16,78),Size=new Size(588,205),Radius=16,Fill=Card};Controls.Add(panel);
   var targetHeading=MakeLabel("01  ·  Выберите OBS Studio",new Point(13,6),new Size(562,27),Ink,11.5F,true);targetHeading.AutoEllipsis=false;panel.Controls.Add(targetHeading);
   var targetHint=MakeLabel("Windows x64 · проверенная версия OBS 33.0.3",new Point(13,34),new Size(562,22),Dim,9F);targetHint.AutoEllipsis=false;panel.Controls.Add(targetHint);
   var field=new RoundPanel{Location=new Point(12,56),Size=new Size(450,40),Radius=10,Fill=Color.FromArgb(229,238,240),Border=Color.FromArgb(94,147,149)};panel.Controls.Add(field);
   path=new ComboBox{Location=new Point(8,5),Size=new Size(433,28),Font=new Font("Segoe UI",9.5F),DropDownStyle=ComboBoxStyle.DropDown,FlatStyle=FlatStyle.Flat,BackColor=Color.FromArgb(229,238,240),ForeColor=Bg,TabIndex=0,AccessibleName="Путь к OBS Studio"};
   foreach(string s in Target.Detect())path.Items.Add(s);
   if(path.Items.Count>0)path.SelectedIndex=0;field.Controls.Add(path);
   browse=MakeButton("Обзор…",new Point(472,56),new Size(104,40),Color.FromArgb(50,66,74),Color.FromArgb(85,109,117));browse.TabIndex=1;panel.Controls.Add(browse);
   browse.Click+=delegate{using(var d=new OpenFileDialog{Title="Выберите bin\\64bit\\obs64.exe",Filter="OBS Studio (obs64.exe)|obs64.exe",CheckFileExists=true,CheckPathExists=true})
     if(d.ShowDialog(this)==DialogResult.OK){if(!path.Items.Contains(d.FileName))path.Items.Add(d.FileName);path.SelectedIndex=path.Items.IndexOf(d.FileName);RefreshTarget();}};
   portable=new CheckBox{Text="Переносная (Portable) версия OBS",Location=new Point(13,101),Size=new Size(562,24),ForeColor=Ink,BackColor=Color.Transparent,TabIndex=2};panel.Controls.Add(portable);
   destination=Readout("",new Point(13,127),new Size(562,43),Dim,9.5F);destination.AccessibleName="Папка назначения";destination.TabIndex=3;panel.Controls.Add(destination);
   status=Readout("",new Point(13,175),new Size(562,24),Gold,10F,true);status.AccessibleName="Состояние установки";status.TabIndex=4;panel.Controls.Add(status);
   var action=new RoundPanel{Location=new Point(16,292),Size=new Size(588,91),Radius=16,Fill=Card};Controls.Add(action);
   var actionHeading=MakeLabel("02  ·  Установка, обновление или удаление",new Point(13,6),new Size(562,24),Ink,10F,true);actionHeading.AutoEllipsis=false;action.Controls.Add(actionHeading);
   var actionHint=MakeLabel("Перед изменениями закройте выбранный OBS Studio.",new Point(13,29),new Size(562,21),Dim,9F);actionHint.AutoEllipsis=false;action.Controls.Add(actionHint);
   install=MakeButton("Установить",new Point(12,50),new Size(276,34),Accent,Color.FromArgb(100,184,179));install.TabIndex=5;install.AccessibleName="Установить или обновить MusicOverlay";
   uninstall=MakeButton("Удалить плагин",new Point(300,50),new Size(276,34),Color.FromArgb(74,54,60),Color.FromArgb(115,79,86));uninstall.TabIndex=6;uninstall.AccessibleName="Удалить плагин MusicOverlay";
   action.Controls.Add(install);action.Controls.Add(uninstall);
   var resultPanel=new RoundPanel{Location=new Point(16,392),Size=new Size(588,112),Radius=16,Fill=Card};Controls.Add(resultPanel);
   outcomeTitle=MakeLabel("03  ·  Готов к работе",new Point(13,6),new Size(562,24),Ink,10F,true);outcomeTitle.AutoEllipsis=false;resultPanel.Controls.Add(outcomeTitle);
   noticeHost=new Panel{Location=new Point(13,31),Size=new Size(562,51),BackColor=Card,AutoScroll=true,TabStop=true,TabIndex=7,AccessibleName="Результат операции"};resultPanel.Controls.Add(noticeHost);
   notice=MakeLabel("Плагин удаляет только собственные источники по подтверждению. Сцены, профили и локальные данные сохраняются.",new Point(0,0),new Size(562,51),Dim,9.5F);notice.AutoEllipsis=false;notice.UseMnemonic=false;noticeHost.Controls.Add(notice);
   var copyDetail=new ContextMenuStrip();copyDetail.Items.Add("Копировать результат",null,delegate{if(!String.IsNullOrEmpty(notice.Text))try{Clipboard.SetText(notice.Text);}catch(System.Runtime.InteropServices.ExternalException){}});notice.ContextMenuStrip=copyDetail;noticeHost.ContextMenuStrip=copyDetail;
   progress=new InlineProgress{Location=new Point(13,91),Size=new Size(562,8),Value=0,Visible=true};resultPanel.Controls.Add(progress);
   var signature=MakeLabel("by SHADNI",new Point(476,510),new Size(128,22),Dim,8.5F);signature.AutoEllipsis=false;signature.TextAlign=ContentAlignment.MiddleRight;Controls.Add(signature);
   path.TextChanged+=delegate{RefreshTarget();};path.SelectedIndexChanged+=delegate{RefreshTarget();};portable.CheckedChanged+=delegate{RefreshTarget();};
   install.Click+=async delegate{await Perform(false);};uninstall.Click+=async delegate{await Perform(true);};
   FormClosing+=delegate(object sender,FormClosingEventArgs e){if(busy)e.Cancel=true;};
   Shown+=delegate{ActiveControl=browse;path.SelectionStart=0;path.SelectionLength=0;};
   if(!String.IsNullOrEmpty(initialPath)){if(!path.Items.Contains(initialPath))path.Items.Add(initialPath);path.SelectedIndex=path.Items.IndexOf(initialPath);}portable.Checked=initialPortable;
   RefreshTarget();
  }
  protected override void OnLoad(EventArgs e){
   if(!layoutDone){
    layoutDone=true;float device=Math.Max(1F,DeviceDpi/96F),scale=layoutScaleOverride??device;scale=Math.Max(1F,Math.Min(2F,scale));
    var fonts=new Dictionary<Control,Font>();if(layoutScaleOverride.HasValue&&Math.Abs(scale/device-1F)>.01F)CaptureFonts(this,fonts);
    ClientSize=new Size((int)Math.Round(LogicalWidth*scale),(int)Math.Round(LogicalHeight*scale));
    if(fonts.Count>0)foreach(var entry in fonts){Font f=entry.Value;entry.Key.Font=new Font(f.FontFamily,f.Size*scale/device,f.Style,f.Unit);}
    if(Math.Abs(scale-1F)>.01F)ScaleChildBounds(this,scale);
    // Native ComboBox chooses its own height. Always center that measured height inside the field.
    path.Top=Math.Max(2,(path.Parent.ClientSize.Height-path.Height)/2);
    versionBadge.LayoutScale=scale;var desiredBadge=versionBadge.MeasureBadge(scale);
    int right=(int)Math.Round(604*scale),badgeW=Math.Min((int)Math.Round(220*scale),desiredBadge.Width),badgeH=Math.Min((int)Math.Round(42*scale),desiredBadge.Height);
    versionBadge.SetBounds(right-badgeW,Math.Max(0,(int)Math.Round((48*scale-badgeH)/2F)),badgeW,badgeH);
    brandTitle.Width=Math.Max(1,versionBadge.Left-brandTitle.Left-(int)Math.Round(12*scale));
    // Respect the current display's work area, with scrollbars only if constrained. No system DPI or resolution change.
    Rectangle working=Screen.FromControl(this).WorkingArea;int frameW=Width-ClientSize.Width,frameH=Height-ClientSize.Height;
    int contentW=(int)Math.Round(LogicalWidth*scale),contentH=(int)Math.Round(LogicalHeight*scale);
    int maxW=Math.Max(300,working.Width-frameW-16),maxH=Math.Max(250,working.Height-frameH-16);
    ClientSize=new Size(Math.Min(contentW,maxW),Math.Min(contentH,maxH));AutoScrollMinSize=new Size(contentW,contentH);
    Location=new Point(working.Left+Math.Max(0,(working.Width-Width)/2),working.Top+Math.Max(0,(working.Height-Height)/2));SetNotice(notice.Text);
   }
   base.OnLoad(e);
  }
  static void CaptureFonts(Control parent,Dictionary<Control,Font> fonts){foreach(Control child in parent.Controls){fonts.Add(child,child.Font);CaptureFonts(child,fonts);}}
  static void ScaleChildBounds(Control parent,float scale){foreach(Control child in parent.Controls){var r=child.Bounds;child.Bounds=new Rectangle((int)Math.Round(r.X*scale),(int)Math.Round(r.Y*scale),(int)Math.Round(r.Width*scale),child is ComboBox?child.PreferredSize.Height:(int)Math.Round(r.Height*scale));var card=child as RoundPanel;if(card!=null)card.Radius=(int)Math.Round(card.Radius*scale);ScaleChildBounds(child,scale);}}
  RoundButton MakeButton(string t,Point p,Size s,Color c,Color border){return new RoundButton{Text=t,Location=p,Size=s,Fill=c,Border=border,ForeColor=Ink,Font=new Font("Segoe UI",10.5F,FontStyle.Bold)};}
  Target Selected(){return Target.From(path.Text,portable.Checked);}
  bool RefreshTarget(bool force=false){
   if(busy&&!force)return false;
   try{Target t=Selected();destination.Text="Куда: "+t.Destination+(t.Portable?" (Portable)":" (общая папка OBS)");string fullStatus=engine.Status(t);status.Text=fullStatus=="Обнаружена конфликтующая или изменённая папка. Не будет перезаписана."?"Конфликтующая папка. Не перезаписывается.":fullStatus;destination.Select(0,0);status.Select(0,0);
    install.Text=status.Text.Contains("доступно обновление")?"Обновить до 4.2.16":"Установить";
    SetTip(destination,destination.Text);SetTip(path,path.Text);SetTip(status,fullStatus);install.Enabled=true;uninstall.Enabled=true;return true;}
   catch(Exception e){destination.Text="Выберите OBS Studio или файл obs64.exe.";SetTip(destination,destination.Text);SetTip(path,path.Text);status.Text=e.Message;destination.Select(0,0);status.Select(0,0);install.Text="Установить";SetTip(status,e.Message);install.Enabled=false;uninstall.Enabled=false;return false;}
  }
  void SetTip(Control control,string text){try{tips.SetToolTip(control,text);}catch(InvalidOperationException){}catch(System.ComponentModel.Win32Exception){}}
  void SetNotice(string detail){
   string text=detail??"";noticeHost.SuspendLayout();noticeHost.AutoScrollPosition=Point.Empty;noticeHost.AutoScrollMinSize=Size.Empty;notice.Text=text;
   int width=Math.Max(1,noticeHost.ClientSize.Width);var flags=TextFormatFlags.WordBreak|TextFormatFlags.TextBoxControl|TextFormatFlags.NoPrefix;
   int height=TextRenderer.MeasureText(text,notice.Font,new Size(width,Int32.MaxValue),flags).Height+2;
   if(height>noticeHost.ClientSize.Height){width=Math.Max(1,width-SystemInformation.VerticalScrollBarWidth-2);height=TextRenderer.MeasureText(text,notice.Font,new Size(width,Int32.MaxValue),flags).Height+2;}
   notice.SetBounds(0,0,width,Math.Max(1,height));noticeHost.AutoScrollMinSize=new Size(0,height);noticeHost.ResumeLayout(true);noticeHost.AutoScrollPosition=Point.Empty;notice.Invalidate();SetTip(notice,text);
  }
  void SetOutcome(string title,string detail,Color color){outcomeTitle.Text=title;outcomeTitle.ForeColor=color;SetNotice(detail);}
  async Task Perform(bool removing){
   if(busy)return;Target t;
   try{t=Selected();}catch(Exception e){SetOutcome("Не удалось выбрать OBS",e.Message,Gold);return;}
   busy=true;acceptingFeedback=true;int operation=++operationId;install.Enabled=false;uninstall.Enabled=false;path.Enabled=false;portable.Enabled=false;browse.Enabled=false;
   SetOutcome(removing?"Удаление плагина…":"Установка или обновление…",removing?"Проверка принадлежащих плагину файлов…":"Проверка пакета…",Ink);
   progress.Value=0;progress.Busy=true;
   IProgress<string> feedback=new Progress<string>(msg=>{if(acceptingFeedback&&busy&&operation==operationId){SetNotice(msg);}});
   bool succeeded=false;string finalTitle="Операция не завершена",finalDetail="Операция не завершена.";Color finalColor=Gold;
   try{
    string result=await Task.Run(()=>removing?engine.Uninstall(t,feedback.Report):engine.Install(t,feedback.Report));
    acceptingFeedback=false;succeeded=true;
    finalTitle=removing?"Удаление завершено":"Готово · операция завершена";finalDetail=String.IsNullOrWhiteSpace(result)?"Операция завершена. Файлы проверены.":result.Replace("Настройки и очередь сохранены.","Локальные настройки сохранены.");finalColor=Color.FromArgb(148,226,181);
   }catch(UnauthorizedAccessException ex){
    acceptingFeedback=false;string msg="Нет разрешения на запись в выбранную папку. Ничего чужого не перезаписано. При необходимости запустите этот установщик от имени администратора Windows.\n"+ex.Message;
    finalDetail=msg;
   }catch(Exception e){acceptingFeedback=false;finalDetail=e.Message;}
   finally{acceptingFeedback=false;progress.Busy=false;progress.Value=succeeded?100:0;path.Enabled=true;portable.Enabled=true;browse.Enabled=true;bool valid=RefreshTarget(true);install.Enabled=valid;uninstall.Enabled=valid;SetOutcome(finalTitle,finalDetail,finalColor);busy=false;}
  }
 }
 public static class Program {
  [STAThread] public static int Main(string[] args){
   try{
    var p=new Payload();
    if(args.Length>=1&&args[0]=="--obs"){
     if(args.Length<2||args.Length>3||(args.Length==3&&args[2]!="--portable"))throw new ArgumentException("Usage: --obs PATH [--portable]");
     Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);Application.Run(new SetupForm(p,args[1],args.Length==3));return 0;
    }
    if(args.Length>0){
     if(args.Length<3||args.Length>4||(args[0]!="--install"&&args[0]!="--uninstall"&&args[0]!="--status")||args[1]!="--obs"||(args.Length==4&&args[3]!="--portable"))throw new ArgumentException("Usage: --install|--uninstall|--status --obs PATH [--portable]");
     var target=Target.From(args[2],args.Length==4);var engine=new Engine(p);
     Console.WriteLine(args[0]=="--install"?engine.Install(target):args[0]=="--uninstall"?engine.Uninstall(target):engine.Status(target));return 0;
    }
    Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);Application.Run(new SetupForm(p));return 0;
   }catch(Exception e){if(args.Length>0)Console.Error.WriteLine(e.Message);else MessageBox.Show(e.Message,"MusicOverlay",MessageBoxButtons.OK,MessageBoxIcon.Error);return 1;}
  }
 }
}










