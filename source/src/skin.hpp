#pragma once
#include <functional>
#include <algorithm>
#include <cmath>
#include <QtWidgets>

// Only the floating OBS dock may receive window opacity. Never touch the OBS main window.
// OBS applies a global item stylesheet to popup windows. Paint both layers together.
class HudRows final:public QStyledItemDelegate {
public:
 using QStyledItemDelegate::QStyledItemDelegate;
 QColor base,ink,active,onActive;
 bool removable=false;
 static QRect action(QRect r){return QRect(r.right()-78,r.top()+3,75,r.height()-6);}
 QSize sizeHint(const QStyleOptionViewItem&o,const QModelIndex&i)const override{
  auto s=QStyledItemDelegate::sizeHint(o,i);return QSize(s.width()+18,std::max(28,o.fontMetrics.height()+10));
 }
 void paint(QPainter*p,const QStyleOptionViewItem&o,const QModelIndex&i)const override{
  bool selected=o.state&(QStyle::State_Selected|QStyle::State_MouseOver);
  p->save();p->fillRect(o.rect,selected?active:base);p->setPen(selected?onActive:ink);
  p->setFont(o.font);auto r=o.rect.adjusted(9,0,-7,0);
  if(removable){
   auto a=action(o.rect);r.setRight(a.left()-5);
   p->save();p->setRenderHint(QPainter::Antialiasing);p->setPen(Qt::NoPen);
   p->setBrush(QColor("#84283e"));p->drawRoundedRect(a,5,5);
   p->setPen(Qt::white);auto f=o.font;f.setPixelSize(12);p->setFont(f);p->drawText(a,Qt::AlignCenter,"Удалить");p->restore();
  }
  p->drawText(r,Qt::AlignVCenter|Qt::AlignLeft,o.fontMetrics.elidedText(i.data().toString(),Qt::ElideRight,r.width()));
  p->restore();
 }
};
class HudCombo final:public QComboBox{
public:
 HudRows*rows=new HudRows(this);
 std::function<void(QString)> onDelete;
 QString pressed;
 int rootWidth()const{
  for(auto p=parentWidget();p;p=p->parentWidget())if(p->objectName()=="hudRoot")return p->width()-24;
  return width();
 }
 void showPopup()override{
  rows->removable=bool(onDelete);
  if(onDelete)view()->setMinimumWidth(std::max(width(),rootWidth()));
  QComboBox::showPopup();
  if(onDelete)view()->viewport()->installEventFilter(this);
 }
 bool eventFilter(QObject*obj,QEvent*e)override{
  if(onDelete&&(e->type()==QEvent::MouseButtonPress||e->type()==QEvent::MouseButtonRelease)&&obj==view()->viewport()){
   auto m=static_cast<QMouseEvent*>(e);
   if(m->button()==Qt::LeftButton){
    auto pt=m->position().toPoint();auto idx=view()->indexAt(pt);
    bool hit=idx.isValid()&&HudRows::action(view()->visualRect(idx)).contains(pt);
    if(e->type()==QEvent::MouseButtonPress){pressed=hit?idx.data().toString():QString();if(hit)return true;}
    else if(!pressed.isEmpty()){
     auto name=pressed;pressed.clear();
     if(hit&&name==idx.data().toString()){hidePopup();QTimer::singleShot(0,this,[this,name]{onDelete(name);});}
     return true;
    }
   }
  }
  return QComboBox::eventFilter(obj,e);
 }
 HudCombo(){setItemDelegate(rows);setProperty("hudCombo",true);}
 void paintEvent(QPaintEvent*e)override{
  QComboBox::paintEvent(e);
  QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
  p.setPen(QPen(rows->ink,1.8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
  p.translate(width()-14,height()/2);p.drawPolyline(QPolygonF{{-4,-2},{0,2},{4,-2}});
 }
};
class HudSpin:public QSpinBox {
public:
 HudSpin(){setProperty("hudSpin",true);}
protected:
 void paintEvent(QPaintEvent*e)override{
  QSpinBox::paintEvent(e);
  auto ink=property("hudSpinInk").value<QColor>();
  if(!ink.isValid())ink=palette().color(QPalette::ButtonText);
  if(!isEnabled())ink.setAlphaF(.55);
  QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
  p.setPen(QPen(ink,1.5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
  for(int d:{-1,1}){
   auto center=QPointF(width()-10,d<0?height()*.25:height()*.75);
   p.drawPolyline(QPolygonF{center+QPointF(-3,-d*1.6),center+QPointF(0,d*1.6),center+QPointF(3,-d*1.6)});
  }
 }
};
// The exact editor stays a QSpinBox. Wheel changes only with intent and
// Shift-drag scrubs the displayed value without stealing ordinary text selection.
class HudTimeSpin final:public HudSpin {
 QTimer wheelCommit;
 bool scrubbing=false;
 double startX=0;int startValue=0,wheelRemainder=0;
 void commit(){wheelCommit.stop();Q_EMIT editingFinished();}
protected:
 void wheelEvent(QWheelEvent*e)override{
  if(!isEnabled()||(!hasFocus()&&!lineEdit()->hasFocus()&&!(e->modifiers()&Qt::ControlModifier))){
   e->ignore();return;
  }
  int before=value(),delta=e->angleDelta().y();
  if(!delta)delta=e->pixelDelta().y()*4;
  wheelRemainder+=delta;int steps=wheelRemainder/120;wheelRemainder%=120;
  if(steps)stepBy(steps);
  if(value()!=before)wheelCommit.start(180);
  e->accept();
 }
 void focusOutEvent(QFocusEvent*e)override{cancelPendingInteraction();QSpinBox::focusOutEvent(e);}
 bool eventFilter(QObject*watched,QEvent*e)override{
  if(watched==lineEdit()&&isEnabled()){
   if(e->type()==QEvent::MouseButtonPress){
    auto m=static_cast<QMouseEvent*>(e);
    if(m->button()==Qt::LeftButton&&(m->modifiers()&Qt::ShiftModifier)){
     wheelCommit.stop();scrubbing=true;startValue=value();startX=m->globalPosition().x();
     lineEdit()->setCursor(Qt::SizeHorCursor);e->accept();return true;
    }
   }else if(e->type()==QEvent::MouseMove&&scrubbing){
    auto m=static_cast<QMouseEvent*>(e);int step=qRound((m->globalPosition().x()-startX)/7.);
    setValue(std::clamp(startValue+step,minimum(),maximum()));e->accept();return true;
   }else if(e->type()==QEvent::MouseButtonRelease&&scrubbing){
    scrubbing=false;lineEdit()->unsetCursor();commit();e->accept();return true;
   }
  }
  return HudSpin::eventFilter(watched,e);
 }
public:
 HudTimeSpin(){
  wheelCommit.setSingleShot(true);connect(&wheelCommit,&QTimer::timeout,this,[this]{if(isEnabled())commit();});
  lineEdit()->installEventFilter(this);
  setToolTip("Число и стрелки · колесо в выбранном поле (Ctrl + колесо без фокуса) · Shift + перетаскивание по числу");
  setAccessibleDescription(toolTip());
 }
 void cancelPendingInteraction(){wheelCommit.stop();wheelRemainder=0;if(scrubbing){scrubbing=false;lineEdit()->unsetCursor();}}
};
struct DockPalette {
 const char* base;const char* top;const char* surface;const char* hover;const char* border;
 const char* text;const char* muted;const char* accent;const char* clock1;const char* clock2;
};
inline const DockPalette& dockPalette(int n){
 static const DockPalette p[]={
 {"#111922","#172434","#203043","#2c435a","#3a5369","#eaf4ff","#99b3ca","#62e7d2","#233e53","#142536"},
 {"#102723","#153831","#1c4139","#2d5548","#416f5f","#effdf4","#a7d2bd","#8ce3a5","#275a4d","#183c35"},
 {"#281b31","#35233f","#49334e","#644660","#765a76","#fff1f8","#d2b2cb","#f3abd6","#563951","#37253f"},
 {"#e6edf5","#f5f9fd","#ffffff","#e9f2ff","#a9bdd1","#162d47","#52677d","#1d6fbb","#d8eaff","#f8fbff"},
 {"#111014","#1e1b21","#2a252b","#3b343c","#524b54","#faf2f0","#c1b2b1","#f1bd76","#3e3132","#221e22"},
 {"#101225","#25223d","#26243d","#40335b","#665485","#f6f1ff","#bdb0d8","#8cefe1","#572958","#27254a"}
 };
 return p[std::clamp(n,0,5)];
}
class DockSurface final:public QWidget{
protected:
 void paintEvent(QPaintEvent*)override{
  QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
  const int preferred=property("hudPaintHeight").toInt();
  const int h=preferred>0?std::min(height(),preferred):height();
  const QRect area(0,0,width(),h);
  if(h<height()){
   QColor spare=parentWidget()?parentWidget()->palette().color(QPalette::Window):QColor("#1a1d22");
   p.fillRect(QRect(0,h,width(),height()-h),spare);
  }
  p.setClipRect(area);
  QLinearGradient g(0,0,width(),h);auto base=property("hudSurface").value<QColor>();
  auto top=property("hudTop").value<QColor>();if(!top.isValid())top=base;
  const int scheme=property("hudScheme").toInt();
  g.setColorAt(0,top);g.setColorAt(.55,base.lighter(112));g.setColorAt(1,base);p.fillRect(area,g);
  QColor a(dockPalette(scheme).accent);a.setAlpha(qRound(top.alpha()*.13));
  QColor b=a;b.setAlpha(qRound(top.alpha()*.045));
  QRadialGradient glow(QPointF(width()*.9,h*.22),width()*.9);
  glow.setColorAt(0,a);glow.setColorAt(1,b);p.fillRect(area,glow);
  p.setPen(QPen(a,1));p.setBrush(Qt::NoBrush);
  if(scheme==1||scheme==2){ // lagoon ripples / plum petals
   for(int i=1;i<=5;i++)p.drawEllipse(QPointF(width()*.96,h*.82),i*width()*.16,i*width()*.10);
  }else if(scheme==3){ // frosted daylight
   for(int i=0;i<5;i++)p.drawLine(QPointF(width()*.58+i*18,0),QPointF(width(),width()*.42-i*10));
  }else if(scheme==4){ // graphite-gold engraving
   for(int i=0;i<6;i++)p.drawLine(QPointF(0,h-i*15),QPointF(width()*.6,h-i*15-width()*.22));
  }else if(scheme==5){ // soft violet / magenta / teal ambient light, no direct decorative stripes
   const double radius=std::max(1.,std::max(width(),h)*.58);
   QRadialGradient plum(QPointF(width()*.10,h*.29),radius);
   plum.setColorAt(0,QColor(190,85,195,qRound(top.alpha()*.25)));plum.setColorAt(1,Qt::transparent);
   p.fillRect(area,plum);
   QRadialGradient teal(QPointF(width()*.96,h*.88),radius);
   teal.setColorAt(0,QColor(64,191,191,qRound(top.alpha()*.19)));teal.setColorAt(1,Qt::transparent);
   p.fillRect(area,teal);
  }else{for(int i=0;i<30;i++)p.drawEllipse(QPointF(width()-24-(i%6)*12,h-24-(i/6)*12),.9,.9);}
 }
};
inline QString modalStyle(int scheme){
 const auto&t=dockPalette(scheme);
 return QString(R"(
 QDialog#hudModal,QDialog#hudColorPicker {background:%1;color:%2;}
 QDialog#hudModal QLabel,QDialog#hudColorPicker QLabel {color:%2;background:transparent;font-size:13px;}
 QDialog#hudModal QPushButton,QDialog#hudColorPicker QPushButton,QDialog#hudColorPicker QSpinBox,QDialog#hudColorPicker QLineEdit {
 color:%2;background:%3;border:1px solid %4;border-radius:8px;min-height:26px;padding:4px 8px;
 }
 QDialog#hudModal QPushButton:hover,QDialog#hudColorPicker QPushButton:hover {border-color:%5;}
 QDialog#hudModal QPushButton#modalPrimary,QDialog#hudColorPicker QPushButton#modalPrimary {background:%5;color:%6;font-weight:600;}
 QDialog#hudColorPicker QFrame#colorPreview {border:1px solid %4;border-radius:10px;}
 QDialog#hudColorPicker QSlider::groove:horizontal {height:5px;border-radius:2px;background:%4;}
 QDialog#hudColorPicker QSlider::handle:horizontal {background:%5;border-radius:7px;width:14px;margin:-5px 0;}
 )").arg(t.base,t.text,t.surface,t.border,t.accent,scheme==3?"#ffffff":"#101820");
}
inline bool hudConfirm(QWidget*parent,QString title,QString message,QString yes="Да"){
 auto d=QDialog(parent);d.setObjectName("hudModal");d.setWindowTitle(title);d.setStyleSheet(modalStyle(parent?parent->property("hudScheme").toInt():0));
 auto v=new QVBoxLayout(&d);v->setContentsMargins(18,18,18,16);v->setSpacing(14);
 auto label=new QLabel(message);label->setTextFormat(Qt::PlainText);label->setWordWrap(true);label->setMinimumWidth(294);
 label->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Minimum);v->addWidget(label);
 auto buttons=new QHBoxLayout;buttons->addStretch();
 auto no=new QPushButton("Отмена");no->setObjectName("modalCancel");no->setDefault(true);no->setAutoDefault(true);
 auto ok=new QPushButton(yes);ok->setObjectName("modalPrimary");ok->setAutoDefault(false);
 buttons->addWidget(no);buttons->addWidget(ok);v->addLayout(buttons);
 QObject::connect(no,&QPushButton::clicked,&d,&QDialog::reject);QObject::connect(ok,&QPushButton::clicked,&d,&QDialog::accept);
 d.resize(390,d.sizeHint().height());d.adjustSize();d.setMinimumWidth(340);no->setFocus();
 return d.exec()==QDialog::Accepted;
}
class HudColorPicker final:public QDialog{
 QColor chosen;QLineEdit* hex;QFrame* preview;QList<QSlider*> sliders;QList<QSpinBox*> values;QPushButton* ok;
 void sync(QColor c){
  if(!c.isValid())return;
  chosen=c;QSignalBlocker lock(hex);hex->setText(c.name().toUpper());preview->setStyleSheet(QString("QFrame#colorPreview{background:%1;border-radius:10px;border:1px solid #53697c;}").arg(c.name()));
  int rgb[]={c.red(),c.green(),c.blue()};
  for(int i=0;i<3;i++){QSignalBlocker a(sliders[i]),b(values[i]);sliders[i]->setValue(rgb[i]);values[i]->setValue(rgb[i]);}
  ok->setEnabled(true);
 }
public:
 HudColorPicker(QColor initial,QWidget*parent,QString title):QDialog(parent){
  setObjectName("hudColorPicker");setWindowTitle(title);setStyleSheet(modalStyle(parent?parent->property("hudScheme").toInt():0));
  auto v=new QVBoxLayout(this);v->setContentsMargins(17,17,17,15);v->setSpacing(10);
  auto label=new QLabel("Готовая палитра");v->addWidget(label);
  auto swatches=new QGridLayout;swatches->setSpacing(5);
  const QStringList palette{"#F5F7FF","#C8D3E5","#778AA3","#172738","#0D141D","#FFD17A","#FA816C","#F05472","#D68FF0","#785BEF","#5A86FB","#51ACC9","#4DE7DF","#66C69B","#B6E780","#8E6C57","#F6AED7","#C8347D","#58466E","#263764","#103D43","#38644E","#885A17","#D9BD8D"};
  for(int i=0;i<palette.size();i++){
    auto b=new QPushButton;const QColor c(palette[i]);b->setToolTip(c.name());b->setAccessibleName(c.name());b->setFixedSize(38,28);
    b->setStyleSheet(QString("QPushButton{background:%1;border:1px solid #8090a3;border-radius:6px;min-height:0;padding:0;}QPushButton:hover{border:2px solid #FFFFFF;}").arg(c.name()));
    QObject::connect(b,&QPushButton::clicked,this,[this,c]{sync(c);});swatches->addWidget(b,i/6,i%6);
  }
  v->addLayout(swatches);
  auto row=new QHBoxLayout;row->addWidget(new QLabel("HEX / HTML"));hex=new QLineEdit;hex->setObjectName("pickerHex");hex->setMaxLength(7);row->addWidget(hex,1);preview=new QFrame;preview->setObjectName("colorPreview");preview->setFixedSize(76,38);row->addWidget(preview);v->addLayout(row);
  auto channels=new QGridLayout;channels->setSpacing(7);
  for(int i=0;i<3;i++){
   channels->addWidget(new QLabel(QStringList{"Красный","Зелёный","Синий"}[i]),i,0);
   auto slider=new QSlider(Qt::Horizontal);slider->setRange(0,255);sliders<<slider;channels->addWidget(slider,i,1);
   auto spin=new QSpinBox;spin->setRange(0,255);spin->setFixedWidth(66);values<<spin;channels->addWidget(spin,i,2);
  }
  v->addLayout(channels);auto rowButtons=new QHBoxLayout;rowButtons->addStretch();auto cancel=new QPushButton("Отмена");cancel->setObjectName("modalCancel");cancel->setDefault(true);ok=new QPushButton("ОК");ok->setObjectName("modalPrimary");ok->setAutoDefault(false);rowButtons->addWidget(cancel);rowButtons->addWidget(ok);v->addLayout(rowButtons);
  for(int i=0;i<3;i++){
   connect(sliders[i],&QSlider::valueChanged,this,[this,i](int n){int rgb[]={chosen.red(),chosen.green(),chosen.blue()};rgb[i]=n;sync(QColor(rgb[0],rgb[1],rgb[2]));});
   connect(values[i],qOverload<int>(&QSpinBox::valueChanged),this,[this,i](int n){int rgb[]={chosen.red(),chosen.green(),chosen.blue()};rgb[i]=n;sync(QColor(rgb[0],rgb[1],rgb[2]));});
  }
  connect(hex,&QLineEdit::textEdited,this,[this](QString text){QColor c(text);if(text.size()==7&&text.startsWith('#')&&c.isValid())sync(c);else ok->setEnabled(false);});
  connect(ok,&QPushButton::clicked,this,&QDialog::accept);connect(cancel,&QPushButton::clicked,this,&QDialog::reject);
  sync(initial.isValid()?initial:QColor("#62e7d2"));
  setMinimumWidth(370);adjustSize();setFixedSize(sizeHint());cancel->setFocus();
 }
 QColor value()const{return chosen;}
};
inline QColor chooseHudColor(QColor initial,QWidget*parent,QString title){
 HudColorPicker dialog(initial,parent,title);return dialog.exec()==QDialog::Accepted?dialog.value():QColor{};
}
class HudPages final:public QWidget{
 QVBoxLayout* box;
 QList<QWidget*> tabs;
 int selected=-1;
public:
 std::function<void(int)> changed;
 explicit HudPages(QWidget*parent=nullptr):QWidget(parent){
  setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Maximum);
  box=new QVBoxLayout(this);box->setContentsMargins(0,0,0,0);box->setSpacing(0);
 }
 int addWidget(QWidget*p){
  const int index=tabs.size();tabs<<p;box->addWidget(p);
  if(selected<0){selected=index;p->show();}else p->hide();
  return index;
 }
 QWidget* currentWidget()const{return selected>=0&&selected<tabs.size()?tabs[selected]:nullptr;}
 int currentIndex()const{return selected;}
 void setCurrentIndex(int n){
  if(n<0||n>=tabs.size()||n==selected)return;
  if(auto p=currentWidget())p->hide();
  selected=n;tabs[n]->show();box->invalidate();updateGeometry();
  if(changed)changed(n);
 }
 QSize sizeHint()const override{
  auto p=currentWidget();if(!p)return QSize(0,0);
  return p->sizeHint().expandedTo(p->minimumSizeHint());
 }
 QSize minimumSizeHint()const override{
  auto p=currentWidget();return p?p->minimumSizeHint():QSize(0,0);
 }
};
class HudScroll final:public QScrollArea{
public:
 explicit HudScroll(QWidget*parent):QScrollArea(parent){
  setFrameShape(QFrame::NoFrame);setWidgetResizable(true);setAlignment(Qt::AlignLeft|Qt::AlignTop);
  setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
  setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
  setObjectName("hudScroll");
  viewport()->setAutoFillBackground(false);
 }
 QSize sizeHint()const override{
  return widget()?widget()->sizeHint().expandedTo(QSize(330,260)):QSize(330,260);
 }
 QSize minimumSizeHint()const override{return QSize(180,80);}
};
class DockSkin final:public QObject {
 QWidget *root;
#ifdef STREAMTIMER_TEST_DOCK
 QSettings prefs{QSettings::IniFormat,QSettings::UserScope,"StreamTimerHUD-QA","DockStyle"};
#else
 QSettings prefs{"StreamTimerHUD","DockStyleV123"};
#endif
 QComboBox *scheme,*mode;
 QPushButton *accent,*pin;
 QSlider *level;
 QLabel *percent,*hint;
 QColor color;
 QPointer<QDockWidget> host;
 QPointer<HudScroll> scrollView;
 QPointer<QWidget> contentBody;
 QPointer<QWidget> contentEnd;
 QPointer<QWidget> toolbar;
 QPointer<QPushButton> compactButton;
 QPointer<QComboBox> slotSelector;
 int fitEpoch=0;
 QTimer fitTimer;
 bool fitGrowing=false,fitBusy=false,applyingPin=false,initialDockFit=false,explicitDockFit=false;
 bool hovering=false;
 struct GridCell{QLayoutItem* item;int row,col,rows,cols;};
 struct GridState{QGridLayout* layout;QList<GridCell> cells;bool outer;};
 QList<GridState> responsiveGrids;
 QGridLayout* navGrid=nullptr;
 QList<QPushButton*> navButtons;
 QGridLayout *timeGrid=nullptr,*sizeGrid=nullptr,*opacityGrid=nullptr;
 QLabel* timeLabel=nullptr; QList<QSpinBox*> timeParts;
 QLabel* sizeLabel=nullptr,*opacityLabel=nullptr;
 QSlider* digitsSlider=nullptr;
 int compactMode=-1;
 void rememberGrid(QGridLayout*g,bool outer=false){
  GridState state{g,{},outer};
  for(int i=0;i<g->count();i++){int row,col,rows,cols;g->getItemPosition(i,&row,&col,&rows,&cols);state.cells.append({g->itemAt(i),row,col,rows,cols});}
  std::sort(state.cells.begin(),state.cells.end(),[](auto a,auto b){return a.row<b.row||(a.row==b.row&&a.col<b.col);});
  responsiveGrids.append(state);
 }
 void clearGrid(QGridLayout*g){while(g->count())g->takeAt(0);for(int i=0;i<g->rowCount();i++)g->setRowStretch(i,0);for(int i=0;i<g->columnCount();i++)g->setColumnStretch(i,0);}
 void layoutResponsive(){
  if(!scrollView||!contentBody)return;
  // Measure the actual root, not the potentially oversized scroll body.
  // Reserve the possible vertical scrollbar before deciding columns; also
  // honor the actual viewport when OBS applies a different scroll-bar style.
  const int reserve=std::max(8,scrollView->verticalScrollBar()->sizeHint().width());
  const int viewport=scrollView->viewport()->width();
  const int width=std::min(root->width()-reserve,viewport>0?viewport:root->width()-reserve);
  const int mode=width<265?2:(width<300?1:(width<320?3:0));
  if(compactMode==mode)return;compactMode=mode;
  scrollView->horizontalScrollBar()->setValue(0);
  // Middle width keeps pairs where there is room, instead of making the
  // whole panel much taller. Shortened captions retain their full tooltip.
  for(auto button:root->findChildren<QPushButton*>()){
   auto full=button->property("hudWideText").toString();
   if(full.isEmpty()){
    if(button->text()=="Показать в сцене"||button->text()=="Пауза / Продолжить"){full=button->text();button->setProperty("hudWideText",full);button->setToolTip(full);}
   }
   if(!full.isEmpty())button->setText(mode==3?(full=="Показать в сцене"?"В сцену":"Пауза / Пуск"):full);
  }
  const bool stack=mode==1||mode==2;
  for(auto &state:responsiveGrids){
   auto g=state.layout;clearGrid(g);int row=0;
   for(auto cell:state.cells){
    if(stack)g->addItem(cell.item,row++,0,1,1);
    else g->addItem(cell.item,cell.row,cell.col,cell.rows,cell.cols);
   }
   g->setColumnStretch(0,1);if(!stack)g->setColumnStretch(1,1);
   if(state.outer)g->setRowStretch(stack?row:9,1);
   g->invalidate();
  }
  if(navGrid){while(navGrid->count())delete navGrid->takeAt(0);for(int i=0;i<navButtons.size();i++)navGrid->addWidget(navButtons[i],mode?i/2:0,mode?i%2:i);for(int i=0;i<4;i++)navGrid->setColumnStretch(i,i<(mode?2:4)?1:0);}
  if(timeGrid&&timeLabel&&timeParts.size()==3){
   while(timeGrid->count())delete timeGrid->takeAt(0);
   if(!mode){timeGrid->addWidget(timeLabel,0,0);for(int i=0;i<3;i++)timeGrid->addWidget(timeParts[i],0,i+1);for(int i=0;i<4;i++)timeGrid->setColumnStretch(i,i?1:0);}
   else if(mode==1||mode==3){timeGrid->addWidget(timeLabel,0,0,1,3);for(int i=0;i<3;i++)timeGrid->addWidget(timeParts[i],1,i);for(int i=0;i<4;i++)timeGrid->setColumnStretch(i,i<3?1:0);}
   else{timeGrid->addWidget(timeLabel,0,0);for(int i=0;i<3;i++)timeGrid->addWidget(timeParts[i],i+1,0);for(int i=0;i<4;i++)timeGrid->setColumnStretch(i,i==0?1:0);}
  }
  if(sizeGrid&&sizeLabel&&digitsSlider){while(sizeGrid->count())delete sizeGrid->takeAt(0);sizeGrid->addWidget(sizeLabel,0,0);sizeGrid->addWidget(digitsSlider,mode==2?1:0,mode==2?0:1);sizeGrid->setColumnStretch(0,mode==2?1:0);sizeGrid->setColumnStretch(1,mode==2?0:1);}
  if(opacityGrid&&opacityLabel){while(opacityGrid->count())delete opacityGrid->takeAt(0);opacityGrid->addWidget(opacityLabel,0,0,1,mode?2:1);opacityGrid->addWidget(level,mode?1:0,mode?0:1);opacityGrid->addWidget(percent,mode?1:0,mode?1:2);for(int i=0;i<3;i++)opacityGrid->setColumnStretch(i,i==(mode?0:1)?1:0);}
  if(auto brand=root->findChild<QLabel*>("hudBrand"))brand->setText(mode==2?"STREAMTIMER HUD · SHADNI":"STREAMTIMER HUD   ·   by SHADNI");
  contentBody->layout()->invalidate();contentBody->updateGeometry();scrollView->updateGeometry();
 }

 void alignToolbar(){
  if(!compactButton||!slotSelector)return;
  slotSelector->ensurePolished();compactButton->ensurePolished();
  const int h=std::max({32,slotSelector->sizeHint().height(),compactButton->sizeHint().height()});
  if(slotSelector->height()!=h||slotSelector->minimumHeight()!=h)slotSelector->setFixedHeight(h);
  if(compactButton->height()!=h||compactButton->minimumHeight()!=h)compactButton->setFixedHeight(h);
 }
 int preferredHeight(){
  auto l=contentBody->layout();l->activate();if(root->layout())root->layout()->activate();
  int preferred=std::max({contentBody->sizeHint().height(),contentBody->minimumSizeHint().height(),contentEnd->mapTo(contentBody,QPoint(0,contentEnd->height())).y()+l->contentsMargins().bottom()});
  if(l->hasHeightForWidth()){
   const int hfw=l->heightForWidth(scrollView->viewport()->width());
   if(hfw>0)preferred=std::max(preferred,hfw);
  }
  const int scrollRange=scrollView->verticalScrollBar()->maximum();
  if(scrollRange>0)preferred=std::max(preferred,scrollView->viewport()->height()+scrollRange);
  return std::max(140,preferred+(toolbar?toolbar->height():0));
 }
 bool nativeFit(int target){
  if(!host||ownFloating()||host->widget()!=root||host->objectName()!="streamtimer.hud"||!host->isVisible()||root->visibleRegion().isEmpty())return false;
  auto main=qobject_cast<QMainWindow*>(host->parentWidget());if(!main)return false;
  int otherHeight=0;QList<QRect> seen;const QRect own=host->geometry();
  for(auto other:main->findChildren<QDockWidget*>(QString(),Qt::FindDirectChildrenOnly)){
   if(other==host||other->isFloating()||other->visibleRegion().isEmpty()||main->dockWidgetArea(other)!=main->dockWidgetArea(host))continue;
   const QRect r=other->geometry();
   const int overlap=std::min(own.right(),r.right())-std::max(own.left(),r.left())+1;
   if(overlap<std::min(own.width(),r.width())/2||r.intersects(own)||seen.contains(r))continue;
   seen<<r;otherHeight+=r.height();
  }
  if(otherHeight<=0)return false;
  const int total=host->height()+otherHeight;
  const int weight=std::clamp(qRound(double(target)*otherHeight/std::max(1,total-target)),1,16384);
  main->resizeDocks({host},{weight},Qt::Vertical);
  if(main->layout())main->layout()->activate();
  return true;
 }
 void correctNativeFit(int epoch,QRect allocation,int remaining=2){
  // The second pass is one-shot. If the user moved a splitter or changed
  // the window/tab since the first pass, the captured allocation is stale.
  if(remaining<=0||epoch!=fitEpoch||!host||ownFloating()||host->geometry()!=allocation||!root->isVisible()||root->visibleRegion().isEmpty())return;
  layoutResponsive();
  const int preferred=preferredHeight();
  const int bottom=contentEnd->mapTo(scrollView->viewport(),QPoint(0,contentEnd->height())).y();
  const int range=scrollView->verticalScrollBar()->maximum();
  const int missing=std::max({0,preferred+8-root->height(),bottom+8-scrollView->viewport()->height(),range>0?range+8:0});
  if(missing>0&&nativeFit(host->height()+missing+6)&&remaining>1){
   const QRect next=host->geometry();
   QTimer::singleShot(45,this,[this,epoch,next,remaining]{correctNativeFit(epoch,next,remaining-1);});
  }
 }
 void requestFit(bool grow=false){
  if(fitBusy)return;
  fitGrowing|=grow&&!applyingPin;
  if(!fitTimer.isActive())fitTimer.start(30);
 }
 void fitDock(){
  const bool grow=fitGrowing;fitGrowing=false;
  if(fitBusy||!contentBody||!contentEnd||!scrollView)return;
  if(!root->isVisible())return;
  fitBusy=true;
  layoutResponsive();
  alignToolbar();
  const int preferred=preferredHeight();
  if(root->property("hudPaintHeight").toInt()!=preferred){
   root->setProperty("hudPaintHeight",preferred);root->update();
  }
  // Initial compaction or explicit fit; no automatic size changes during
  // ordinary window resizing. The requested allocation includes breathing
  // room and a single measured correction for the tab group's chrome.
  if(host&&host->widget()==root&&host->objectName()=="streamtimer.hud"&&host->isVisible()&&!ownFloating()&&!root->visibleRegion().isEmpty()){
   if(!initialDockFit||explicitDockFit){
    const bool explicitFit=explicitDockFit;initialDockFit=true;explicitDockFit=false;
    const int chrome=std::clamp(host->height()-root->height(),0,80);
    const int target=preferred+chrome+10;
    if(explicitFit||host->height()>target+24){
     scrollView->verticalScrollBar()->setValue(0);
     if(nativeFit(target)){
      const int epoch=++fitEpoch;const QRect allocation=host->geometry();
      QTimer::singleShot(45,this,[this,epoch,allocation]{correctNativeFit(epoch,allocation);});
     }
    }
   }
  }
  // The host belongs to OBS. A docked/tabified dock must not impose its
  // content height on the shared Qt splitter. The surface only paints content.
  if(grow&&ownFloating()&&host->widget()==root&&host->isVisible()){
   explicitDockFit=false;
   int chrome=std::clamp(host->sizeHint().height()-root->sizeHint().height(),0,80);
   int maxContent=preferred+8;
   if(host->screen()){
    const QRect screen=host->screen()->availableGeometry(),frame=host->frameGeometry();
    int frameExtra=std::max(0,frame.height()-host->height());
    int available=screen.height()-frameExtra-8;
    if(screen.contains(frame.topLeft()))available=std::min(available,screen.bottom()-frame.top()+1-frameExtra);
    maxContent=std::min(preferred,std::max(140,available-chrome));
   }
   const int target=maxContent+chrome;
   const QPoint saved=host->pos();const int savedWidth=host->width();
   if(std::abs(host->height()-target)>2)host->resize(savedWidth,target);
   if(host->pos()!=saved)host->move(saved);
  }
  fitBusy=false;
 }
 bool ownFloating()const{return host&&host->isFloating()&&host->isWindow()&&host==root->window()&&host->objectName()=="streamtimer.hud";}
 void applyPin(){
  const bool floating=ownFloating();
  pin->setEnabled(floating);
  pin->setText(floating?(pin->isChecked()?"Поверх окон · вкл":"Поверх окон · выкл"):"Поверх окон");pin->setToolTip("Доступно в плавающем окне");
  if(!floating)return;
  const bool current=host->windowFlags().testFlag(Qt::WindowStaysOnTopHint);
  const bool desired=pin->isChecked();
  if(current==desired)return;
  const QRect old=host->geometry();const bool shown=host->isVisible();
  const bool oldNoFocus=host->testAttribute(Qt::WA_ShowWithoutActivating);
  applyingPin=true;
  host->setAttribute(Qt::WA_ShowWithoutActivating,true);
  host->setWindowFlag(Qt::WindowStaysOnTopHint,desired);host->setGeometry(old);
  if(shown)host->show();
  host->setAttribute(Qt::WA_ShowWithoutActivating,oldNoFocus);applyingPin=false;
  requestFit(false);
 }
 void opacity(){
  bool floating=host&&host->isFloating()&&host->isWindow()&&host==root->window();
  int m=mode->currentIndex();
  int amount=m==0?100:level->value();
  if(m==2&&hovering)amount=100;
  if(floating)host->setWindowOpacity(amount/100.);
  level->setEnabled(m!=0);
  percent->setText(QString::number(m?level->value():100)+"%");
  hint->setText(floating?"Прозрачность плавающего окна":"В закреплённом режиме меняется только фон панели");
  const auto& theme=dockPalette(scheme->currentIndex());
  QColor base(theme.base),top(theme.top);
  base.setAlphaF(floating?1.:amount/100.);top.setAlphaF(base.alphaF());
  auto pal=root->palette();pal.setColor(QPalette::Window,base);root->setPalette(pal);
  root->setProperty("hudSurface",base);root->setProperty("hudTop",top);root->setProperty("hudScheme",scheme->currentIndex());root->setAutoFillBackground(false);root->update();
 }
 void restyle(){
  const auto&t=dockPalette(scheme->currentIndex());const bool light=scheme->currentIndex()==3;
  const QString fg=t.text,surface=t.surface,line=t.border,hover=t.hover,muted=t.muted;
  auto linear=[](double v){return v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4);};
  double lum=.2126*linear(color.redF())+.7152*linear(color.greenF())+.0722*linear(color.blueF());
  const QString ink=lum>.179?"#000000":"#ffffff";
  for(auto box:root->findChildren<QComboBox*>()){
   if(!box->property("hudCombo").toBool())continue;
   auto r=static_cast<HudCombo*>(box)->rows;
   r->base=QColor(surface);r->ink=QColor(fg);r->active=color;r->onActive=QColor(ink);
   box->view()->viewport()->update();
  }
  for(auto spin:root->findChildren<QSpinBox*>()){spin->setProperty("hudSpinInk",QColor(light?"#ffffff":t.text));spin->update();}
  QString css=QString(R"(
   QWidget#hudRoot QLabel {color:%1;background:transparent;}
   QScrollArea#hudScroll, QWidget#hudScrollBody, QScrollArea#hudScroll > QWidget > QWidget {background:transparent;border:0;}
   QScrollArea#hudScroll QScrollBar:vertical {background:transparent;width:8px;margin:0;}
   QScrollArea#hudScroll QScrollBar::handle:vertical {background:%3;border-radius:4px;min-height:24px;}
   QScrollArea#hudScroll QScrollBar::add-line:vertical,QScrollArea#hudScroll QScrollBar::sub-line:vertical {height:0;}
   QScrollArea#hudScroll QScrollBar::add-page:vertical,QScrollArea#hudScroll QScrollBar::sub-page:vertical {background:transparent;}
   QScrollArea#hudScroll QScrollBar:horizontal {background:transparent;height:8px;margin:0;}
   QScrollArea#hudScroll QScrollBar::handle:horizontal {background:%3;border-radius:4px;min-width:24px;}
   QScrollArea#hudScroll QScrollBar::add-line:horizontal,QScrollArea#hudScroll QScrollBar::sub-line:horizontal {width:0;}
   QWidget#hudRoot QPushButton, QWidget#hudRoot QComboBox, QWidget#hudRoot QSpinBox {
    color:%1;background-color:%2;border:1px solid %3;border-radius:10px;min-height:26px;padding:2px 6px;
   }
   QWidget#hudRoot QSpinBox {min-height:27px;padding:2px 6px;margin:0px;}
   QWidget#hudRoot QSpinBox QLineEdit {min-height:0px;padding:0px;margin:0px;border:none;background:transparent;color:%1;}
   QWidget#hudRoot QSpinBox::up-button, QWidget#hudRoot QSpinBox::down-button {width:20px;subcontrol-origin:padding;}
   QWidget#hudRoot QSpinBox::up-button {subcontrol-position:top right;border-top-right-radius:9px;}
   QWidget#hudRoot QSpinBox::down-button {subcontrol-position:bottom right;border-bottom-right-radius:9px;}
   QWidget#hudRoot QSpinBox::up-arrow, QWidget#hudRoot QSpinBox::down-arrow {image:none;width:0;height:0;}
   QWidget#hudRoot QComboBox {padding-right:26px;}
   QWidget#hudRoot QComboBox::drop-down {width:22px;border:none;background:transparent;}
   QWidget#hudRoot QComboBox::down-arrow {image:none;width:0;height:0;}
   QWidget#hudRoot QPushButton:hover, QWidget#hudRoot QComboBox:hover, QWidget#hudRoot QSpinBox:focus {
    border-color:%4;background:%6;
   }
   QWidget#hudRoot QPushButton:pressed {background-color:%3;}
   QWidget#hudRoot QPushButton#hudCompact {margin:0;padding:0;}
   QWidget#hudRoot QComboBox#hudSlots {margin:0;}
   QWidget#hudRoot QPushButton#hudCompact:hover {border-color:%4;background:%6;color:%4;}
   QWidget#hudRoot QPushButton:disabled, QWidget#hudRoot QSpinBox:disabled, QWidget#hudRoot QComboBox:disabled {
    color:%7;background:%2;border-color:%3;
   }
   QWidget#hudRoot QPushButton#hudStart:enabled, QWidget#hudRoot QPushButton:checked:enabled {
    background-color:%4;color:%5;border-color:%4;font-weight:600;
   }
   QWidget#hudRoot QLabel#hudClock {
    background:qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 %8,stop:1 %9);
    border-radius:14px;color:%1;padding:10px 9px;border:1px solid %3;border-left:3px solid %4;
   }
   QWidget#hudRoot QLabel#dockHint {font-size:11px;color:%7;padding:3px;}
   QWidget#hudRoot QLabel#hudBrand {font-size:11px;font-weight:600;color:%7;}
   QWidget#hudRoot QComboBox QAbstractItemView {background-color:%2;color:%1;border:1px solid %3;selection-background-color:%4;selection-color:%5;}
   QWidget#hudRoot QSlider::sub-page:horizontal {background:%4;border-radius:3px;}
   QWidget#hudRoot QSlider::handle:horizontal {background:%4;border:1px solid %3;width:16px;border-radius:8px;margin:-5px 0;}
   QWidget#hudRoot QSlider::groove:horizontal {height:6px;border-radius:3px;background:%3;}
   QWidget#hudRoot QSlider::handle:horizontal:disabled {background:%7;}
  )").arg(fg,surface,line,color.name(),ink,hover,muted,t.clock1,t.clock2);
  if(light)css+=R"(
   QWidget#hudRoot QSpinBox::up-button, QWidget#hudRoot QSpinBox::down-button {background:#466482;}
   QWidget#hudRoot QPushButton:disabled, QWidget#hudRoot QSpinBox:disabled, QWidget#hudRoot QComboBox:disabled {background:#dce6ef;}
  )";
  if(scheme->currentIndex()==1)css+=R"(
 QWidget#hudRoot QLabel#hudClock {border-top:2px solid #6fae97;border-radius:20px;}
 )";
 if(scheme->currentIndex()==2)css+=R"(
 QWidget#hudRoot QLabel#hudClock {border-left:3px solid #f3abd6;border-right:3px solid #c186ae;border-radius:17px;}
 )";
 if(scheme->currentIndex()==3)css+=R"(
 QWidget#hudRoot QLabel#hudClock {border-bottom:2px solid #a7c7e4;}
 )";
 if(scheme->currentIndex()==4)css+=R"(
 QWidget#hudRoot QLabel#hudClock {border-top:1px solid #f1bd76;border-bottom:1px solid #a78354;}
 )";
 if(scheme->currentIndex()==5)css+=R"(
 QWidget#hudRoot QLabel#hudClock {border:1px solid #9a7cb8;border-radius:16px;background:qradialgradient(cx:.80,cy:.24,radius:1.04,stop:0 #634264,stop:.45 #3c2b54,stop:1 #24233c);}
 )";
 root->setStyleSheet(css);alignToolbar();
  QPixmap swatch(18,14);swatch.fill(color);accent->setIcon(QIcon(swatch));opacity();
 }
 QString accentKey()const{return "accentV2_"+QString::number(scheme->currentIndex());}
 void loadColor(){
  auto fallback=QString(dockPalette(scheme->currentIndex()).accent);
  auto legacyKey=scheme->currentIndex()<4?"color":"color"+QString::number(scheme->currentIndex());
  auto old=prefs.value(legacyKey).toString();
  // Preserve deliberate prior custom choices; do not copy the shared stock mint into each theme.
  if(!old.isEmpty()&&old!="#6bdfce"&&old!="#f5c46b"&&old!="#49efd8"&&QColor(old).isValid())fallback=old;
  color=QColor(prefs.value(accentKey(),fallback).toString());if(!color.isValid())color=QColor(fallback);
 }
 void save(){
  prefs.setValue("scheme",scheme->currentIndex());prefs.setValue(accentKey(),color.name());
  prefs.setValue("mode",mode->currentIndex());prefs.setValue("opacity",level->value());prefs.setValue("alwaysOnTop",pin->isChecked());prefs.sync();
 }
 bool eventFilter(QObject*obj,QEvent*e)override{
  if((obj==root||(scrollView&&obj==scrollView->viewport()))&&e->type()==QEvent::Resize){layoutResponsive();requestFit(false);}
  if((obj==root||obj==contentBody||obj==host)&&(e->type()==QEvent::Resize||e->type()==QEvent::LayoutRequest))requestFit(false);
  if((obj==root||obj==host)&&e->type()==QEvent::Show)requestFit(true);
  if(obj==root&&(e->type()==QEvent::Enter||e->type()==QEvent::Leave)){
   hovering=e->type()==QEvent::Enter;if(mode->currentIndex()==2)opacity();
  }
  return false;
 }
public:
 DockSkin(QWidget*w,QGridLayout*grid):QObject(w),root(w){
#ifndef STREAMTIMER_TEST_DOCK
  // Only original 1.2.1 styling keys migrated; never inherit experimental keys.
  if(!prefs.value("migrationFrom121",false).toBool()){
   QSettings old("StreamTimerHUD","DockStyle");
   for(auto key:{"scheme","mode","opacity","color","color4","color5"})if(old.contains(key))prefs.setValue(key,old.value(key));
   prefs.setValue("migrationFrom121",true);prefs.sync();
  }
#endif
  root->setObjectName("hudRoot");fitTimer.setSingleShot(true);connect(&fitTimer,&QTimer::timeout,this,[this]{fitDock();});
  struct Cell{QWidget*widget;int row,col,span;};QList<Cell> cells;
  while(grid->count()){
   int row,col,rows,cols;grid->getItemPosition(0,&row,&col,&rows,&cols);
   auto item=grid->takeAt(0);cells.append(Cell{item->widget(),row,col,cols});delete item;
  }
  // Keep the full content attached to the top of a scrollable viewport. In a tall dock
  // remaining room stays below the branding; in a short dock all controls are reachable.
  auto outer=grid;outer->setContentsMargins(0,0,0,0);outer->setSpacing(0);
  // A persistent compact toolbar shares the existing selector row. It is
  // outside the scroll viewport so the fit action never scrolls away.
  auto top=new QWidget(root);toolbar=top;top->setObjectName("hudTopToolbar");
  auto topRow=new QHBoxLayout(top);topRow->setContentsMargins(9,7,9,0);topRow->setSpacing(5);
  auto compact=new QPushButton("↕");compactButton=compact;compact->setObjectName("hudCompact");compact->setToolTip("Подогнать высоту панели");compact->setAccessibleName("Подогнать высоту панели");compact->setFixedWidth(30);compact->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);compact->setProperty("dockTool",true);
  outer->addWidget(top,0,0);outer->setRowStretch(1,1);
  connect(compact,&QPushButton::clicked,this,[this]{explicitDockFit=true;requestFit(true);});
  auto scroll=new HudScroll(root);auto body=new QWidget;body->setObjectName("hudScrollBody");scrollView=scroll;contentBody=body;body->installEventFilter(this);
  body->setAutoFillBackground(false);grid=new QGridLayout(body);
  grid->setContentsMargins(9,5,9,8);grid->setSpacing(5);
  outer->addWidget(scroll,1,0);scroll->setWidget(body);scroll->viewport()->installEventFilter(this);
  auto pages=new HudPages;pages->setObjectName("hudPages");
  auto nav=new QGridLayout;navGrid=nav;nav->setSpacing(4);
  auto group=new QButtonGroup(root);
  QList<QGridLayout*> sections;
  for(QString title:{"Таймер","Пресеты","Панель","Звук"}){
   auto page=new QWidget;auto g=new QGridLayout(page);g->setContentsMargins(0,4,0,2);g->setSpacing(5);
   g->setColumnStretch(0,1);g->setColumnStretch(1,1);
   int index=pages->addWidget(page);sections<<g;
   auto key=new QPushButton(title);key->setProperty("dockTool",true);key->setCheckable(true);group->addButton(key,index);
   nav->addWidget(key,0,index);navButtons<<key;if(!index)key->setChecked(true);
   connect(key,&QPushButton::clicked,pages,[=]{pages->setCurrentIndex(index);});
  }
  for(auto cell:cells){
   auto [widget,r,c,span]=cell;
   if(r==5&&!c)widget->setObjectName("hudStart");
   if(widget->objectName()=="hudSizeSliderRow"){sections[0]->addWidget(widget,2,0,1,2);continue;}
   if(r==0){slotSelector=qobject_cast<QComboBox*>(widget);topRow->addWidget(widget,1,Qt::AlignVCenter);continue;}
   if(r==1||r==3||r==4||r==5||r==6)grid->addWidget(widget,r<2?r:r-1,c,1,span);
   else if(r>=16)sections[3]->addWidget(widget,r-16,c,1,span);
   else if(r>=10)sections[1]->addWidget(widget,r-10,c,1,span);
   else sections[0]->addWidget(widget,r==2?0:r-6+(r>=8?1:0),c,1,span);
  }
  grid->addLayout(nav,6,0,1,2);grid->addWidget(pages,7,0,1,2,Qt::AlignTop);
  grid->setRowStretch(9,1);
  pages->changed=[this,body,scroll](int){
   body->layout()->invalidate();body->updateGeometry();scroll->updateGeometry();requestFit(true);
  };
  topRow->addWidget(compact,0,Qt::AlignVCenter);
  auto credit=new QLabel("STREAMTIMER HUD   ·   by SHADNI");credit->setObjectName("hudBrand");credit->setAlignment(Qt::AlignRight|Qt::AlignVCenter);grid->addWidget(credit,8,0,1,2);contentEnd=credit;

  auto g=sections[2];
  scheme=new HudCombo;scheme->setObjectName("dockScheme");scheme->addItems({"Графит","Лагуна","Слива","Светлая","Обсидиан","Neon Vice"});
  scheme->setCurrentIndex(std::clamp(prefs.value("scheme",0).toInt(),0,5));
  loadColor();
  accent=new QPushButton("Акцент");accent->setProperty("dockTool",true);
  g->addWidget(scheme,0,0);g->addWidget(accent,0,1);
  mode=new HudCombo;mode->setObjectName("dockOpacityMode");
  mode->addItems({"Непрозрачная","Постоянная прозрачность","Ярче при наведении"});
  mode->setCurrentIndex(std::clamp(prefs.value("mode",0).toInt(),0,2));g->addWidget(mode,1,0,1,2);
  level=new QSlider(Qt::Horizontal);level->setObjectName("dockLevel");level->setRange(35,100);level->setValue(prefs.value("opacity",80).toInt());
  auto row=new QHBoxLayout;row->addWidget(new QLabel("Непрозрачность"));row->addWidget(level);percent=new QLabel;row->addWidget(percent);g->addLayout(row,2,0,1,2);
  hint=new QLabel;hint->setObjectName("dockHint");hint->setWordWrap(true);g->addWidget(hint,3,0,1,2);
  pin=new QPushButton("Поверх окон · плавающее окно");pin->setObjectName("dockPin");pin->setProperty("dockTool",true);pin->setCheckable(true);pin->setChecked(prefs.value("alwaysOnTop",false).toBool());pin->setEnabled(false);g->addWidget(pin,4,0,1,2);
  connect(pin,&QPushButton::clicked,this,[this]{applyPin();save();});
  auto reset=new QPushButton("Сбросить вид панели");reset->setObjectName("hudSkinReset");reset->setFixedHeight(std::max(32,reset->fontMetrics().height()+12));reset->setProperty("dockTool",true);g->addWidget(reset,5,0,1,2);
  connect(reset,&QPushButton::clicked,this,[this]{scheme->setCurrentIndex(0);color=QColor(dockPalette(0).accent);mode->setCurrentIndex(0);level->setValue(80);pin->setChecked(false);applyPin();restyle();save();});
  connect(accent,&QPushButton::clicked,this,[this]{
   auto chosen=chooseHudColor(color,root,"Акцент панели");
   if(chosen.isValid()){color=chosen;restyle();save();}
  });
  connect(scheme,&QComboBox::currentIndexChanged,this,[this]{loadColor();restyle();save();});
  connect(mode,&QComboBox::currentIndexChanged,this,[this]{opacity();save();});
  connect(level,&QSlider::valueChanged,this,[this]{opacity();prefs.setValue("opacity",level->value());});
  // These grids preserve the original desktop arrangement and reflow at
  // narrower widths. Widgets retain identity, signals, ranges and focus.
  for(auto pageGrid:sections)rememberGrid(pageGrid);
  rememberGrid(grid,true);
  auto time=root->findChild<QWidget*>("hudDuration");
  timeGrid=time?qobject_cast<QGridLayout*>(time->layout()):nullptr;
  if(timeGrid){timeLabel=time->findChild<QLabel*>();for(auto id:{"hudHours","hudMinutes","hudSeconds"})timeParts<<time->findChild<QSpinBox*>(id);}
  auto sizeRow=root->findChild<QWidget*>("hudSizeSliderRow");
  sizeGrid=sizeRow?qobject_cast<QGridLayout*>(sizeRow->layout()):nullptr;
  if(sizeGrid){sizeLabel=sizeRow->findChild<QLabel*>();digitsSlider=sizeRow->findChild<QSlider*>();}
  for(auto c:root->findChildren<QComboBox*>()){c->setMinimumWidth(0);c->setMinimumContentsLength(4);c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);c->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);}
  for(auto label:root->findChildren<QLabel*>()){label->setWordWrap(true);label->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Minimum);}
  layoutResponsive();
  root->installEventFilter(this);restyle();
  pages->ensurePolished();body->ensurePolished();body->layout()->invalidate();
  QTimer::singleShot(0,this,[this]{
   for(auto p=root->parentWidget();p;p=p->parentWidget())if(auto dock=qobject_cast<QDockWidget*>(p)){host=dock;break;}
   if(host){
    host->installEventFilter(this);
    connect(host,&QDockWidget::topLevelChanged,this,[this](bool){QTimer::singleShot(0,this,[this]{opacity();applyPin();requestFit(true);});});
    connect(host,&QDockWidget::visibilityChanged,this,[this](bool visible){if(visible)requestFit(true);});
   }
   opacity();applyPin();requestFit(true);
  });
 }
};
inline void installSkin(QWidget*w,QGridLayout*g){new DockSkin(w,g);}







