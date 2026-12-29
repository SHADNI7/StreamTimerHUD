#pragma once
#include <obs-module.h>
#include <obs-frontend-api.h>
#include <QtWidgets>
#include "timer.hpp"
using Json=QJsonObject;
struct Hud {
 obs_source_t *source;
 Timer timer;
 Json cfg;
 QStringList pending; bool sync=true; QString previous,current;
 double changed=0,shown=0,hidden=-100,alarm=-1,lastSound=-100;
 int lastSecond=-1;
 bool blank=false,visible=false;
 QString label() const;
};
extern QHash<obs_source_t*,Hud*> instances;
extern QRecursiveMutex guard;
Json defaults();
Json settings(obs_data_t*);
bool valid(Json);
obs_properties_t *properties(void*);
QImage render(Hud&,double);
void sound(Hud*,int,int,bool=false,bool=false);
void stopSound(Hud*);
void command(Hud&,QString);
void dock();
void closeDock();
inline double wall(){return QDateTime::currentMSecsSinceEpoch()/1000.;}
inline QString until(const Timer&t){
 return t.end && t.state==Timer::Running?QString("до ")+QDateTime::fromSecsSinceEpoch(qRound64(t.end)).toString("HH:mm"):QString();
}

void frame(Hud&);


QColor background(const Json&);
inline const QStringList timerThemes{"Glass","Minimal","Neon","CRT","Dark","Light","Pastel","Neon Vice","Aurora","Snow Lights","Ember","Lunar"};
inline const QStringList signalNames{"Без сигнала","Bell","Pulse","Retro","Digital","Melody","Gong","Маримба","Космос","Фанфары"};
