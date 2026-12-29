#include "hud.hpp"
#include "skin.hpp"
namespace {
QPointer<QWidget> panel;
QComboBox *slotsBox,*presets,*themes;
QPushButton *createButton,*attachButton;
QLabel *display;
HudTimeSpin *hoursBox,*minutesBox,*secondsBox;
QSpinBox *sizeBox;
QComboBox *fonts,*tones;
QSlider *volumeControl,*sizeSlider;
QLabel *volumeLabel;
QPushButton *repeatTone,*warnTone;
QPushButton *paintButton,*bgSwitch;
QWidget *durationRow;
QString synced;
Json last;
QSettings *store;
QString profile;
QString group(){
 char *name=obs_frontend_get_current_profile();
 auto key=QString::fromUtf8(name).toUtf8().toHex();bfree(name);
 return QString::fromLatin1(key)+"/";
}
void controls();
void refresh(){
 presets->clear();store->beginGroup(profile.chopped(1));presets->addItems(store->childKeys());store->endGroup();if(presets->count())presets->setCurrentIndex(0);controls();
}
void error(QString msg){QMessageBox::warning(panel,"StreamTimer HUD",msg);}
QString ask(){
 QString name=QInputDialog::getText(panel,"Пресет","Название").trimmed();
 if(name.contains('/')||name.contains('\\')||store->contains(profile+name)){
  error("Имя занято или содержит разделитель пути");return {};
 }
 return name;
}
void put(QString name,Json j){
 store->setValue(profile+name,QJsonDocument(j).toJson());store->sync();if(store->status()!=QSettings::NoError){error("Не удалось записать пресет.");return;}refresh();presets->setCurrentText(name);
}
obs_source_t* selected(){
 if(slotsBox->currentIndex()<0)return nullptr;
 auto s=obs_get_source_by_name(slotsBox->currentText().toUtf8());
 if(s&&QString::fromUtf8(obs_source_get_id(s))!="streamtimer_hud"){obs_source_release(s);return nullptr;}
 return s;
}
void controls(){
  for(auto b:panel->findChildren<QPushButton*>()){
   if(b->property("dockTool").toBool())continue;
   if(b->objectName()=="hudDeletePreset"){b->setEnabled(presets->currentIndex()>=0);continue;}
   bool needsPreset=b->text()=="Загрузить"||b->text()=="Переименовать";
   b->setEnabled(b==createButton||(slotsBox->currentIndex()>=0&&(!needsPreset||presets->count()>0)));
  }
  tones->setEnabled(slotsBox->currentIndex()>=0);volumeControl->setEnabled(slotsBox->currentIndex()>=0);
  fonts->setEnabled(slotsBox->currentIndex()>=0);sizeBox->setEnabled(slotsBox->currentIndex()>=0);sizeSlider->setEnabled(slotsBox->currentIndex()>=0);
  durationRow->setEnabled(slotsBox->currentIndex()>=0&&(last.value("mode").toInt()==0||last.value("mode").toInt()==3));
  presets->setEnabled(presets->count()>0);
}
void attach(bool fresh){
 auto sceneSrc=obs_frontend_preview_program_mode_active()?obs_frontend_get_current_preview_scene():obs_frontend_get_current_scene();
 auto scene=obs_scene_from_source(sceneSrc);
 if(!scene){obs_source_release(sceneSrc);error("Выберите сцену в OBS.");return;}
 obs_source_t *s=nullptr;
 if(fresh){
  QString base="StreamTimer HUD",name=base;
  int i=1;
  while(auto taken=obs_get_source_by_name(name.toUtf8())){
   obs_source_release(taken);name=base+" "+QString::number(++i);
  }
  auto cfg=obs_data_create();
  obs_data_set_int(cfg,"theme",themes->currentIndex());
  obs_data_set_bool(cfg,"hide",false);
  s=obs_source_create("streamtimer_hud",name.toUtf8(),cfg,nullptr);
  obs_data_release(cfg);
 }else s=selected();
 auto item=s?obs_scene_find_source(scene,obs_source_get_name(s)):nullptr;
 if(!item&&s){
  item=obs_scene_add(scene,s);
  if(item){vec2 pos{};pos.x=pos.y=24;obs_sceneitem_set_pos(item,&pos);}
 }
 if(item){
  obs_sceneitem_set_visible(item,true);
  QString name=obs_source_get_name(s);
  if(slotsBox->findText(name)<0)slotsBox->addItem(name);
  slotsBox->setCurrentText(name);
  controls();
  if(!fresh){
   auto cfg=obs_data_create();obs_data_set_bool(cfg,"hide",false);
   obs_source_update(s,cfg);obs_data_release(cfg);
  }
 }
 obs_source_release(s);obs_source_release(sceneSrc);
 if(!item)error("Не удалось добавить таймер. Проверьте выбранную сцену.");
 else obs_frontend_save();
}
Json current(){
 auto s=selected();Json j;
 if(s){auto cfg=obs_source_get_settings(s);j=settings(cfg);obs_data_release(cfg);}
 obs_source_release(s);return j;
}
void apply(Json j){
 if(!valid(j)){error("Проверьте ключи, типы, диапазоны, HH:mm и список секунд.");return;}
 if(j.value("action").toInt()&&!hudConfirm(panel,"OBS","Пресет управляет записью или эфиром. Применить?","Применить"))return;
 auto s=selected();
 if(s&&QString::fromUtf8(obs_source_get_id(s))=="streamtimer_hud"){
  auto data=obs_data_create_from_json(QJsonDocument(j).toJson());obs_source_update(s,data);obs_data_release(data);obs_frontend_save();
 }else error("Добавьте источник StreamTimer HUD.");
 obs_source_release(s);
}
void send(QString key){
 auto s=selected();
 if(s){
  // Let OBS apply pending duration/mode changes before executing the button.
  auto cfg=obs_data_create();
  obs_data_set_string(cfg,"command",key.toUtf8());
  obs_source_update(s,cfg);obs_data_release(cfg);
 }
 obs_source_release(s);
}
void syncEditor(QString name,const Json& j){
 if(name==synced&&j==last)return;
 bool changed=name!=synced;
 if(changed||j.value("duration")!=last.value("duration")){
  int v=j.value("duration").toInt();
  hoursBox->cancelPendingInteraction();minutesBox->cancelPendingInteraction();secondsBox->cancelPendingInteraction();
  hoursBox->setValue(v/3600);minutesBox->setValue(v/60%60);secondsBox->setValue(v%60);
 }
 if(!sizeSlider->isSliderDown()){QSignalBlocker a(sizeBox),b(sizeSlider);sizeBox->setValue(j.value("size").toInt());sizeSlider->setValue(j.value("size").toInt());}
 auto family=j.value("font").toString();
 if(!family.isEmpty()&&fonts->findText(family)<0)fonts->addItem(family);
 fonts->setCurrentIndex(family.isEmpty()?0:fonts->findText(family));
 auto color=background(j);
 QPixmap tile(26,16);tile.fill(color);paintButton->setIcon(QIcon(tile));
 bool on=j.value("showBg").toBool()&&!j.value("digits").toBool()&&j.value("alpha").toInt()>0;
 bgSwitch->setChecked(on);bgSwitch->setText(on?"Фон темы · вкл":"Фон темы · выкл");
 if(!tones->view()->isVisible())tones->setCurrentIndex(j.value("sound").toInt());
 if(!volumeControl->isSliderDown()){
  QSignalBlocker block(volumeControl);volumeControl->setValue(j.value("volume").toInt());
  volumeLabel->setText(QString("Громкость  %1%").arg(volumeControl->value()));
 }
 repeatTone->setChecked(j.value("loop").toBool());warnTone->setChecked(j.value("tick").toBool());
 last=j;synced=name;controls();
}
void removeTimer(QString name){
 auto s=obs_get_source_by_name(name.toUtf8());if(!s)return;
 if(QString::fromUtf8(obs_source_get_id(s))!="streamtimer_hud"){obs_source_release(s);return;}
 if(hudConfirm(panel,"Удалить таймер","Удалить «"+name+"» из всех сцен этой коллекции? Пресеты останутся.","Удалить")){
  if(!obs_source_removed(s)){
   {QMutexLocker lock(&guard);if(auto h=instances.value(s))stopSound(h);}
   obs_source_remove(s);
  }
  slotsBox->removeItem(slotsBox->findText(name));if(slotsBox->count()&&slotsBox->currentIndex()<0)slotsBox->setCurrentIndex(0);controls();obs_frontend_save();
 }
 obs_source_release(s);
}
void updateAll(){
 static int i=0;
 bool poll=++i%10==1;
 if(poll&&profile!=group()){profile=group();refresh();}
 QStringList names;
 QList<obs_source_t*> refs;
 {QMutexLocker lock(&guard);
  for(auto s:instances.keys())if(auto ref=obs_source_get_ref(s))refs<<ref;
 }
 // Hold strong references only during this UI tick, never across modal dialogs.
 for(auto s:refs){
  if(obs_source_removed(s)){obs_source_release(s);continue;}
  QString name=obs_source_get_name(s);names<<name;
  {
   QMutexLocker lock(&guard);
   if(auto h=instances.value(s)){
    if(h->pending.removeAll("confirm")&&!h->cfg["lock"].toBool()){
     QString uuid=obs_source_get_uuid(s);
     QTimer::singleShot(0,panel,[uuid,name]{
      if(hudConfirm(panel,"Сброс","Сбросить «"+name+"»?","Сбросить")){
       auto src=obs_get_source_by_uuid(uuid.toUtf8());
       {QMutexLocker lock(&guard);if(auto hud=instances.value(src))hud->pending<<"reset";}
       obs_source_release(src);
      }
     });
    }
    frame(*h);
    if(name==slotsBox->currentText()){
     syncEditor(name,h->cfg);
     if(!themes->view()->isVisible())themes->setCurrentIndex(h->cfg["theme"].toInt());
     auto&t=h->timer;
     display->setText("<b style=\"font-size:25px\">"+h->label()+"</b> &nbsp; "+QStringList{"Остановлен","Идёт","Пауза","Готово"}[t.state]+"  "+until(t));
    }
   }
  }
  obs_source_release(s);
 }
 if(poll){
  names.sort();QStringList old;for(int k=0;k<slotsBox->count();k++)old<<slotsBox->itemText(k);
  if(names!=old){auto prev=slotsBox->currentText();slotsBox->clear();slotsBox->addItems(names);if(names.contains(prev))slotsBox->setCurrentText(prev);else if(!names.empty())slotsBox->setCurrentIndex(0);}
  if(names.empty()){synced.clear();last={};}
  if(names.empty())display->setText("Выберите тему и нажмите «+ Таймер»");
  controls();
 }
}
}
static void setupTimer(obs_frontend_event event,void*){
 if(event!=OBS_FRONTEND_EVENT_FINISHED_LOADING||!panel)return;
 obs_frontend_remove_event_callback(setupTimer,nullptr);
 QTimer::singleShot(650,panel,[]{
  if(slotsBox->count()==0&&!obs_frontend_streaming_active()&&!obs_frontend_recording_active()){
   attach(true);
   blog(LOG_INFO,"StreamTimer HUD: setup selected %s",slotsBox->currentText().toUtf8().constData());
  }
 });
}
static bool registrationPending=false;
static void lateDock(obs_frontend_event event,void*){
 if(event!=OBS_FRONTEND_EVENT_FINISHED_LOADING)return;
 obs_frontend_remove_event_callback(lateDock,nullptr);registrationPending=false;dock();
}
static QWidget* buildDockPanel(){
 if(panel)return panel;
 panel=new DockSurface;
 auto layout=new QGridLayout(panel);
#ifdef STREAMTIMER_TEST_DOCK
 store=new QSettings(QSettings::IniFormat,QSettings::UserScope,"StreamTimerHUD-QA","Presets",panel);
#else
 store=new QSettings("StreamTimerHUD","Presets",panel);
#endif
 auto button=[&](QString label,int row,int col,auto fn){
  auto b=new QPushButton(label);layout->addWidget(b,row<4?row+3:row+6,col,1,row==8?2:1);
  QObject::connect(b,&QPushButton::clicked,panel,fn);
 };
 slotsBox=new HudCombo;slotsBox->setObjectName("hudSlots");slotsBox->setPlaceholderText("Нет таймеров");
 layout->addWidget(slotsBox,0,0,1,2);
 static_cast<HudCombo*>(slotsBox)->onDelete=removeTimer;
 createButton=new QPushButton("+ Таймер");attachButton=new QPushButton("Показать в сцене");
 layout->addWidget(createButton,1,0);layout->addWidget(attachButton,1,1);
 QObject::connect(createButton,&QPushButton::clicked,panel,[]{attach(true);});
 QObject::connect(attachButton,&QPushButton::clicked,panel,[]{attach(false);});
 themes=new HudCombo;themes->setObjectName("hudThemes");
 themes->addItems(timerThemes);
 auto resetTheme=new QPushButton("Сбросить тему");
 resetTheme->setToolTip("Вернуть цвета, шрифт, размер цифр, эффекты и размеры плашки выбранной темы. Ход таймера сохранится.");
 layout->addWidget(resetTheme,2,0);
 QObject::connect(resetTheme,&QPushButton::clicked,panel,[]{
  const auto base=defaults();
  Json style;
  for(auto key:{"font","size","weight","spacing","shadow","outline","glow",
                "motion","progress","showBg","digits","width","height","padding","scale",
                "overrideBg","custom","bg","text","accent","border","halo","bar","alpha"})
   style.insert(key,base.value(key));
  apply(style);
 });
 layout->addWidget(themes,2,1);
 QObject::connect(themes,&QComboBox::activated,panel,[](int index){
  if(slotsBox->currentIndex()>=0)apply({{"theme",index},{"custom",false},{"overrideBg",false}});
 });
 display=new QLabel;display->setAlignment(Qt::AlignCenter);display->setObjectName("hudClock");layout->addWidget(display,3,0,1,2);
 durationRow=new QWidget;
 auto timeLayout=new QGridLayout(durationRow);timeLayout->setContentsMargins(0,1,0,2);timeLayout->setSpacing(5);
 durationRow->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Minimum);
 durationRow->setObjectName("hudDuration");
 auto timeLabel=new QLabel("Время ↔");timeLabel->setToolTip("Колесо или Shift + перетаскивание по числу. Обычный ввод и стрелки сохранены.");timeLayout->addWidget(timeLabel,0,0);
 auto part=[&](QString suffix,int max){
  auto spin=new HudTimeSpin;spin->setRange(0,max);spin->setSuffix(suffix);spin->setKeyboardTracking(false);
  spin->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
  spin->setMinimumWidth(spin->fontMetrics().horizontalAdvance("88"+suffix)+39);
  timeLayout->addWidget(spin,0,timeLayout->count());
  QObject::connect(spin,&QSpinBox::editingFinished,panel,[]{
   if(slotsBox->currentIndex()<0||!durationRow->isEnabled())return;
   int value=hoursBox->value()*3600+minutesBox->value()*60+secondsBox->value();
   if(!value){secondsBox->setValue(1);value=1;}
   auto cfg=current();if(!cfg.isEmpty()&&value!=cfg.value("duration").toInt())apply({{"duration",value}});
  });
  return spin;
 };
 hoursBox=part(" ч",99);minutesBox=part(" мин",59);secondsBox=part(" сек",59);
 hoursBox->setObjectName("hudHours");minutesBox->setObjectName("hudMinutes");secondsBox->setObjectName("hudSeconds");
 durationRow->setToolTip("Для отсчёта и Pomodoro. Изменение сбрасывает ход таймера. Enter, колесо после паузы или отпускание Shift+перетаскивания применяют значение.");
 layout->addWidget(durationRow,4,0,1,2);
 fonts=new HudCombo;fonts->addItem("Шрифт темы");fonts->addItems(QFontDatabase::families());
 fonts->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);fonts->setMinimumContentsLength(12);
 fonts->setObjectName("hudFonts");layout->addWidget(fonts,7,0);
 QObject::connect(fonts,&QComboBox::activated,panel,[](int i){apply({{"font",i?fonts->currentText():QString("")}});});
 sizeBox=new HudSpin;sizeBox->setObjectName("hudSize");sizeBox->setRange(12,300);sizeBox->setPrefix("Размер  ");sizeBox->setSuffix(" px");
 sizeBox->setKeyboardTracking(false);layout->addWidget(sizeBox,7,1);
 auto sizeRow=new QWidget;sizeRow->setObjectName("hudSizeSliderRow");auto sizeLayout=new QGridLayout(sizeRow);sizeLayout->setContentsMargins(0,0,0,0);
 sizeLayout->addWidget(new QLabel("Размер цифр"),0,0);sizeSlider=new QSlider(Qt::Horizontal);sizeSlider->setObjectName("hudSizeSlider");sizeSlider->setRange(12,300);sizeSlider->setValue(sizeBox->value());sizeLayout->addWidget(sizeSlider,0,1);
 auto pushSize=[](int value){if(slotsBox->currentIndex()>=0&&current().value("size").toInt()!=value)apply({{"size",value}});};
 QObject::connect(sizeBox,qOverload<int>(&QSpinBox::valueChanged),panel,[](int value){QSignalBlocker lock(sizeSlider);sizeSlider->setValue(value);});
 QObject::connect(sizeBox,&QSpinBox::editingFinished,panel,[pushSize]{pushSize(sizeBox->value());});
 QObject::connect(sizeSlider,&QSlider::valueChanged,panel,[pushSize](int value){QSignalBlocker lock(sizeBox);sizeBox->setValue(value);if(!sizeSlider->isSliderDown())pushSize(value);});
 QObject::connect(sizeSlider,&QSlider::sliderReleased,panel,[pushSize]{pushSize(sizeSlider->value());});
 layout->addWidget(sizeRow,21,0,1,2);
 paintButton=new QPushButton("Цвет панели");layout->addWidget(paintButton,8,0);
 QObject::connect(paintButton,&QPushButton::clicked,panel,[]{
  auto j=current();if(j.empty())return;
  auto picked=chooseHudColor(background(j),panel,"Фон таймера");
  if(picked.isValid())apply({{"showBg",true},{"digits",false},{"alpha",j.value("alpha").toInt()?j.value("alpha").toInt():72},{"bg",double(0xff000000u|picked.red()|(picked.green()<<8)|(picked.blue()<<16))},{"overrideBg",true}});
 });
 bgSwitch=new QPushButton("Фон темы");bgSwitch->setCheckable(true);bgSwitch->setObjectName("hudBgSwitch");
 bgSwitch->setToolTip("Скрыть или показать фон таймера в кадре. Выбранный цвет сохранится.");layout->addWidget(bgSwitch,8,1);
 QObject::connect(bgSwitch,&QPushButton::clicked,panel,[](bool show){
  Json j{{"showBg",show}};
  if(show){j["digits"]=false;if(!current().value("alpha").toInt())j["alpha"]=72;}
  apply(j);
 });
 auto del=new QPushButton("Удалить таймер");layout->addWidget(del,9,0);
 QObject::connect(del,&QPushButton::clicked,panel,[]{removeTimer(slotsBox->currentText());});
 auto props=new QPushButton("Свойства");layout->addWidget(props,9,1);
 QObject::connect(props,&QPushButton::clicked,panel,[]{auto s=selected();if(s)obs_frontend_open_source_properties(s);obs_source_release(s);});
 button("Старт / Стоп",2,0,[]{send("toggle");});
 button("Пауза / Продолжить",2,1,[]{send("pause");});
 button("Сброс",3,0,[]{send("reset");});
 button("Слушать",3,1,[]{auto j=current();sound(nullptr,j["sound"].toInt(),j["volume"].toInt());});
 presets=new HudCombo;presets->setObjectName("hudPresets");presets->setPlaceholderText("Нет пресетов");
 presets->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
 presets->setMinimumContentsLength(8);
 layout->addWidget(presets,10,0);
 auto removePreset=new QPushButton("Удалить пресет");
 removePreset->setObjectName("hudDeletePreset");
 removePreset->setToolTip("Удалить выбранный пресет, сохранив таймер и его текущие настройки");
 layout->addWidget(removePreset,10,1);
 auto erasePreset=[](QString name){
  const auto key=profile+name;
  if(name.isEmpty()||!store->contains(key))return;
  if(!hudConfirm(panel,"Удалить пресет","Удалить пресет «"+name+"»?","Удалить"))return;
  store->remove(key);store->sync();refresh();
  if(store->status()!=QSettings::NoError)error("Не удалось удалить пресет.");
 };
 static_cast<HudCombo*>(presets)->onDelete=erasePreset;
 QObject::connect(removePreset,&QPushButton::clicked,panel,[erasePreset]{erasePreset(presets->currentText());});
 button("Сохранить",5,0,[]{auto j=current();if(j.empty())return;auto n=ask();if(!n.isEmpty())put(n,j);});
 button("Загрузить",5,1,[]{apply(QJsonDocument::fromJson(store->value(profile+presets->currentText()).toByteArray()).object());});
 button("Переименовать",6,0,[]{
  auto k=profile+presets->currentText();if(!store->contains(k))return;
  auto n=ask();if(n.isEmpty())return;
  store->setValue(profile+n,store->value(k));store->remove(k);refresh();presets->setCurrentText(n);
 });
 button("Импорт JSON",7,0,[]{
  QFile file(QFileDialog::getOpenFileName(panel,"Импорт",{},"JSON (*.json)",nullptr,QFileDialog::DontUseNativeDialog));if(file.fileName().isEmpty())return;
  if(!file.open(QIODevice::ReadOnly)||file.size()>65536){error("Не удалось прочитать файл до 64 КиБ");return;}
  QJsonParseError e;auto doc=QJsonDocument::fromJson(file.readAll(),&e);
  if(e.error){error(e.errorString()+" @ "+QString::number(e.offset));return;}
  apply(doc.object());
 });
 button("Экспорт JSON",7,1,[]{
  auto j=current();if(j.empty())return;
  auto path=QFileDialog::getSaveFileName(panel,"Экспорт","timer.json","JSON (*.json)",nullptr,QFileDialog::DontUseNativeDialog);if(path.isEmpty())return;
  QSaveFile file(path);auto data=QJsonDocument(j).toJson();
  if(!file.open(QIODevice::WriteOnly)||file.write(data)!=data.size()||!file.commit())error(file.errorString());
 });
 button("Сохранить палитру",6,1,[]{
  auto j=current();if(j.empty())return;auto name=ask();if(name.isEmpty())return;
  Json palette{{"custom",j.value("custom")}};
  for(auto key:{"overrideBg","showBg","theme","bg","text","accent","bar","border","halo","alpha"})palette[key]=j.value(key);
  put(name,palette);
 });


 tones=new HudCombo;tones->setObjectName("hudTones");tones->addItems(signalNames);
 layout->addWidget(new QLabel("Сигнал окончания"),16,0);layout->addWidget(tones,16,1);
 volumeLabel=new QLabel("Громкость");volumeControl=new QSlider(Qt::Horizontal);
 volumeControl->setObjectName("hudVolume");volumeControl->setRange(0,100);
 layout->addWidget(volumeLabel,17,0);layout->addWidget(volumeControl,17,1);
 repeatTone=new QPushButton("Повтор до стопа");warnTone=new QPushButton("Тик до финиша");
 repeatTone->setCheckable(true);warnTone->setCheckable(true);
 layout->addWidget(repeatTone,18,0);layout->addWidget(warnTone,18,1);
 auto play=new QPushButton("Прослушать");auto mute=new QPushButton("Стоп звука");
 layout->addWidget(play,19,0);layout->addWidget(mute,19,1);
 auto note=new QLabel("Тик работает отдельно от сигнала окончания.");
 note->setWordWrap(true);note->setObjectName("dockHint");layout->addWidget(note,20,0,1,2);
 QObject::connect(tones,&QComboBox::activated,panel,[](int i){stopSound(nullptr);apply({{"sound",i}});});
 QObject::connect(volumeControl,&QSlider::valueChanged,panel,[](int v){
  volumeLabel->setText(QString("Громкость  %1%").arg(v));
  if(!volumeControl->isSliderDown())apply({{"volume",v}});
 });
 QObject::connect(volumeControl,&QSlider::sliderReleased,panel,[]{apply({{"volume",volumeControl->value()}});});
 QObject::connect(repeatTone,&QPushButton::clicked,panel,[](bool active){apply({{"loop",active}});});
 QObject::connect(warnTone,&QPushButton::clicked,panel,[](bool active){apply({{"tick",active}});});
 QObject::connect(play,&QPushButton::clicked,panel,[]{sound(nullptr,tones->currentIndex(),volumeControl->value());});
 QObject::connect(mute,&QPushButton::clicked,panel,[]{stopSound(nullptr);send("silence");});
 installSkin(panel,layout);
 QObject::connect(slotsBox,&QComboBox::currentTextChanged,panel,[](QString name){
  auto j=current();if(!j.empty())syncEditor(name,j);
 });
 controls();
 display->setText("Выберите тему и нажмите «+ Таймер»");
 return panel;
}
// OBS owns visibility and layout. The only registration operation is AddDockById.
using RegisterDock=std::function<bool(const char*,const char*,void*)>;
static bool registerPanel(QWidget* widget,const RegisterDock& add){
 return add("streamtimer.hud","StreamTimer HUD",widget);
}
#ifdef STREAMTIMER_TEST_DOCK
QWidget* createDockUIForTest(){return buildDockPanel();}
bool registerDockForTest(const RegisterDock& add){return registerPanel(buildDockPanel(),add);}
#endif
void dock(){
 if(panel)return;
 if(!obs_frontend_get_main_window()){
  if(!registrationPending){obs_frontend_add_event_callback(lateDock,nullptr);registrationPending=true;}
  blog(LOG_WARNING,"StreamTimerHUD: main window unavailable; waiting for FINISHED_LOADING");
  return;
 }
 buildDockPanel();
 if(!registerPanel(panel,obs_frontend_add_dock_by_id)){
  blog(LOG_ERROR,"StreamTimerHUD: dock registration failed (streamtimer.hud)");
  delete panel.data();panel=nullptr;return;
 }
 blog(LOG_INFO,"StreamTimerHUD 1.2.5: dock registered (streamtimer.hud); visibility and layout are managed by OBS");
 auto timer=new QTimer(panel);QObject::connect(timer,&QTimer::timeout,panel,updateAll);timer->start(33);
 if(qEnvironmentVariable("STREAMTIMER_FIRST_SETUP")=="1"){
  qunsetenv("STREAMTIMER_FIRST_SETUP");
  obs_frontend_add_event_callback(setupTimer,nullptr);
 }
}
void closeDock(){
 if(registrationPending){obs_frontend_remove_event_callback(lateDock,nullptr);registrationPending=false;}
 obs_frontend_remove_event_callback(setupTimer,nullptr);
 if(panel)obs_frontend_remove_dock("streamtimer.hud");
 stopSound(nullptr);
}


















