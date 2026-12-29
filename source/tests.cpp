#include "src/timer.hpp"
int main(){
 Timer a;
 a.begin(0,100,0);a.pause(10,110);a.pause(50,150);
 if(a.end!=440||a.tick(339)||!a.tick(340))return 1;
 a.mode=3;a.duration=10;a.rest=5;a.cycles=3;a.begin(0,0,0);
 if(a.tick(27)||!a.onBreak||a.round!=2||a.value!=3||!a.tick(40))return 2;
 a.mode=1;a.begin(0,0,0);a.tick(60);if(a.value!=60)return 3;
 a.mode=2;a.begin(0,100,15);return a.end!=115||!a.tick(15);
}
