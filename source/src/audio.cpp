#include "hud.hpp"
#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
struct Voice : QObject{
 HWAVEOUT device{};
 WAVEHDR header{};
 QByteArray samples;
 ~Voice(){
  if(device){
   waveOutReset(device);
   waveOutUnprepareHeader(device,&header,sizeof header);
   waveOutClose(device);
  }
 }
};
static QHash<Hud*,Voice*> players;
#else
#include <QAudioSink>
#include <QMediaDevices>
static QHash<Hud*,QAudioSink*> players;
#endif
void stopSound(Hud*h){delete players.take(h);}
void sound(Hud*h,int id,int volume,bool loop,bool tick){
 stopSound(h);if(id<1||id>=signalNames.size())return;
 constexpr int rate=48000;
 int count=int(rate*(tick?.09:1.6));
 QByteArray pcm(count*2,0);
 for(int i=0;i<count;i++){
  double t=double(i)/rate;
  double note[]={523,659,784,1046,784,659,523};
  double hz[]={0,660,950,440,1200,note[int(t*4)],196,0,0,0};
  double phase=6.283185307*t*(tick?1050:hz[id]);
  double v=sin(phase);
  if(id==7){
   // Three damped wooden bars with overlapping tails.
   const double bars[]={523.25,659.25,783.99};
   for(int k=0;k<3;k++){
    double u=t-.21*k;if(u<0)continue;
    double a=6.283185307*bars[k]*u;
    v+=std::min(1.,u*300)*exp(-6*u)*(sin(a)+.32*sin(4.015*a)*exp(-18*u));
   }
  }else if(id==8){
   double sweep=6.283185307*(310*t+430*t*t);
   v=(sin(sweep+.65*sin(28*t))+.42*sin(sweep*1.5))*(.75+.25*cos(18*t));
  }else if(id==9){
   const double fanfare[]={392,523.25,659.25,783.99};
   int k=std::min(3,int(t/.17));double u=t-.17*k;
   double a=6.283185307*fanfare[k]*u;
   double env=std::min(1.,u*95)*(k==3?exp(-2*u):std::clamp((.16-u)*60,0.,1.));
   v=env*(sin(a)+.34*sin(2*a)+.17*sin(3*a));
  }
  if(id==1||id==6)v+=.4*sin(phase*2.013);
  if(id==3)v=tanh(6*v);
  if(id==2||id==4)v*=pow(sin(t*(id==2?10:21)),4);
  v*=volume*.005*std::min(1.,t/(tick?.008:.14))*exp(-t*(tick?50:1.4))*std::min(1.,(count-i)*.001);
  reinterpret_cast<qint16*>(pcm.data())[i]=qint16(std::clamp(v,-1.,1.)*32767);
 }
#ifdef _WIN32
 auto voice=new Voice;
 WAVEFORMATEX fmt{WAVE_FORMAT_PCM,1,rate,rate*2,2,16,0};
 if(waveOutOpen(&voice->device,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){
  blog(LOG_WARNING,"StreamTimer HUD: WinMM output unavailable");delete voice;return;
 }
 players[h]=voice;voice->samples=pcm;
 auto&hdr=voice->header;
 hdr.lpData=voice->samples.data();hdr.dwBufferLength=DWORD(pcm.size());
 if(loop){hdr.dwFlags=WHDR_BEGINLOOP|WHDR_ENDLOOP;hdr.dwLoops=0xffffffff;}
 if(waveOutPrepareHeader(voice->device,&hdr,sizeof hdr)||waveOutWrite(voice->device,&hdr,sizeof hdr)){
  blog(LOG_WARNING,"StreamTimer HUD: WinMM write failed");stopSound(h);return;
 }
 if(!loop){
  auto monitor=new QTimer(voice);
  QObject::connect(monitor,&QTimer::timeout,voice,[=]{
   if(!(voice->header.dwFlags&WHDR_DONE))return;
   monitor->stop();
   if(!tick)blog(LOG_INFO,"StreamTimer HUD: WinMM %s completed, sound=%d, bytes=%lu",h?"alarm":"preview",id,voice->header.dwBufferLength);
   players.remove(h);voice->deleteLater();
  });
  monitor->start(100);
 }
#else
 QAudioFormat f;f.setSampleRate(rate);f.setChannelCount(1);f.setSampleFormat(QAudioFormat::Int16);
 auto sink=new QAudioSink(QMediaDevices::defaultAudioOutput(),f);players[h]=sink;
 auto buffer=new QBuffer(sink);
 buffer->setData(pcm);buffer->open(QIODevice::ReadOnly);sink->start(buffer);
 if(loop){
  auto repeat=new QTimer(sink);
  QObject::connect(repeat,&QTimer::timeout,sink,[=]{sink->stop();buffer->seek(0);sink->start(buffer);});
  repeat->start(1800);
 }
#endif
}



