#include "hud.hpp"
struct Field{const char *key,*name;QJsonValue def;int min=0,max=0;QStringList options={};};
static const Field fields[]={
 {"mode","Режим",0,0,3,{"Отсчёт","Секундомер","До времени","Pomodoro"}},
 {"duration","Длительность / работа (с)",300,1,359999},
 {"target","Цель HH:mm","00:00"},{"rest","Перерыв (с)",300,1,86400},{"cycles","Циклы",4,1,100},
 {"restore","Восстановление",true},{"lock","Запрет сброса",false},
 {"hours","Часы",false},{"tenths","Десятые",false},{"until","Показать время окончания",true},
 {"showBg","Показывать фон темы",true},{"digits","Только цифры",false},{"width","Ширина",440,200,1200},{"height","Высота",164,100,600},
 {"padding","Отступ",18,0,80},{"scale","Масштаб % (0 = авто)",0,0,300},
 {"theme","Тема",0,0,int(timerThemes.size())-1,timerThemes},
 {"font","Шрифт (пусто = тема)",""},{"size","Кегль в пикселях",76,12,300},{"weight","Вес",700,100,900},
 {"spacing","Интервал",1,-3,20},{"shadow","Тень",true},{"outline","Контур",0,0,6},{"glow","Свечение",6,0,20},
 {"motion","Смена цифр",1,0,2,{"Без","Fade","Slide"}},{"progress","Прогресс",1,0,2,{"Нет","Полоса","Кольцо"}},
 {"overrideBg","Выбранный фон",false},{"custom","Своя палитра",false},{"bg","Фон",4294912016.,0,0},{"text","Цифры",4294967295.,0,0},
 {"accent","Акцент",4294951936.,0,0},{"border","Рамка",4294967295.,0,0},{"halo","Ореол",4294951936.,0,0},{"bar","Полоса",4294951936.,0,0},
 {"alpha","Непрозрачность фона %",72,0,100},{"hide","Автоскрытие",false},{"delay","Задержка скрытия (с)",5,0,600},
 {"warnings","Предупреждения, секунды","60,30,10"},{"tick","Тихий тик",true},{"effect","Финальная анимация",true},
 {"action","При завершении",0,0,3,{"Ничего","Пауза записи","Стоп записи","Стоп эфира"}},
 {"scenes","Сцены через | (пусто = все)",""},{"visibility","Менять видимость элементов сцен",false},
 {"sound","Сигнал",1,0,9,signalNames},
 {"volume","Громкость %",35,0,100},{"loop","Повтор до остановки",false}
};
Json defaults(){Json j;for(auto&f:fields)j[f.key]=f.def;return j;}
bool valid(Json j){
 if(j.isEmpty())return false;
 Json d=defaults();
 for(auto i=j.begin();i!=j.end();++i){
  auto v=i.value();
  if(!d.contains(i.key())||d.value(i.key()).type()!=v.type())return false;
  for(auto&f:fields)if(i.key()==f.key&&v.isDouble()){
   double n=v.toDouble();
   if(n!=floor(n)||n<f.min||n>(f.max?double(f.max):4294967295.))return false;
  }
  if(v.toString().size()>2048)return false;
 }
 if(j.contains("target")&&!QTime::fromString(j["target"].toString(),"HH:mm").isValid())return false;
 return QRegularExpression(R"(^\s*(?:[1-9]\d{0,5}\s*(?:,\s*[1-9]\d{0,5}\s*)*)?$)").match(j["warnings"].toString()).hasMatch();
}
Json settings(obs_data_t*s){
 Json j=defaults();
 for(auto&f:fields){
  if(!obs_data_has_user_value(s,f.key))continue;
  QJsonValue v=f.def.isBool()?QJsonValue(obs_data_get_bool(s,f.key)):
    f.def.isString()?QJsonValue(QString::fromUtf8(obs_data_get_string(s,f.key))):QJsonValue(double(obs_data_get_int(s,f.key)));
  if(valid({{f.key,v}}))j[f.key]=v;
 }
 return j;
}
obs_properties_t *properties(void*){
 auto p=obs_properties_create();
 for(auto&f:fields){
  if(!f.options.empty()){
   auto l=obs_properties_add_list(p,f.key,f.name,OBS_COMBO_TYPE_LIST,OBS_COMBO_FORMAT_INT);
   int n=0;for(auto v:f.options)obs_property_list_add_int(l,v.toUtf8(),n++);
  }else if(f.def.isBool())obs_properties_add_bool(p,f.key,f.name);
  else if(f.def.isString())obs_properties_add_text(p,f.key,f.name,OBS_TEXT_DEFAULT);
  else if(!f.max)obs_properties_add_color(p,f.key,f.name);
  else obs_properties_add_int(p,f.key,f.name,f.min,f.max,1);
 }
 return p;
}




