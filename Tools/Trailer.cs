// Windows trailer compositor. Times are absolute cue positions in Stadium to Lobby.
using System;
using System.IO;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Diagnostics;
using System.Threading.Tasks;
using System.Runtime.InteropServices;
using System.Globalization;
using System.Collections.Generic;
class Trailer {
 const int W=1920,H=1080,Matte=82;
 const double Start=162;
 static Color Sun=Color.FromArgb(255,208,24),Ice=Color.FromArgb(16,224,251),Ink=Color.FromArgb(3,18,39),White=Color.FromArgb(244,252,252);
 static float Sat(double v){return (float)Math.Min(1,Math.Max(0,v));}
 static float Ease(double v){float a=Sat(v);return a*a*(3-2*a);}
 static string Source(char c,int i){
  return @"Builds\Windows\WaterPolo\Saved\"+(c=='P'?@"Promo\Spot":c=='A'?@"Venue\Arena":@"Four\Four")+i.ToString("D4")+".png";
 }
 static void Shape(Graphics g,Color c,params float[] xy){
  var a=new PointF[xy.Length/2];
  for(int j=0;j<a.Length;++j)a[j]=new PointF(xy[2*j],xy[2*j+1]);
  using(var b=new SolidBrush(c))g.FillPolygon(b,a);
 }
 static void Slashes(Graphics g,float x,float y,float h){
  for(int k=0;k<3;k++,x+=h*.395f)
   Shape(g,k==2?Sun:Ice,x,y+h,x+h*.26f,y+h,x+h*.65f,y,x+h*.39f,y);
 }
 static void Type(Graphics g,string s,float x,float y,float w,float h,Color col,bool display){
  using(var p=new GraphicsPath()){
   using(var font=new FontFamily(display?"Impact":"Arial"))
     p.AddString(s,font,display?0:1,178,new Point(0,0),StringFormat.GenericTypographic);
   var r=p.GetBounds();
   using(var m=new Matrix(w/r.Width,0,0,h/r.Height,x-w*r.Left/r.Width,y-h*r.Top/r.Height))p.Transform(m);
   if(display){
    var sv=g.Save();g.TranslateTransform(0,10);
    using(var pen=new Pen(Ink,10){LineJoin=LineJoin.Round})g.DrawPath(pen,p);
    using(var b=new SolidBrush(Color.FromArgb(15,100,124)))g.FillPath(b,p);
    g.Restore(sv);
    using(var pen=new Pen(Ink,5){LineJoin=LineJoin.Round})g.DrawPath(pen,p);
    using(var b=new LinearGradientBrush(new RectangleF(x,y-2,w,h+4),col,col==Sun?Color.FromArgb(255,164,0):Color.FromArgb(183,226,242),90))g.FillPath(b,p);
   }else using(var b=new SolidBrush(col))g.FillPath(b,p);
  }
 }
 static void Card(Graphics g,int id,double age,double rem){
  float enter=Ease(age/.145),leave=id==4?0:Ease(1-rem/.115);
  float sc=1+.37f*(1-enter)+.045f*(float)age+.05f*leave;
  if(id==4)sc=1+.47f*(1-enter)+.011f*(float)age;
  int opacity=(int)((id==4?204:156)*Math.Min(Ease(age/.09+.46),id==4?1:Ease(rem/.09+.4)));
  using(var b=new SolidBrush(Color.FromArgb(opacity,1,13,33)))g.FillRectangle(b,0,0,W,H);
  var state=g.Save();
  g.TranslateTransform(960+230*(1-enter)-400*leave,540);
  g.ScaleTransform(sc,sc);
  using(var shear=new Matrix(1,0,-.156f,1,0,0))g.MultiplyTransform(shear);
  // Expanding diagonal waterlines and a pair of opposing race stripes.
  float run=Ease(age/.37);
  for(int k=0;k<8;k++){
   float off=850+32*k-67*(float)age;
   Shape(g,Color.FromArgb(42-k*4,13,191,237),-off,-500,-off+6,-500,-off-234,500,-off-240,500);
   Shape(g,Color.FromArgb(42-k*4,13,191,237),off,-500,off+6,-500,off-234,500,off-240,500);
  }
  if(id==4){
   Slashes(g,-245,-218,54);Type(g,"N C A A   /   2 0 2 6",-144,-210,381,38,White,false);
   Shape(g,Ice,-730*run,-197,-287,-197,-287,-192,-730*run,-192);
   Shape(g,Ice,730*run,-197,287,-197,287,-192,730*run,-192);
   Type(g,"WATER",-733,-123,790,258,White,true);Type(g,"POLO",104,-123,628,258,Sun,true);
   if(age>.24){
    var t=g.Save();g.TranslateTransform(0,35*(1-Ease((age-.24)/.28)));
    Type(g,"S O L O",-479,205,125,26,White,false);Type(g,"C O - O P",-260,205,151,26,White,false);
    Type(g,"L O C A L   V E R S U S",-12,205,484,26,White,false);
    Shape(g,Ice,-315,231,-304,231,-297,205,-308,205);Shape(g,Ice,-69,231,-58,231,-51,205,-62,205);
    g.Restore(t);
   }
  }else{
   float w=id==1?510:id==2?545:673;
   float cut=id==1?-196:id==2?-38:id==3?-224:0;
   Type(g,id==1?"16":id==2?"ONE":"FOUR",-w,-112,w+cut-20,224,Sun,true);
   Type(g,id==1?"TEAMS":id==2?"TITLE":"SECONDS",cut+20,-112,w-cut-20,224,White,true);
   Slashes(g,-w,-184,43);
   Shape(g,Ice,-w+77,-164,-w+77+run*(2*w-77),-164,-w+74+run*(2*w-77),-158,-w+74,-158);
   Shape(g,Sun,w,168,w-run*2*w,168,w-run*2*w-3,175,w-3,175);
  }
  g.Restore(state);
 }
 static unsafe void Grade(Bitmap img,double t,float flash,float fade){
  var info=img.LockBits(new Rectangle(0,0,W,H),ImageLockMode.ReadWrite,PixelFormat.Format32bppRgb);
  byte* baseptr=(byte*)info.Scan0;
  for(int y=0;y<H;y++){
   byte* p=baseptr+y*info.Stride;
   if(y<Matte || y>=H-Matte){for(int x=0;x<W;x++)((int*)p)[x]=0;continue;}
   float v=1.072f-.128f*(y-540)*(y-540)/250000f;
   uint seed=(uint)(y*2729+(int)(t*30)*128727);
   for(int x=0;x<W;x++,p+=4){
    float gain=(v-.167f*(x-960)*(x-960)/921600f)*fade;
    seed=seed*1664525+1013904223;
    float noise=(((int)(seed>>24)-128)*.018f+flash*165)*fade;
    int b=(int)((p[0]*1.018f+8)*gain+noise),g=(int)((p[1]*1.036f-4)*gain+noise),r=(int)((p[2]*1.097f-12)*gain+noise);
    p[0]=(byte)(b>255?255:b<0?0:b);p[1]=(byte)(g>255?255:g<0?0:g);p[2]=(byte)(r>255?255:r<0?0:r);
   }
  }
  img.UnlockBits(info);
 }
 // in point, take, first and last source frames, zoom start/end, framing anchor, graphic, flash
 static string[] cuts=File.ReadAllLines("Tools/TrailerCuts.txt");
 static byte[] Render(int frame,bool proof){
  double t=Start+frame/30.0;
  int k=0;
  while(k+1<cuts.Length && double.Parse(cuts[k+1].Split(' ')[0])<=t+.00001)k++;
  var d=cuts[k].Split(' ');
  double age=t-double.Parse(d[0]),rem=double.Parse(cuts[k+1].Split(' ')[0])-t;
  float u=Sat(age/(age+rem)),z=float.Parse(d[4])*(1-u)+float.Parse(d[5])*u;
  int a=int.Parse(d[2]),b=int.Parse(d[3]),card=int.Parse(d[8]);
  int n=(int)Math.Round(a+(b-a)*u);
  using(var dst=new Bitmap(W,H,PixelFormat.Format32bppRgb)){
   using(var g=Graphics.FromImage(dst)){
    g.InterpolationMode=InterpolationMode.HighQualityBilinear;
    g.PixelOffsetMode=PixelOffsetMode.HighQuality;
    g.SmoothingMode=SmoothingMode.AntiAlias;
    string src=Source(d[1][0],n);
    using(var pic=new Bitmap(src)){
     float x=float.Parse(d[6]),y=float.Parse(d[7]);
     float shift=d[1]=="P" && n>=470?Matte-1:0;
     g.DrawImage(pic,-(z-1)*W*x,shift-(z-1)*H*y,W*z,H*z);
    }
    if(card>0)Card(g,card,card==4?t-204.65:age,rem);
   }
   float flash=(float)Math.Exp(-age*23)*float.Parse(d[9]);
   float fade=Ease((t-Start)/.48)*Ease((210-t)/.69);
   Grade(dst,t,flash,fade);
   if(proof){dst.Save(@"Intermediate\SpotTest"+frame.ToString("D4")+".png",ImageFormat.Png);return null;}
   byte[] result=new byte[W*H*4];
   var data=dst.LockBits(new Rectangle(0,0,W,H),ImageLockMode.ReadOnly,PixelFormat.Format32bppRgb);
   Marshal.Copy(data.Scan0,result,0,result.Length);dst.UnlockBits(data);
   return result;
  }
 }
 public static void Main(string[] args){
  CultureInfo.DefaultThreadCurrentCulture=CultureInfo.InvariantCulture;
  if(args.Length>1){
   foreach(string a in args)Render(int.Parse(a),true);
   return;
  }
  var process=Process.Start(new ProcessStartInfo(args[0],"-v error -y -f rawvideo -pixel_format bgra -video_size 1920x1080 -framerate 30 -i pipe:0 -pix_fmt yuvj420p -c:v mjpeg -q:v 2 -threads 4 Intermediate/Spot.mov"){UseShellExecute=false,CreateNoWindow=true,RedirectStandardInput=true});
  using(var stream=process.StandardInput.BaseStream){
   for(int k=0;k<1440;k+=6){
    byte[][] batch=new byte[6][];
    Parallel.For(0,6,i=>batch[i]=Render(k+i,false));
    foreach(var row in batch)stream.Write(row,0,row.Length);
    if(k%120==0)Console.WriteLine("Frames rendered: "+k);
   }
  }
  process.WaitForExit();Environment.ExitCode=process.ExitCode;
 }
}
