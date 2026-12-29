#pragma once
#include <algorithm>
#include <cmath>
#include <chrono>
struct Timer {
 enum Status {Idle,Running,Paused,Finished};
 int mode=0, cycles=4, round=1;
 double duration=300, rest=300, span=300, value=300, anchor=0, start=0, end=0;
 bool onBreak=false;
 Status state=Idle;
 static double now(){
  using namespace std::chrono;
  return std::chrono::duration<double>(steady_clock::now().time_since_epoch()).count();
 }
 void reset(){
  state=Idle; round=1; onBreak=false; span=duration;
  value=mode==1?0:span; start=end=0;
 }
 void begin(double t,double wall,double target){
  reset(); start=wall; anchor=t; state=Running;
  if(mode==2) span=value=target;
  if(mode!=1) end=wall+value;
 }
 // Carry overshoot into the next phase even after a long frame.
 bool tick(double t){
  if(state!=Running)return false;
  double dt=std::max(0.,t-anchor); anchor=t;
  value+=(mode==1?dt:-dt);
  while(mode!=1 && value<=0){
   if(mode!=3 || (!onBreak && round>=cycles)){
    value=0; state=Finished; return true;
   }
   if(onBreak)++round;
   onBreak=!onBreak; span=onBreak?rest:duration;
   value+=span; end+=span;
  }
  return false;
 }
 void pause(double t,double wall){
  if(state==Running){if(!tick(t))state=Paused;}
  else if(state==Paused){anchor=t;state=Running;if(mode!=1)end=wall+value;}
 }
};
