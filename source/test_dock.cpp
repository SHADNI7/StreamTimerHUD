#include "src/hud.hpp"
#include "src/skin.hpp"
#include <iostream>
#include <set>
QWidget* createDockUIForTest();
bool registerDockForTest(const std::function<bool(const char*,const char*,void*)>&);
struct ResizeProbe:QObject{int count=0;bool eventFilter(QObject*,QEvent*e)override{if(e->type()==QEvent::Resize)count++;return false;}};
void require(bool v,const char* why){if(!v){std::cerr<<"FAIL "<<why<<"\n";std::exit(2);}}
int main(int argc,char**argv){
 QApplication app(argc,argv);app.setStyle("Fusion");
 QSettings::setDefaultFormat(QSettings::IniFormat); QTemporaryDir pref;
 require(pref.isValid(),"temporary QSettings");
 QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,pref.path());
 QSettings::setPath(QSettings::IniFormat,QSettings::SystemScope,pref.path());
 QSettings iso(QSettings::IniFormat,QSettings::UserScope,"StreamTimerHUD-QA","DockStyle");
 require(iso.fileName().startsWith(pref.path()),"explicit isolated INI location");
 QString out=argc>1?QString::fromLocal8Bit(argv[1]):QDir::currentPath();
 QDir().mkpath(out);
 auto waitFit=[&](int ms=100){QEventLoop loop;QTimer::singleShot(ms,&loop,&QEventLoop::quit);loop.exec();app.processEvents();};
 auto build=[&]{auto dock=createDockUIForTest();require(dock!=nullptr,"real factory");dock->resize(440,650);dock->show();app.processEvents();return dock;};
 auto dock=build();auto select=dock->findChild<QComboBox*>("dockScheme");
 require(select&&select->count()==6,"six dock themes");
 auto themeMenu=dock->findChild<QComboBox*>("hudThemes");require(themeMenu&&themeMenu->count()==12&&themeMenu->itemText(8)=="Aurora"&&themeMenu->itemText(10)=="Ember"&&themeMenu->itemText(11)=="Lunar","12 overlay themes and original ID mapping");
 auto clock=dock->findChild<QLabel*>("hudClock");require(clock,"clock label");
 auto size=dock->findChild<QSpinBox*>("hudSize");auto sizeSlide=dock->findChild<QSlider*>("hudSizeSlider");
 require(size&&sizeSlide&&sizeSlide->minimum()==12&&sizeSlide->maximum()==300,"size range");
 size->setValue(132);require(sizeSlide->value()==132,"spin updates slider");
 sizeSlide->setValue(220);require(size->value()==220,"slider updates spin");
 clock->setText("<b style=\"font-size:25px\">04:21</b> &nbsp; Идёт до 17:00");
 // Show the real available-control styling; no OBS source or hardware is opened.
 for(auto b:dock->findChildren<QPushButton*>())b->setEnabled(true);
 for(auto b:dock->findChildren<QComboBox*>())b->setEnabled(true);
 for(auto b:dock->findChildren<QSpinBox*>())b->setEnabled(true);
 auto selector=dock->findChild<QComboBox*>("hudSlots");{QSignalBlocker stop(selector);selector->addItem("StreamTimer HUD");selector->setCurrentIndex(0);}
 dock->findChild<QWidget*>("hudDuration")->setEnabled(true);
 dock->findChild<QSpinBox*>("hudMinutes")->setValue(4);dock->findChild<QSpinBox*>("hudSeconds")->setValue(21);dock->findChild<QSpinBox*>("hudSize")->setValue(76);
 auto pages=static_cast<HudPages*>(dock->findChild<QWidget*>("hudPages"));require(pages,"pages");
 auto scroll=dock->findChild<QScrollArea*>("hudScroll");auto brand=dock->findChild<QLabel*>("hudBrand");
 require(scroll&&brand,"compact scroll and brand");
 auto layoutTest=[&](QWidget*root,int width,int tall,bool active){
  root->resize(width,tall);waitFit();
  auto sc=root->findChild<QScrollArea*>("hudScroll");auto st=static_cast<HudPages*>(root->findChild<QWidget*>("hudPages"));auto cr=root->findChild<QLabel*>("hudBrand");
  for(auto title:{"Таймер","Пресеты","Панель","Звук"}){
   for(auto b:root->findChildren<QPushButton*>())if(b->text()==title)b->click();waitFit();
   auto page=st->currentWidget();int bottom=page->mapTo(root,QPoint(0,page->height())).y();
   int top=cr->mapTo(root,QPoint(0,0)).y();
   require(top-bottom>=-3&&top-bottom<=28,"branding stays directly below active page");
   if(st->height()>page->sizeHint().height()+16)std::cerr<<"page "<<st->currentIndex()<<" actual "<<st->height()<<" hint "<<page->sizeHint().height()<<" min "<<page->minimumSizeHint().height()<<"\n";
   require(st->height()<=page->sizeHint().height()+16,"active page, not tallest hidden page");
   require(sc->horizontalScrollBar()->maximum()==0,"no horizontal scrolling in normal/narrow width");
  }
  for(auto b:root->findChildren<QPushButton*>())if(b->text()=="Таймер")b->click();app.processEvents();
  auto tallShot=root->grab();require(tallShot.save(out+(active?"/Tall_active.png":"/Tall_no_timer.png")),"tall compact screenshot");
  int contentHeight=root->property("hudPaintHeight").toInt();
  require(contentHeight>0&&contentHeight<root->height()-50,"fallback clips themed paint to actual content");
  auto img=tallShot.toImage();require(QColor::fromRgba(img.pixel(2,img.height()-18)).rgb()==QColor("#1a1d22").rgb(),"forced surplus neutral host background");
  root->resize(width,300);app.processEvents();
  require(sc->verticalScrollBar()->maximum()>0,"short dock scrolls only when necessary");
  sc->verticalScrollBar()->setValue(sc->verticalScrollBar()->maximum());app.processEvents();
  require(cr->mapTo(sc->viewport(),QPoint(0,cr->height())).y()<=sc->viewport()->height()+2,"last content reachable");
  require(root->grab().save(out+(active?"/Short_active.png":"/Short_no_timer.png")),"short scroll screenshot");
  sc->verticalScrollBar()->setValue(0);root->resize(440,650);app.processEvents();
 };
 layoutTest(dock,340,802,true);
 std::set<QString> palettes;
 for(int k=0;k<6;k++){
  select->setCurrentIndex(k);app.processEvents();
  require(dock->property("hudSurface").value<QColor>()==QColor(dockPalette(k).base),"surface palette");
  require(dock->styleSheet().contains(dockPalette(k).accent),"theme accent");
  palettes.insert(dock->styleSheet());
  for(auto b:dock->findChildren<QPushButton*>())if(b->text()=="Таймер")b->click();app.processEvents();
  require(dock->grab().save(out+QString("/Dock_theme_%1.png").arg(k)),"actual dock screenshot");
  for(auto b:dock->findChildren<QPushButton*>())if(b->text()=="Панель")b->click();app.processEvents();
  require(dock->grab().save(out+QString("/Dock_settings_%1.png").arg(k)),"actual settings screenshot");
 }
 require(palettes.size()==6,"six distinct styles");
 delete dock;app.processEvents();dock=build();select=dock->findChild<QComboBox*>("dockScheme");
 require(select->currentIndex()==5,"saved theme after recreating real UI");
 select->setCurrentIndex(0);
 layoutTest(dock,340,802,false);
 dock->resize(360,650);app.processEvents();
 require(dock->grab().save(out+"/Dock_narrow.png"),"narrow screenshot");
 delete dock;
 // Test real modal UI and both picker entrypoint titles without a live source.
 auto modalParent=build();modalParent->resize(390,650);app.processEvents();
 auto inside=[](QDialog*dialog,QWidget*control){
  if(!control||!control->isVisible())return false;
  QRect r(control->mapTo(dialog,QPoint(0,0)),control->size());return dialog->rect().contains(r);
 };
 QTimer::singleShot(0,[&]{
  auto dlg=qobject_cast<QDialog*>(QApplication::activeModalWidget());require(dlg,"actual picker dialog");
  auto yes=dlg->findChild<QPushButton*>("modalPrimary"),no=dlg->findChild<QPushButton*>("modalCancel");require(inside(dlg,yes)&&inside(dlg,no),"picker buttons visible");
  auto spins=dlg->findChildren<QSpinBox*>();require(spins.size()==3,"RGB channels");
  for(auto spin:spins)require(inside(dlg,spin),"all RGB fields visible");
  require(inside(dlg,dlg->findChild<QLineEdit*>("pickerHex")),"hex visible");
  require(dlg->grab().save(out+"/Picker_accent.png"),"picker screenshot");
  spins[0]->setValue(123);yes->click();
 });
 QColor picked=chooseHudColor(QColor("#112233"),modalParent,"Акцент панели");require(picked.isValid()&&picked.red()==123,"RGB edit accepted");
 QTimer::singleShot(0,[&]{
  auto dlg=qobject_cast<QDialog*>(QApplication::activeModalWidget());require(dlg,"second picker");
  auto no=dlg->findChild<QPushButton*>("modalCancel");require(inside(dlg,no),"second picker bottom button visible");
  require(dlg->grab().save(out+"/Picker_background.png"),"background picker screenshot");no->click();
 });
 require(!chooseHudColor(QColor("#ef43c7"),modalParent,"Фон таймера").isValid(),"cancel returns no color");
 QTimer::singleShot(0,[&]{
  auto dlg=qobject_cast<QDialog*>(QApplication::activeModalWidget());require(dlg,"delete confirmation modal");
  auto yes=dlg->findChild<QPushButton*>("modalPrimary"),no=dlg->findChild<QPushButton*>("modalCancel");
  require(inside(dlg,yes)&&inside(dlg,no)&&no->isDefault(),"full Russian buttons and Cancel default");
  auto label=dlg->findChild<QLabel*>();require(label&&label->wordWrap()&&inside(dlg,label),"wrapped complete message");
  require(dlg->grab().save(out+"/Confirm_delete.png"),"delete confirmation screenshot");no->click();
 });
 require(!hudConfirm(modalParent,"Удалить таймер","Удалить «StreamTimer HUD» из всех сцен этой коллекции? Пресеты останутся.","Удалить"),"cancel confirmed false");
 QTimer::singleShot(0,[&]{auto dlg=qobject_cast<QDialog*>(QApplication::activeModalWidget());require(dlg,"confirm dialog again");dlg->findChild<QPushButton*>("modalPrimary")->click();});
 require(hudConfirm(modalParent,"Удалить таймер","Удалить тестовый источник? Пресеты останутся.","Удалить"),"confirm returned true");
 delete modalParent;
 // The exact AddDockById adapter is exercised with a real QMainWindow plus a
 // sibling dock. No other dock or main window is resized by production code.
 {
  QMainWindow main;main.resize(930,1000);main.setDockNestingEnabled(true);
  auto central=new QWidget;main.setCentralWidget(central);
  QPalette pal=main.palette();pal.setColor(QPalette::Window,QColor("#252c36"));main.setPalette(pal);
  QDockWidget sibling("Соседняя панель",&main);sibling.setObjectName("fixtureSibling");
  sibling.setWidget(new QLabel("OBS-like соседняя док-панель"));main.addDockWidget(Qt::RightDockWidgetArea,&sibling);
  QDockWidget host("StreamTimer HUD",&main);host.setObjectName("streamtimer.hud");QWidget* dock=nullptr;int calls=0;
  auto menu=main.menuBar()->addMenu("Док-панели");
  require(registerDockForTest([&](const char*id,const char*title,void*widget){
   ++calls;require(QString::fromUtf8(id)=="streamtimer.hud"&&QString::fromUtf8(title)=="StreamTimer HUD","exact OBS dock identifiers");
   dock=static_cast<QWidget*>(widget);host.setWidget(dock);main.addDockWidget(Qt::RightDockWidgetArea,&host);
   menu->addAction(host.toggleViewAction());host.setFloating(true);host.hide();return true;
  }),"stock dock registration adapter");
  main.show();waitFit();require(calls==1&&!host.isVisible(),"registered but never forced open");
  require(menu->actions().contains(host.toggleViewAction()),"in dock menu");
  host.toggleViewAction()->trigger();waitFit();require(host.isVisible(),"user opens own dock via menu");
  host.setFloating(false);host.show();sibling.show();main.splitDockWidget(&host,&sibling,Qt::Vertical);waitFit();
  QByteArray openLayout=main.saveState();host.hide();main.restoreState(openLayout);waitFit();
  require(host.isVisible()&&!host.isFloating(),"OBS-like restored already-open dock layout remains");
  host.hide();QByteArray hiddenLayout=main.saveState();host.show();main.restoreState(hiddenLayout);waitFit();
  require(!host.isVisible(),"OBS-like restored hidden dock stays hidden");
  // Force the earlier problematic 340 logical px width ~= 425 physical at 125%
  // and a large vertical allocation. Production layout must constrain itself.
  host.show();host.setFloating(false);main.splitDockWidget(&host,&sibling,Qt::Vertical);waitFit();
  dock->setMaximumHeight(QWIDGETSIZE_MAX);host.setMaximumHeight(QWIDGETSIZE_MAX);
  const QSize mainSaved=main.size();main.resizeDocks({&host,&sibling},{784,180},Qt::Vertical);
  main.resizeDocks({&host},{340},Qt::Horizontal);waitFit(180);
  int preferred=dock->property("hudPaintHeight").toInt();
  int allowance=std::clamp(host.sizeHint().height()-dock->sizeHint().height(),0,80)+20;
  std::cout<<"Docked height "<<host.height()<<" root "<<dock->height()<<" preferred "<<preferred<<" sibling "<<sibling.height()<<"\n";
  require(host.height()>preferred+allowance,"docked height controlled by OBS layout");
  require(host.maximumHeight()==QWIDGETSIZE_MAX&&dock->maximumHeight()==QWIDGETSIZE_MAX,"docked sizing unconstrained");
  require(main.size()==mainSaved&&sibling.isVisible(),"main geometry/sibling visibility preserved");
  require(dock->grab().save(out+"/Docked_actual_fit.png"),"actual docked fit screenshot");
  require(main.grab().save(out+"/Docked_sibling_layout.png"),"docked sibling allocation screenshot");
  host.setFloating(true);host.show();
  host.move(100,100);host.resize(340,784);const QPoint pos=host.pos();const int initialWidth=host.width(),initialHeight=host.height();
  waitFit(180);preferred=dock->property("hudPaintHeight").toInt();
  std::cout<<"Floating forced "<<initialWidth<<"x"<<initialHeight<<" -> "<<host.width()<<"x"<<host.height()<<" content "<<preferred<<"\n";
  require(initialHeight>=760&&host.height()<initialHeight-80,"actual tall floating host shrinks");
  require(host.width()==initialWidth&&host.pos()==pos,"floating width and position preserved");
  require(dock->height()<=preferred+20,"floating no themed surplus");
  require(host.grab().save(out+"/Floating_actual_fit_no_timer.png"),"actual floating no timer fit screenshot");
  host.resize(340,700);waitFit(200);require(host.height()>=690,"floating manual enlargement persists");
  std::cout<<"Floating size limits host "<<host.maximumHeight()<<" root "<<dock->maximumHeight()<<"\n";require(host.maximumHeight()>1000&&dock->maximumHeight()==QWIDGETSIZE_MAX,"floating manual sizing unconstrained");
  require(host.grab().save(out+"/Floating_manual_enlarged.png"),"floating enlarged screenshot");
  // A page switch may refit the floating window; manual resize events alone never do.
  for(auto b:dock->findChildren<QPushButton*>())if(b->text()==QString::fromUtf8("Панель"))b->click();waitFit();
  for(auto b:dock->findChildren<QPushButton*>())if(b->text()==QString::fromUtf8("Таймер"))b->click();waitFit();
  auto clock=dock->findChild<QLabel*>("hudClock");clock->setText("<b style=\"font-size:25px\">04:21</b> &nbsp; Идёт до 17:00");waitFit();
  require(host.grab().save(out+"/Floating_actual_fit_active.png"),"actual floating active fit screenshot");
  for(auto title:{"Таймер","Пресеты","Панель","Звук"}){
   for(auto b:dock->findChildren<QPushButton*>())if(b->text()==title)b->click();waitFit(150);
   preferred=dock->property("hudPaintHeight").toInt();
   require(dock->height()<=preferred+20,"each floating tab fitted");
  }
  ResizeProbe probe;host.installEventFilter(&probe);waitFit(250);require(probe.count<=1,"stable window does not resize repeatedly");host.removeEventFilter(&probe);
  host.resize(host.width(),240);waitFit(130);
  auto sc=dock->findChild<QScrollArea*>("hudScroll");
  require(host.height()<=255&&sc->verticalScrollBar()->maximum()>0,"manual short floating height remains scrollable");
  sc->verticalScrollBar()->setValue(sc->verticalScrollBar()->maximum());app.processEvents();
  require(host.grab().save(out+"/Floating_short_scroll.png"),"short floating scroll screenshot");
  for(auto b:dock->findChildren<QPushButton*>())if(b->text()=="Панель")b->click();waitFit();
  auto pin=dock->findChild<QPushButton*>("dockPin");require(pin&&pin->isEnabled(),"floating only pin available");
  const auto geo=host.geometry();pin->click();waitFit();
  require(host.windowFlags().testFlag(Qt::WindowStaysOnTopHint)&&!main.windowFlags().testFlag(Qt::WindowStaysOnTopHint),"pin affects only floating dock");
  require(host.geometry().size()==geo.size(),"pin preserves dock size");
  auto select=dock->findChild<QComboBox*>("dockScheme");
  for(int n=0;n<6;n++){select->setCurrentIndex(n);waitFit();require(host.grab().save(out+QString("/Floating_theme_%1.png").arg(n)),"floating theme screenshot");}
  host.setFloating(false);waitFit();require(!pin->isEnabled(),"docked pin disabled");
  require(host.grab().save(out+"/Docked_panel.png"),"docked screenshot");
  host.setFloating(true);waitFit();require(pin->isEnabled()&&pin->isChecked()&&host.windowFlags().testFlag(Qt::WindowStaysOnTopHint),"pin preference restored on floating");
  pin->click();waitFit();require(!host.windowFlags().testFlag(Qt::WindowStaysOnTopHint),"toggle always on top off");
 }
 // The user's actual entry point: mouse-drag the divider between a tabbed
 // dock group and a Scenes-like dock in a real QMainWindow.
 {
  QMainWindow main;main.resize(1040,850);main.setDockNestingEnabled(true);
  auto center=new QWidget;main.setCentralWidget(center);
  QDockWidget timer("StreamTimer HUD",&main);timer.setObjectName("streamtimer.hud");
  QDockWidget clip("ClipDock",&main);clip.setObjectName("clip.test");clip.setWidget(new QLabel("ClipDock"));
  QDockWidget stats("OBS Stability",&main);stats.setObjectName("stats.test");stats.setWidget(new QLabel("Stats"));
  QDockWidget scenes("Scenes",&main);scenes.setObjectName("scenes.test");scenes.setWidget(new QListWidget);
  main.addDockWidget(Qt::RightDockWidgetArea,&timer);auto dock=createDockUIForTest();timer.setWidget(dock);
  main.addDockWidget(Qt::RightDockWidgetArea,&scenes);
  main.splitDockWidget(&timer,&scenes,Qt::Vertical);
  main.addDockWidget(Qt::RightDockWidgetArea,&clip);main.tabifyDockWidget(&timer,&clip);
  main.addDockWidget(Qt::RightDockWidgetArea,&stats);main.tabifyDockWidget(&timer,&stats);
  main.show();timer.raise();waitFit(160);
  main.resizeDocks({&timer,&scenes},{480,310},Qt::Vertical);main.resizeDocks({&timer},{340},Qt::Horizontal);waitFit();
  require(main.tabifiedDockWidgets(&timer).size()==2,"real tabified group");
  auto drag=[&](int dy){
   const auto before=scenes.geometry();const QPoint p(before.center().x(),before.top()-2);
   auto send=[&](QEvent::Type type,QPoint pt,Qt::MouseButton btn,Qt::MouseButtons buttons){
    QMouseEvent ev(type,QPointF(pt),QPointF(main.mapToGlobal(pt)),btn,buttons,Qt::NoModifier);QApplication::sendEvent(&main,&ev);
   };
   send(QEvent::MouseMove,p,Qt::NoButton,Qt::NoButton);
   send(QEvent::MouseButtonPress,p,Qt::LeftButton,Qt::LeftButton);
   for(int i=1;i<=5;i++){send(QEvent::MouseMove,p+QPoint(0,dy*i/5),Qt::NoButton,Qt::LeftButton);app.processEvents();}
   send(QEvent::MouseButtonRelease,p+QPoint(0,dy),Qt::LeftButton,Qt::NoButton);waitFit(130);
   std::cout<<"Splitter dy="<<dy<<" scenes top "<<before.top()<<" -> "<<scenes.geometry().top()<<" timer max "<<timer.maximumHeight()<<" root max "<<dock->maximumHeight()<<"\\n";
   return scenes.geometry().top()-before.top();
  };
  // Reproduce the exact previous cap, then remove it as the corrected production path does.
  const int oldContent=dock->property("hudPaintHeight").toInt();
  dock->setMaximumHeight(oldContent);timer.setMaximumHeight(oldContent+std::clamp(timer.sizeHint().height()-dock->sizeHint().height(),0,80));
  waitFit();main.resizeDocks({&timer,&scenes},{900,30},Qt::Vertical);waitFit();
  const int blocked=drag(135);
  require(blocked<35,"1.2.5 maximumHeight reproduces blocked downward splitter");
  require(main.grab().save(out+"/Tabbed_legacy_constraint.png"),"old constrained layout screenshot");
  dock->setMaximumHeight(QWIDGETSIZE_MAX);timer.setMaximumHeight(QWIDGETSIZE_MAX);
  main.resizeDocks({&timer,&scenes},{480,310},Qt::Vertical);waitFit();
  require(main.grab().save(out+"/Tabbed_before_drag.png"),"tabbed screenshot");
  int down=drag(135);require(down>70,"mouse divider drag down (Scenes shrinks) with timer selected");
  require(main.grab().save(out+"/Tabbed_after_drag_down.png"),"tabbed down screenshot");
  int up=drag(-155);require(up<-70,"mouse divider drag up (Scenes expands)");
  clip.raise();waitFit();require(drag(100)>50,"divider remains free with inactive timer tab");
  stats.raise();waitFit();require(drag(-100)<-50,"divider remains free with third tab");
  timer.raise();waitFit();auto state=main.saveState();timer.setFloating(true);timer.show();waitFit();timer.setFloating(false);waitFit();require(main.restoreState(state),"restore tabbed layout state");timer.raise();waitFit();
  require(drag(95)>45,"divider works after float/dock/restoreState");
  timer.hide();waitFit();clip.raise();waitFit();require(drag(-95)<-45,"divider works when timer hidden");
  timer.show();timer.raise();waitFit();require(drag(75)>35,"divider works after timer shown again");
  require(main.grab().save(out+"/Tabbed_after_restore.png"),"tabbed restored screenshot");
  main.resizeDocks({&timer,&scenes},{760,80},Qt::Vertical);waitFit(120);
  const int tallHeight=timer.height();auto compact=dock->findChild<QPushButton*>("hudCompact");require(compact,"manual compact action");
  compact->click();waitFit(160);
  std::cout<<"Explicit compact tabbed height "<<tallHeight<<" -> "<<timer.height()<<" preferred "<<dock->property("hudPaintHeight").toInt()<<"\\n";
  require(timer.height()<tallHeight-70,"compact button redistributes actual docked height");
  require(main.grab().save(out+"/Tabbed_compact_action.png"),"native compact screenshot");
  const int dragResult=drag(80);require(dragResult>40,"splitter free after explicit compaction");
  const int manualHeight=timer.height();waitFit(240);require(timer.height()==manualHeight,"manual drag persists after compaction");

 }
 // First-open fit should actually reduce a tall native allocation and then leave manual geometry alone.
 {
  QMainWindow main;main.resize(1000,970);main.setDockNestingEnabled(true);main.setCentralWidget(new QWidget);
  QDockWidget timer("StreamTimer HUD",&main);timer.setObjectName("streamtimer.hud");auto root=createDockUIForTest();timer.setWidget(root);
  QDockWidget scenes("Scenes",&main);scenes.setObjectName("scenes.initial");scenes.setWidget(new QListWidget);
  main.addDockWidget(Qt::RightDockWidgetArea,&timer);main.addDockWidget(Qt::RightDockWidgetArea,&scenes);main.splitDockWidget(&timer,&scenes,Qt::Vertical);
  main.resizeDocks({&timer,&scenes},{760,100},Qt::Vertical);main.resizeDocks({&timer},{360},Qt::Horizontal);
  main.show();app.processEvents();const int initial=timer.height();waitFit(200);const int fitted=timer.height();
  std::cout<<"Initial native height "<<initial<<" -> "<<fitted<<" preferred "<<root->property("hudPaintHeight").toInt()<<"\n";
  require(fitted<initial-70,"first visible oversized native dock fitted");
  main.resizeDocks({&timer,&scenes},{760,100},Qt::Vertical);waitFit(200);
  const int manual=timer.height();waitFit(220);require(manual==timer.height()&&manual>fitted+70,"manual allocation remains after one-time initial fit");
  require(main.grab().save(out+"/Initial_native_manual_preserved.png"),"initial-fit manual allocation screenshot");
 }
 // Responsive width regression on the real factory inside actual OBS-like dock.
 {
  QMainWindow main;main.resize(1000,970);main.setDockNestingEnabled(true);main.setCentralWidget(new QWidget);
  QDockWidget timer("StreamTimer HUD",&main);timer.setObjectName("streamtimer.hud");auto root=createDockUIForTest();timer.setWidget(root);
  main.addDockWidget(Qt::RightDockWidgetArea,&timer);main.show();waitFit();
  auto sc=root->findChild<QScrollArea*>("hudScroll");auto pages=static_cast<HudPages*>(root->findChild<QWidget*>("hudPages"));
  auto verify=[&](int width,bool active,QString tag=QString()){
   main.resizeDocks({&timer},{width},Qt::Horizontal);waitFit(120);
   std::cout<<"responsive requested "<<width<<" actual "<<root->width()<<" active "<<active<<"\\n";
   require(std::abs(root->width()-width)<20,"actual requested narrow width");
   auto compact=root->findChild<QPushButton*>("hudCompact");auto slot=root->findChild<QComboBox*>("hudSlots");
   require(compact&&slot&&compact->parentWidget()==slot->parentWidget(),"persistent selector and fit share toolbar");
   auto bounds=[&](QWidget* child){return QRect(child->mapTo(root,QPoint()),child->size());};
   require(root->rect().contains(bounds(compact))&&root->rect().contains(bounds(slot))&&!bounds(compact).intersects(bounds(slot)),"toolbar buttons visible and nonoverlapping");
   require(bounds(compact).top()==bounds(slot).top()&&bounds(compact).bottom()==bounds(slot).bottom(),"exact toolbar top and bottom alignment");

   for(auto title:{"Таймер","Пресеты","Панель","Звук"}){
    for(auto b:root->findChildren<QPushButton*>())if(b->text()==title)b->click();waitFit();
    sc->verticalScrollBar()->setValue(0);app.processEvents();
    if(sc->horizontalScrollBar()->maximum()!=0)std::cerr<<"horizontal overflow "<<sc->horizontalScrollBar()->maximum()<<" viewport "<<sc->viewport()->width()<<" body "<<sc->widget()->width()<<" page "<<pages->currentIndex()<<"\\n";
    require(sc->horizontalScrollBar()->maximum()==0&&sc->horizontalScrollBar()->value()==0,"no horizontal clipping or scroll");
    auto bodyPos=sc->widget()->mapTo(sc->viewport(),QPoint(0,0));
    require(bodyPos.x()==0&&sc->widget()->width()<=sc->viewport()->width(),"body aligned to actual viewport, no left offset");
    for(auto child:sc->widget()->findChildren<QWidget*>()){
     if(!child->isVisibleTo(sc->widget())||child->isWindow()||qobject_cast<QAbstractItemView*>(child)||qobject_cast<QScrollBar*>(child))continue;
     auto pos=child->mapTo(sc->viewport(),QPoint(0,0));
     if(pos.x()<0||pos.x()+child->width()>sc->viewport()->width()+1){std::cerr<<"overflow child "<<child->objectName().toStdString()<<" "<<pos.x()<<"+"<<child->width()<<" viewport "<<sc->viewport()->width()<<"\\n";require(false,"visible child fits horizontally");}
     if(auto button=qobject_cast<QPushButton*>(child)){
      int needed=button->fontMetrics().horizontalAdvance(button->text())+14+(button->icon().isNull()?0:button->iconSize().width()+4);
      if(needed>button->width()+3)std::cerr<<"button text width "<<button->text().toStdString()<<" needed "<<needed<<" actual "<<button->width()<<"\\n";
      require(needed<=button->width()+3,"button label not clipped");
     }
    }
    auto base=out+QString("/Responsive_%1_%2_page%3").arg(width).arg(active?"active":"empty").arg(pages->currentIndex())+tag;
    require(root->grab().save(base+".png"),"narrow actual page screenshot");
    auto fitLocation=bounds(compact);sc->verticalScrollBar()->setValue(sc->verticalScrollBar()->maximum());app.processEvents();
    require(bounds(compact)==fitLocation&&root->rect().contains(bounds(compact)),"compact action stays fixed while scrolling");
    auto credit=root->findChild<QLabel*>("hudBrand");require(credit->mapTo(sc->viewport(),QPoint(0,credit->height())).y()<=sc->viewport()->height()+2,"narrow footer reachable");
    if(width==276)require(root->grab().save(base+"_bottom.png"),"narrow bottom screenshot");
   }
  };
  for(int width:{210,240,276,300,322,340,450})verify(width,false);
  auto selector=root->findChild<QComboBox*>("hudSlots");{QSignalBlocker stop(selector);selector->addItem("StreamTimer HUD");selector->setCurrentIndex(0);}
  root->findChild<QLabel*>("hudClock")->setText("<b style=\\\"font-size:25px\\\">99:59:59</b> &nbsp; Запущен до 23:59");
  for(auto b:root->findChildren<QPushButton*>())b->setEnabled(true);
  for(auto b:root->findChildren<QComboBox*>())b->setEnabled(true);
  for(auto b:root->findChildren<QSpinBox*>())b->setEnabled(true);
  root->findChild<QWidget*>("hudDuration")->setEnabled(true);
  root->findChild<QSpinBox*>("hudHours")->setValue(99);root->findChild<QSpinBox*>("hudMinutes")->setValue(59);root->findChild<QSpinBox*>("hudSeconds")->setValue(59);
  for(int width:{210,240,276,300,322,340,450})verify(width,true);
  main.resize(1000,700);waitFit(120);
  verify(276,true,"_short");verify(210,true,"_short");
  require(sc->verticalScrollBar()->maximum()>0,"short narrow viewport scrolls vertically");
  timer.setFloating(true);timer.show();waitFit();timer.move(100,100);
  auto compact=root->findChild<QPushButton*>("hudCompact");auto slot=root->findChild<QComboBox*>("hudSlots");
  for(int width:{210,276,450})for(int height:{150,200}){
   timer.resize(width,height);waitFit(120);require(timer.height()<=height+12,"short floating height available");
   QRect button(compact->mapTo(root,QPoint()),compact->size()),selector(slot->mapTo(root,QPoint()),slot->size());
   require(root->rect().contains(button)&&root->rect().contains(selector)&&!button.intersects(selector)&&button.top()==selector.top()&&button.bottom()==selector.bottom(),"fit button and selector are fully visible and aligned in short window");
   sc->verticalScrollBar()->setValue(sc->verticalScrollBar()->maximum());app.processEvents();
   require(button==QRect(compact->mapTo(root,QPoint()),compact->size()),"compact button remains stationary after scroll");
   require(root->grab().save(out+QString("/Toolbar_%1x%2.png").arg(width).arg(height)),"persistent toolbar short screenshot");
  }
  timer.resize(276,784);waitFit();int prior=timer.height();compact->click();waitFit(160);
  require(timer.height()!=prior||std::abs(timer.height()-root->property("hudPaintHeight").toInt())<24,"persistent top compact action works in floating window");

 }
 // Exact reported 403px physical width at 125%, four tabbed docks, Scenes below.
 {
  QMainWindow main;main.resize(1050,900);main.setDockNestingEnabled(true);main.setCentralWidget(new QWidget);
  QDockWidget timer("StreamTimer HUD",&main);timer.setObjectName("streamtimer.hud");auto root=createDockUIForTest();timer.setWidget(root);
  QDockWidget scenes("Scenes",&main);scenes.setObjectName("scenes.fit");scenes.setWidget(new QListWidget);
  QDockWidget clip("ClipDock",&main),stats("OBS Stability",&main),health("Stream Health",&main);
  clip.setObjectName("clip.fit");stats.setObjectName("stats.fit");health.setObjectName("health.fit");
  for(auto dock:{&clip,&stats,&health})dock->setWidget(new QLabel(dock->windowTitle()));
  main.addDockWidget(Qt::RightDockWidgetArea,&timer);main.addDockWidget(Qt::RightDockWidgetArea,&scenes);main.splitDockWidget(&timer,&scenes,Qt::Vertical);
  for(auto other:{&clip,&stats,&health}){main.addDockWidget(Qt::RightDockWidgetArea,other);main.tabifyDockWidget(&timer,other);}
  main.show();timer.raise();waitFit();main.resizeDocks({&timer},{322},Qt::Horizontal);waitFit();
  auto sc=root->findChild<QScrollArea*>("hudScroll");auto compact=root->findChild<QPushButton*>("hudCompact");auto slot=root->findChild<QComboBox*>("hudSlots");
  auto credit=root->findChild<QLabel*>("hudBrand");auto scheme=root->findChild<QComboBox*>("dockScheme");
  require(main.tabifiedDockWidgets(&timer).size()==3&&std::abs(root->width()-322)<15,"4 tab group at exact reported width");
  auto checkFit=[&](bool active){
   for(auto title:{"Таймер","Пресеты","Панель","Звук"}){
    for(auto button:root->findChildren<QPushButton*>())if(button->text()==title)button->click();waitFit();
    main.resizeDocks({&timer,&scenes},{420,400},Qt::Vertical);waitFit();
    compact->click();waitFit(200);sc->verticalScrollBar()->setValue(0);app.processEvents();
    const int bottom=credit->mapTo(sc->viewport(),QPoint(0,credit->height())).y();
    const int view=sc->viewport()->height();
    std::cout<<"Exact fit 322 active "<<active<<" page "<<title<<" footer "<<bottom<<" viewport "<<view<<" scroll "<<sc->verticalScrollBar()->maximum()<<" body "<<sc->widget()->height()<<" min "<<sc->widget()->minimumHeight()<<" hint "<<sc->widget()->minimumSizeHint().height()<<" layout "<<sc->widget()->layout()->minimumSize().height()<<"\\n";
    require(bottom<=view-8&&sc->verticalScrollBar()->maximum()==0,"exact fit makes branding fully visible without scrollbar");
    require(compact->geometry().top()==slot->geometry().top()&&compact->geometry().bottom()==slot->geometry().bottom(),"exact fit button aligns to selector");
    auto bodyPos=sc->widget()->mapTo(sc->viewport(),QPoint());
    require(bodyPos.x()==0&&sc->widget()->width()<=sc->viewport()->width()&&sc->horizontalScrollBar()->maximum()==0,"exact width actual viewport unclipped both edges");
    require(main.grab().save(out+QString("/ExactFit_322_%1_%2.png").arg(active?"active":"empty").arg(credit->parentWidget()->findChild<QWidget*>("hudPages")?static_cast<HudPages*>(root->findChild<QWidget*>("hudPages"))->currentIndex():0)),"exact fit screenshot");
   }
  };
  checkFit(false);
  {QSignalBlocker stop(slot);slot->addItem("StreamTimer HUD");slot->setCurrentIndex(0);}
  root->findChild<QLabel*>("hudClock")->setText("<b style=\\\"font-size:25px\\\">04:21</b> &nbsp; Запущен до 23:59");
  for(auto b:root->findChildren<QPushButton*>())b->setEnabled(true);
  for(auto b:root->findChildren<QComboBox*>())b->setEnabled(true);
  for(auto b:root->findChildren<QSpinBox*>())b->setEnabled(true);
  root->findChild<QWidget*>("hudDuration")->setEnabled(true);
  checkFit(true);
  // Deliberately alternate wide, exact and narrow widths with a visible vertical bar.
  for(int width:{450,322,305,276,210,322,450,322}){
   main.resizeDocks({&timer},{width},Qt::Horizontal);waitFit();
   for(auto b:root->findChildren<QPushButton*>())if(b->text()==QString::fromUtf8("Таймер"))b->click();waitFit();
   sc->horizontalScrollBar()->setValue(sc->horizontalScrollBar()->maximum());app.processEvents();
   const auto x=sc->widget()->mapTo(sc->viewport(),QPoint()).x();
   require(x==0&&sc->horizontalScrollBar()->maximum()==0,"wide/narrow transition retains left margin");
   for(auto child:sc->widget()->findChildren<QWidget*>())if(child->isVisibleTo(sc->widget())&&!child->isWindow()&&!qobject_cast<QAbstractItemView*>(child)&&!qobject_cast<QScrollBar*>(child)){
    auto pos=child->mapTo(sc->viewport(),QPoint());
    require(pos.x()>=0&&pos.x()+child->width()<=sc->viewport()->width()+1,"all child bounds fit after width transition");
   }
  }
  scheme->setCurrentIndex(5);waitFit();compact->click();waitFit(200);
  QPoint center=compact->rect().center();QEnterEvent enter(QPointF(center),QPointF(compact->mapTo(root,center)),QPointF(compact->mapToGlobal(center)));QApplication::sendEvent(compact,&enter);app.processEvents();
  require(root->grab().save(out+"/ExactFit_322_theme_hover.png"),"actual theme/hover fit screenshot");
  // Native divider must still work after bounded correction.
  const QRect before=scenes.geometry();QPoint pt(before.center().x(),before.top()-2);
  auto send=[&](QEvent::Type type,QPoint point,Qt::MouseButton btn,Qt::MouseButtons buttons){QMouseEvent ev(type,QPointF(point),QPointF(main.mapToGlobal(point)),btn,buttons,Qt::NoModifier);QApplication::sendEvent(&main,&ev);};
  send(QEvent::MouseMove,pt,Qt::NoButton,Qt::NoButton);send(QEvent::MouseButtonPress,pt,Qt::LeftButton,Qt::LeftButton);
  for(int j=1;j<=6;j++){send(QEvent::MouseMove,pt+QPoint(0,j*10),Qt::NoButton,Qt::LeftButton);app.processEvents();}send(QEvent::MouseButtonRelease,pt+QPoint(0,60),Qt::LeftButton,Qt::NoButton);waitFit(200);std::cout<<"Exact divider "<<before.top()<<" -> "<<scenes.geometry().top()<<" max "<<timer.maximumHeight()<<"\n";
  require(scenes.geometry().top()>before.top()+30,"native divider free after exact fit");
 }
 // Exact duration interactions with real Qt events independent of live OBS/timer.
 {
  QWidget fixture;auto row=new QHBoxLayout(&fixture);auto other=new QLineEdit;auto time=new HudTimeSpin;
  time->setRange(0,59);time->setSuffix(" сек");time->setValue(20);row->addWidget(other);row->addWidget(time);fixture.show();other->setFocus();app.processEvents();
  int commits=0;QObject::connect(time,&QSpinBox::editingFinished,&fixture,[&]{++commits;});
  auto wheel=[&](Qt::KeyboardModifiers mod,int change){
   QPointF p(20,12),g=time->mapToGlobal(p.toPoint());
   QWheelEvent ev(p,g,QPoint(),QPoint(0,change),Qt::NoButton,mod,Qt::NoScrollPhase,false);
   QApplication::sendEvent(time,&ev);
  };
  wheel(Qt::NoModifier,120);require(time->value()==20,"unfocused wheel doesn't alter duration");
  wheel(Qt::ControlModifier,120);require(time->value()==21,"Ctrl wheel exact second");
  QEventLoop wait;QTimer::singleShot(230,&wait,&QEventLoop::quit);wait.exec();require(commits==1,"wheel burst committed once");
  auto edit=time->findChild<QLineEdit*>();require(edit,"manual editor");
  QPointF p(12,10),g=edit->mapToGlobal(p.toPoint());
  QMouseEvent press(QEvent::MouseButtonPress,p,g,Qt::LeftButton,Qt::LeftButton,Qt::ShiftModifier);
  QApplication::sendEvent(edit,&press);
  QMouseEvent move(QEvent::MouseMove,p+QPointF(35,0),g+QPointF(35,0),Qt::NoButton,Qt::LeftButton,Qt::ShiftModifier);
  QApplication::sendEvent(edit,&move);require(time->value()==26,"five seconds Shift scrub");
  QMouseEvent release(QEvent::MouseButtonRelease,p+QPointF(35,0),g+QPointF(35,0),Qt::LeftButton,Qt::NoButton,Qt::ShiftModifier);
  QApplication::sendEvent(edit,&release);require(commits==2,"scrub commits once when released");
  edit->setText("45 сек");time->interpretText();require(time->value()==45,"exact manual entry");
  time->setValue(59);wheel(Qt::ControlModifier,120);require(time->value()==59,"seconds upper bound");
  time->setEnabled(false);wheel(Qt::ControlModifier,-120);require(time->value()==59,"disabled duration remains unchanged");
 }
 require(timerThemes.size()==12&&timerThemes[8]=="Aurora"&&timerThemes[10]=="Ember"&&timerThemes[11]=="Lunar","stable theme IDs");
 require(!valid({{"theme",12}})&&!valid({{"theme",-1}}),"invalid theme IDs rejected");
 for(int id=0;id<12;id++){
   require(valid({{"theme",id}}),"theme settings valid");
   Hud h{};h.cfg=defaults();h.cfg["theme"]=id;h.cfg["scale"]=100;h.timer.begin(0,0,0);h.timer.value=261;h.visible=true;h.shown=0;
   auto rendered=render(h,2.0);
   require(rendered.width()==440&&rendered.height()==164,"overlay dimensions");
   require(rendered.save(out+QString("/Timer_overlay_%1.png").arg(id)),"real overlay screenshot");
   h.cfg["custom"]=true;h.cfg["bg"]=double(0xff443322u);h.cfg["alpha"]=45;
   require(background(h.cfg)==QColor(0x22,0x33,0x44),"custom palette preserved by every theme");
   require(!render(h,2.1).isNull(),"custom opacity renders");
 }
 std::cout<<"PASS 6 dock themes, size two-way, 2 actual picker dialogs, Russian confirmation, hidden dock registration/restored layout, compact responsive all tabs, time wheel/scrub/manual, floating pin and theme scope, 12 actual timer renders and custom palette checks\n";
}

