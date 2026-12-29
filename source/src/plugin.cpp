#include "hud.hpp"
#include <util/platform.h>
OBS_DECLARE_MODULE()
MODULE_EXPORT const char* obs_module_description(){return "StreamTimer HUD";}
QHash<obs_source_t*,Hud*> instances;
QRecursiveMutex guard;
static double target(const Json&c){
 auto now=QDateTime::currentDateTime();
 QDateTime goal(now.date(),QTime::fromString(c["target"].toString(),"HH:mm"));
 if(goal<=now)goal=goal.addDays(1);
 return std::max(.001,now.msecsTo(goal)/1000.);
}
void command(Hud&h,QString key){
 auto&t=h.timer;double now=Timer::now();
 if(key=="toggle")key=t.state==Timer::Running||t.state==Timer::Paused||h.alarm>=0?"stop":"start";
 if(key=="pause"){
  if(t.state==Timer::Running && t.mode!=1 && now-t.anchor>=t.value)return;
  t.pause(now,wall());return;
 }
 if(key=="reset"&&h.cfg["lock"].toBool())return;
 if(key=="start"){
  if(t.state==Timer::Running)return;
  t.begin(now,wall(),target(h.cfg));h.shown=now;h.visible=true;
 }else if(key=="stop"||key=="reset"){
  if(key=="reset")t.reset();else t.state=Timer::Idle;
  h.hidden=now;h.visible=false;
 }else return;
 h.sync=h.visible;h.lastSecond=-1;h.alarm=-1;stopSound(&h);
}
static void configure(Hud&h,obs_data_t*s,bool first){
 auto c=settings(s);auto&t=h.timer;
 bool reset=first;
 for(auto k:{"mode","duration","rest","cycles","target"})reset|=c[k]!=h.cfg[k];
 h.sync|=reset||c["visibility"]!=h.cfg["visibility"]||c["scenes"]!=h.cfg["scenes"];
 if(!first&&(c["sound"]!=h.cfg["sound"]||c["loop"]!=h.cfg["loop"]||c["volume"].toInt()==0))h.pending<<"silence";
 h.cfg=c;h.blank=false;
 if(reset){
  t.mode=c["mode"].toInt();t.duration=c["duration"].toInt();t.rest=c["rest"].toInt();t.cycles=c["cycles"].toInt();
  t.reset();h.visible=false;h.hidden=-100;h.pending<<"silence";
 }
 if(first&&c["restore"].toBool()&&obs_data_get_bool(s,"saved")){
  t.round=std::clamp(int(obs_data_get_int(s,"round")),1,t.cycles);
  t.onBreak=obs_data_get_bool(s,"break");
  t.span=std::clamp(obs_data_get_double(s,"span"),.001,359999.);
  t.value=std::clamp(obs_data_get_double(s,"remaining"),0.,t.mode==1?1.e8:t.span);
  t.state=obs_data_get_bool(s,"paused")?Timer::Paused:Timer::Running;
  t.anchor=h.shown=Timer::now();h.visible=true;t.start=obs_data_get_double(s,"started");
  if(t.mode!=1)t.end=wall()+t.value;
 }
 QString request=obs_data_get_string(s,"command");
 if(!request.isEmpty()){h.pending<<request;obs_data_set_string(s,"command","");}
}
static void save(void*d,obs_data_t*s){
 QMutexLocker lock(&guard);auto&t=static_cast<Hud*>(d)->timer;
 obs_data_set_bool(s,"saved",t.state==Timer::Running||t.state==Timer::Paused);
 obs_data_set_bool(s,"paused",t.state==Timer::Paused);
 obs_data_set_double(s,"remaining",t.value);obs_data_set_double(s,"started",t.start);
 obs_data_set_double(s,"span",t.span);obs_data_set_int(s,"round",t.round);obs_data_set_bool(s,"break",t.onBreak);
}
static void* create(obs_data_t*s,obs_source_t*src){
 auto h=new Hud{src};
 {QMutexLocker lock(&guard);configure(*h,s,true);instances.insert(src,h);}
 auto bind=[&](const char*id,const char*name){
  obs_hotkey_register_source(src,id,name,[](void*d,obs_hotkey_id,obs_hotkey_t*k,bool pressed){
   if(pressed){QMutexLocker lock(&guard);static_cast<Hud*>(d)->pending<<QString::fromUtf8(obs_hotkey_get_name(k)).section('.',-1);}
  },h);
 };
 bind("hud.toggle","Старт / Стоп");bind("hud.pause","Пауза / Продолжить");bind("hud.reset","Сброс");
 return h;
}
// Scene changes are performed on the frontend thread, once per transition.
static void visibility(Hud&h){
 obs_frontend_source_list list{};
 obs_frontend_get_scenes(&list);
 QStringList scenes=h.cfg["scenes"].toString().split('|',Qt::SkipEmptyParts);
 for(size_t i=0;i<list.sources.num;i++){
  auto src=list.sources.array[i];auto scene=obs_scene_from_source(src);
  bool allowed=scenes.empty()||scenes.contains(obs_source_get_name(src));
  if(!scene||(scenes.empty()&&!h.cfg["visibility"].toBool()))continue;
  auto item=obs_scene_find_source(scene,obs_source_get_name(h.source));
  if(item)obs_sceneitem_set_visible(item,allowed&&(!h.cfg["visibility"].toBool()||h.visible));
 }
 obs_frontend_source_list_free(&list);
}
void frame(Hud&h){
 auto c=h.cfg;
 for(auto request:h.pending){
  if(request=="silence"){stopSound(&h);h.alarm=-1;}
  else command(h,request);
 }
 h.pending.clear();
 auto&t=h.timer;double now=Timer::now();
 if(t.tick(now)){
  h.visible=false;h.hidden=now;
  bool loop=c["loop"].toBool();
  if(loop&&c["sound"].toInt())h.alarm=now;
  sound(&h,c["sound"].toInt(),c["volume"].toInt(),loop);
  switch(c["action"].toInt()){
   case 1:obs_frontend_recording_pause(true);break;
   case 2:obs_frontend_recording_stop();break;
   case 3:obs_frontend_streaming_stop();break;
  }
 }
 if(!h.visible&&now-h.hidden>=c["delay"].toInt()+.45&&h.hidden>=0){h.sync=true;h.hidden=-100;}
 if(h.sync){h.sync=false;visibility(h);}
 if(h.hidden<0&&!h.visible&&c["hide"].toBool()&&h.blank)return;
 h.blank=h.hidden<0&&!h.visible&&c["hide"].toBool();
 int sec=int(ceil(t.value));
 if(t.mode!=1&&t.state==Timer::Running&&sec!=h.lastSecond){
  h.lastSecond=sec;
  for(auto item:c["warnings"].toString().split(','))if(item.toInt()==sec){
   h.lastSound=now;if(c["tick"].toBool())sound(&h,1,c["volume"].toInt()/4,false,true);
  }
 }
 // OBS copies the straight-alpha BGRA buffer during this call.
 auto img=render(h,now);
 obs_source_frame f{};f.data[0]=img.bits();f.linesize[0]=img.bytesPerLine();
 f.width=img.width();f.height=img.height();f.format=VIDEO_FORMAT_BGRA;f.timestamp=os_gettime_ns();f.full_range=true;
 obs_source_output_video(h.source,&f);
}
bool obs_module_load(){
 static obs_source_info info{};
 info.id="streamtimer_hud";info.type=OBS_SOURCE_TYPE_INPUT;
 info.output_flags=OBS_SOURCE_ASYNC_VIDEO|OBS_SOURCE_INTERACTION;
 info.get_name=[](void*){return "StreamTimer HUD";};
 info.create=create;info.save=save;info.get_properties=properties;
 info.get_defaults=[](obs_data_t*s){
  auto j=defaults();for(auto i=j.begin();i!=j.end();++i){
   auto k=i.key().toUtf8();auto v=i.value();
   if(v.isString())obs_data_set_default_string(s,k,v.toString().toUtf8());
   else if(v.isBool())obs_data_set_default_bool(s,k,v.toBool());
   else obs_data_set_default_int(s,k,(long long)v.toDouble());
  }
 };
 info.update=[](void*d,obs_data_t*s){QMutexLocker lock(&guard);configure(*static_cast<Hud*>(d),s,false);};
 info.destroy=[](void*d){
  auto h=static_cast<Hud*>(d);
  QMutexLocker lock(&guard);instances.remove(h->source);
  QMetaObject::invokeMethod(qApp,[h]{stopSound(h);delete h;},Qt::QueuedConnection);
 };
 info.mouse_click=[](void*d,const obs_mouse_event*,int32_t button,bool up,uint32_t count){
  if(!up&&button==MOUSE_LEFT&&count==2){QMutexLocker lock(&guard);static_cast<Hud*>(d)->pending<<"confirm";}
 };
 obs_register_source(&info);dock();return true;
}
void obs_module_unload(){closeDock();}


