#include "hud.hpp"
QString Hud::label()const{
 bool tenth=cfg["tenths"].toBool(),hours=cfg["hours"].toBool();
 int units=int(timer.mode==1?floor(timer.value*(tenth?10:1)):ceil(timer.value*(tenth?10:1)));
 int s=units/(tenth?10:1);
 auto pad=[](int n){return QString::number(n).rightJustified(2,'0');};
 return (hours?pad(s/3600)+":":"")+pad(hours?s/60%60:s/60)+":"+pad(s%60)+(tenth?"."+QString::number(units%10):"");
}
 static const int colors[][4]={
 {0x182d43,0xf0fbff,0x6ee5ef,0x92bfd1},{0x1a1618,0xfff2db,0xcfab6f,0x91714a},
 {0x15142d,0xf7f1ff,0x83efdf,0x9b83de},{0x031a19,0xadffbd,0x26eb78,0x2a8868},
 {0x111f2a,0xe8f5ff,0x81b8fb,0x4b6982},{0xe9f1fb,0x173b58,0x4085bf,0x9ab8cb},
 {0xe9e5f4,0x44384e,0x589a8c,0xb7abc8},{0x361c46,0xffedda,0xea9bda,0x85e6d9},
 {0x1b2b45,0xf4fffc,0x78edcd,0x8db7d4},{0x0d463e,0xfff6e8,0xfe6571,0xf1cd79},
 {0x292321,0xffeed9,0xf5b66e,0xb17b53},{0x253548,0xeaf5ff,0xa5cced,0x819bb9}};
QColor background(const Json&j){
 if(!j.value("custom").toBool()&&!j.value("overrideBg").toBool())return QColor::fromRgb(colors[std::clamp(j.value("theme").toInt(),0,int(timerThemes.size())-1)][0]);
 auto v=quint32(j.value("bg").toDouble());return QColor(v&255,(v>>8)&255,(v>>16)&255);
}
QImage render(Hud&h,double t){
 auto c=h.cfg;
 auto n=[&](const char*k){return c[k].toInt();};
 int id=std::clamp(n("theme"),0,int(timerThemes.size())-1),w=n("width"),b=n("height");
 obs_video_info vi{};
 double scale=n("scale")/100.;
 if(!scale)scale=obs_get_video_info(&vi)?std::clamp(std::min(vi.base_width,vi.base_height)/1080.,.5,3.):1.;
 QImage img(qRound(w*scale),qRound(b*scale),QImage::Format_ARGB32);
 img.fill(Qt::transparent);
 double age=t-h.shown,finish=t-h.hidden;
 double opacity=std::clamp(age/(.24+.025*id),0.,1.);
 if(!h.visible&&c["hide"].toBool())opacity*=std::clamp(1.-(finish-n("delay"))/.45,0.,1.);
 if(opacity<=0)return img;
 QPainter p(&img);p.scale(scale,scale);p.setRenderHint(QPainter::Antialiasing);
 p.translate(w/2.,b/2.+(1-opacity)*(id%2?12:-9));
 p.scale(.9+.1*opacity,.9+.1*opacity);
 bool flash=h.timer.state==Timer::Finished&&finish<2&&c["effect"].toBool();
 if(flash)p.translate(4*sin(50*finish)*(1-finish/2),0);
 auto color=[&](const char*k,int i){
  if(!c["custom"].toBool())return QColor::fromRgb(colors[id][i]);
  auto v=quint32(c[k].toDouble());return QColor(v&255,(v>>8)&255,(v>>16)&255);
 };
 QColor bg=background(c),fg=color("text",1),a=color("accent",2),edge=color("border",3),bar=color("bar",2),halo=color("halo",2);
 bool digits=c["digits"].toBool();
 double r=std::clamp(h.timer.value/h.timer.span,0.,1.);
 if(h.timer.mode==1)r=fmod(h.timer.value,60.)/60.;
 QRectF box(-w*.5+10,-b*.5+10,w-20,b-20);
 double radius=std::min(26,b/5);
 p.setOpacity(opacity);
 if(!digits&&c["showBg"].toBool()){
  for(int i=8;i;i--){p.setPen(Qt::NoPen);p.setBrush(QColor(0,0,0,9));p.drawRoundedRect(box.adjusted(-i,2-i,i,i),radius,radius);}
  QLinearGradient g(box.topLeft(),box.bottomRight());
  auto tint=[&](QColor v){v.setAlphaF(n("alpha")/100.);return v;};
  const bool stock=!c["custom"].toBool()&&!c["overrideBg"].toBool();
  if(stock&&id==6){g.setColorAt(0,tint(QColor("#fbf1e7")));g.setColorAt(.52,tint(bg));g.setColorAt(1,tint(QColor("#e9d8e6")));}
  else if(stock&&id==7){g.setColorAt(0,tint(QColor("#4f245c")));g.setColorAt(.52,tint(bg));g.setColorAt(1,tint(QColor("#204955")));}
  else if(stock&&id==8){g.setColorAt(0,tint(QColor("#152e3b")));g.setColorAt(.48,tint(bg));g.setColorAt(1,tint(QColor("#31264e")));}
  else if(stock&&id==10){g.setColorAt(0,tint(QColor("#432b22")));g.setColorAt(.55,tint(bg));g.setColorAt(1,tint(QColor("#19191d")));}
  else if(stock&&id==11){g.setColorAt(0,tint(QColor("#3b526c")));g.setColorAt(.52,tint(bg));g.setColorAt(1,tint(QColor("#172538")));}
  else {g.setColorAt(0,tint(bg.lighter(id==5?108:146)));g.setColorAt(.48,tint(bg));g.setColorAt(1,tint(bg.darker(id==5?106:145)));}
  p.setPen(QPen(edge,1.3));p.setBrush(g);p.drawRoundedRect(box,radius,radius);
  p.save();
  QPainterPath clip;clip.addRoundedRect(box.adjusted(1,1,-1,-1),radius,radius);p.setClipPath(clip);
  const double left=box.left(),top=box.top(),right=box.right(),bottom=box.bottom();
  p.setOpacity(opacity*n("alpha")/100.);
  if(id==8||id==10||id==11){
   // Aurora / Ember / Lunar: layered soft volumetric light, never a brick
   // mosaic or a wire grid. All preserve the caller's custom palette.
   QColor c1=id==8?QColor("#55e6bd"):id==10?QColor("#f1a45d"):QColor("#bad8ff");
   QColor c2=id==8?QColor("#a480ed"):id==10?QColor("#a94d31"):QColor("#5e83b6");
   if(c["custom"].toBool()){c1=a;c2=edge;}
   const qreal radiusLight=std::max(box.width(),box.height())*.58;
   c1.setAlpha(id==10?110:96);c2.setAlpha(86);
   QPointF u(left+box.width()*.22,top+box.height()*(id==10?.90:.08));
   QPointF v(right-box.width()*.07,bottom-box.height()*(id==11?.60:.12));
   QRadialGradient light1(u,radiusLight);light1.setColorAt(0,c1);light1.setColorAt(.46,QColor(c1.red(),c1.green(),c1.blue(),22));light1.setColorAt(1,Qt::transparent);p.fillRect(box,light1);
   QRadialGradient light2(v,radiusLight*.78);light2.setColorAt(0,c2);light2.setColorAt(1,Qt::transparent);p.fillRect(box,light2);
   if(id==8){
    QColor veil=c1;veil.setAlpha(40);
    QPainterPath arc;arc.moveTo(left-20,bottom-12);arc.cubicTo(left+80,top-12,right-100,top+12,right+20,top-18);
    arc.cubicTo(right-80,top+38,left+100,bottom-4,left-20,bottom+24);arc.closeSubpath();
    QLinearGradient wash(box.topLeft(),box.bottomRight());wash.setColorAt(0,Qt::transparent);wash.setColorAt(.38,veil);wash.setColorAt(1,Qt::transparent);p.fillPath(arc,wash);
   }else if(id==10){
    p.setPen(Qt::NoPen);
    for(int k=0;k<6;k++){QColor coal=c1;coal.setAlpha(18+5*(k%3));p.setBrush(coal);
     double d=2+k%3; p.drawEllipse(QPointF(left+18+(k%3)*15,bottom-27-(k/3)*14),d,d);}
   }else{
    QColor moon=c1;moon.setAlpha(70);QPointF center(right-27,top+27);
    QRadialGradient disk(center,22);disk.setColorAt(0,moon);disk.setColorAt(.60,QColor(moon.red(),moon.green(),moon.blue(),25));disk.setColorAt(1,Qt::transparent);
    p.setPen(Qt::NoPen);p.setBrush(disk);p.drawEllipse(center,23,23);
   }
   QColor rim=edge;rim.setAlpha(86);p.setPen(QPen(rim,1.3));p.setBrush(Qt::NoBrush);p.drawRoundedRect(box.adjusted(5,5,-5,-5),radius-3,radius-3);
  }else if(id==7||id==2){
   // Retro Vice: dusty magenta and turquoise; Neon: cool violet and cyan.
   // No perspective wire grid, no sun stripes, no straight slashes.
   QColor leftGlow=id==7?QColor("#dd74bf"):edge;
   QColor rightGlow=id==7?QColor("#73ded2"):a;
   if(c["custom"].toBool()){leftGlow=edge;rightGlow=a;}
   leftGlow.setAlpha(96);rightGlow.setAlpha(88);
   QRadialGradient blush(QPointF(left+box.width()*.18,top+box.height()*.30),std::max(box.width(),box.height())*.48);
   blush.setColorAt(0,leftGlow);blush.setColorAt(1,Qt::transparent);p.fillRect(box,blush);
   QRadialGradient cyan(QPointF(right-box.width()*.13,bottom-box.height()*.23),std::max(box.width(),box.height())*.40);
   cyan.setColorAt(0,rightGlow);cyan.setColorAt(1,Qt::transparent);p.fillRect(box,cyan);
   QColor rim=edge;rim.setAlpha(72);p.setPen(QPen(rim,2));p.setBrush(Qt::NoBrush);p.drawRoundedRect(box.adjusted(5,5,-5,-5),radius-3,radius-3);
  }else if(id==3){
   p.setPen(QColor(0,0,0,110));for(int y=int(top);y<bottom;y+=4)p.drawLine(QPointF(left,y),QPointF(right,y));
   p.fillRect(QRectF(left,top+fmod(t*32,box.height()),box.width(),3),QColor(90,255,140,75));
   p.setPen(QPen(a,2));p.setBrush(Qt::NoBrush);p.drawRoundedRect(box.adjusted(6,6,-6,-6),radius,radius);
  }else if(id==1){
   for(int i=0;i<=24;i++){double x=left+20+(box.width()-40)*i/24;
    p.setPen(QPen(edge,i%6?1:2));p.drawLine(QPointF(x,top+5),QPointF(x,top+(i%6?8:13)));}
  }else if(id==4){
   p.setPen(Qt::NoPen);p.setBrush(edge);
   for(int i=0;i<5;i++)for(int j=0;j<7;j++)for(int sign:{-1,1})p.drawEllipse(QPointF(sign*(right-12-i*5),j*6-18),1.,1.);
  }else if(id==0||id==5){
   QLinearGradient glare(box.topLeft(),box.bottomLeft());glare.setColorAt(0,QColor(255,255,255,id==5?150:70));glare.setColorAt(.43,QColor(255,255,255,3));glare.setColorAt(1,QColor(255,255,255,0));
   p.setBrush(glare);p.setPen(Qt::NoPen);p.drawRoundedRect(box.adjusted(3,3,-3,-3),radius,radius);
   p.setPen(QPen(id==5?a:edge,1));p.drawLine(QPointF(left+radius,top+5),QPointF(right-radius,top+5));
   QRadialGradient shine(QPointF(right-40,top+20),box.width()*.6);
   shine.setColorAt(0,QColor(a.red(),a.green(),a.blue(),48));shine.setColorAt(1,Qt::transparent);
   p.fillRect(box,shine);
   for(int sign:{-1,1}){p.setPen(QPen(a,2,Qt::SolidLine,Qt::RoundCap));auto x=sign*(right-20);p.drawLine(QPointF(x,-21),QPointF(x,-8));p.drawPoint(QPointF(x,0));}
  }else if(id==6){
   QColor mint=a,rose=stock?QColor("#c795ad"):edge;mint.setAlpha(72);rose.setAlpha(64);
   QRadialGradient soft1(QPointF(left+22,bottom-10),box.width()*.27);soft1.setColorAt(0,mint);soft1.setColorAt(1,Qt::transparent);p.fillRect(box,soft1);
   QRadialGradient soft2(QPointF(right-16,top+12),box.width()*.30);soft2.setColorAt(0,rose);soft2.setColorAt(1,Qt::transparent);p.fillRect(box,soft2);
   QColor rim=edge;rim.setAlpha(115);p.setPen(QPen(rim,1));p.setBrush(Qt::NoBrush);p.drawRoundedRect(box.adjusted(5,5,-5,-5),radius-3,radius-3);
  }
  if(id!=8&&id!=9){
    QColor trim=a;trim.setAlpha(id==5?90:100);p.setPen(QPen(trim,1.2,Qt::SolidLine,Qt::RoundCap));
    if(id==0||id==5||id==4){for(int side:{-1,1}){auto x=side*(right-14);p.drawLine(QPointF(x,top+24),QPointF(x-side*9,top+15));p.drawLine(QPointF(x,bottom-24),QPointF(x-side*9,bottom-15));}}
    if(id==1){QColor gold=edge;gold.setAlpha(140);p.setPen(QPen(gold,1));for(int side:{-1,1}){auto x=side*(right-24);p.drawEllipse(QPointF(x,0),4,4);p.drawEllipse(QPointF(x,0),8,8);}}
  }
  p.restore();
  if(id==9){
   for(int side:{-1,1}){
    p.setPen(QPen(QColor("#fff6e2"),8,Qt::SolidLine,Qt::RoundCap));
    QPointF start(side*(right-23),-13);
    p.drawLine(start,start+QPointF(0,36));p.drawArc(QRectF(start.x()-8-side*8,-21,16,16),0,2880);
    p.setPen(QPen(a,4));for(int y=-10;y<24;y+=10)p.drawLine(QPointF(start.x()-4,y),QPointF(start.x()+4,y+3));
   }
   QPainterPath wire;wire.moveTo(20-w/2,box.top()+9+4*sin((20-w/2)*.05+t));
   for(int x=20-w/2;x<w/2-20;x++)wire.lineTo(x,box.top()+9+4*sin(x*.05+t));
   p.strokePath(wire,QPen(edge,1));
  }
  if(id==9){
   for(int x=24-w/2;x<w/2-20;x+=26){
    double y=box.top()+9+(id==9?4*sin(x*.05+t):0);
    QColor bulb=QColor::fromHsv((x+1200)*3%360,180,255);
    p.setBrush(bulb);p.setPen(bulb.darker());p.drawEllipse(QPointF(x,y),6,6);
    p.setBrush(Qt::white);p.drawEllipse(QPointF(x-2,y-2),1.6,1.6);
    if(id==9)p.drawEllipse(QPointF(x,fmod(t*22+x+2000,b-32)-b/2+16),1.8,1.8);
   }
  }
 }
 if(!digits){
  p.setPen(QPen(bar,4,Qt::SolidLine,Qt::RoundCap));p.setBrush(Qt::NoBrush);
  if(n("progress")==1){
   QColor track=edge;track.setAlpha(74);
   p.setPen(QPen(track,5,Qt::SolidLine,Qt::RoundCap));p.drawLine(QPointF(box.left()+20,box.bottom()-13),QPointF(box.right()-20,box.bottom()-13));
   p.setPen(QPen(bar,4,Qt::SolidLine,Qt::RoundCap));if(r>0)p.drawLine(QPointF(box.left()+20,box.bottom()-13),QPointF(box.left()+20+(w-60)*r,box.bottom()-13));
  }
  if(n("progress")==2)p.drawArc(QRectF(box.right()-48,-16,32,32),1440,-int(5760*r));
  QString sub=c["until"].toBool()?until(h.timer):QString();
  if(h.timer.mode==3)sub=QString("%1 %2/%3  ").arg(h.timer.onBreak?"Перерыв":"Работа").arg(h.timer.round).arg(h.timer.cycles)+sub;
  if(flash)sub="TIME’S UP";
  QFont small;small.setPixelSize(std::min(16,b/9));p.setFont(small);p.setPen(flash?a:fg);
  p.drawText(QRectF(-w/2.,box.bottom()-38,w,20),Qt::AlignCenter,sub);
 }
 QString next=h.label();
 if(next!=h.current){h.previous=h.current;h.current=next;h.changed=t;}
 double mix=n("motion")?std::min(1.,(t-h.changed)/(c["tenths"].toBool()?.075:.22)):1.;
 if(h.previous.isEmpty())mix=1;
 if(t-h.lastSound<1||flash){
  fg=QColor("#ff644c");double pulse=1+.035*sin(t*16);p.scale(pulse,pulse);
 }
 QString family=c["font"].toString();
 QFont font(family.isEmpty()?QStringList{"Segoe UI","Arial","Impact","Consolas","Verdana","Calibri","Georgia","Arial Black","Segoe UI","Trebuchet MS","Verdana","Segoe UI"}[id]:family);
 font.setPixelSize(n("size"));font.setWeight(QFont::Weight(n("weight")));font.setItalic(id==7);
 font.setLetterSpacing(QFont::AbsoluteSpacing,n("spacing"));
 auto draw=[&](QString str,double alpha,double offset){
  if(alpha<=0)return;
  QPainterPath path;path.addText(0,0,font,str);
  QRectF bounds=path.boundingRect();
  double fit=std::min({1.,std::max(40,w-30-2*n("padding")-(!digits&&n("progress")==2?86:0))/bounds.width(),
    std::max(16,b-(digits?0:54)-2*n("padding"))/bounds.height()});
  p.save();p.translate(0,(digits?0:-8)+(n("motion")==2?offset*16:0));p.scale(fit,fit);p.translate(-bounds.center());
  p.setOpacity(opacity*alpha);
  if(c["shadow"].toBool())p.fillPath(path.translated(id==6?1:2,id==6?2:4),QColor(0,0,0,id==6?38:105));
  halo.setAlpha(id==6?9:int(23+10*sin(t*3)));
  for(int i=n("glow");i>0;i-=2)p.strokePath(path,QPen(halo,i*2));
  if(n("outline"))p.strokePath(path,QPen(edge,n("outline")*2));
  p.fillPath(path,fg);p.restore();
 };
 draw(h.previous,1-mix,-mix);draw(next,mix,1-mix);
 return img;
}



