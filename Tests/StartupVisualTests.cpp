#include "../Source/StartupVisual.h"
#include "../Source/IntroVerseIndex.h"
#include <iostream>
#include <stdexcept>
using namespace purevisual;
void verify(bool ok,const char* label){if(!ok)throw std::runtime_error(label);std::cout<<"PASS: "<<label<<'\n';}
int main(){try{
 StartupOnce instance;StartupTimeline first;
 verify(!first.frame(1000).active,"intro dormant until first visible paint");
 first.begin(instance,1000);auto initial=first.frame(1000);
 verify(initial.active&&initial.frameIndex==0&&initial.bloodIndex==0,"blood and scripture begin together");
 first.begin(instance,1100);verify(first.frame(1100).frameIndex>=2,"subsequent paints do not restart clock");
 verify(first.frame(4999).bloodIndex==119,"last blood frame before four seconds");
 verify(first.frame(5000).active&&first.frame(5000).bloodIndex==-1&&first.frame(5000).frameIndex==120,"blood clears at four seconds, scripture stays");
 verify(first.frame(5500).active&&first.frame(5500).bloodIndex==-1,"scripture remains after 4.5 seconds");
 verify(first.frame(5999).active&&first.frame(5999).frameIndex==149&&!first.frame(6000).active,"exact five-second cutoff and no loop");
 verify(introVerseIndex.size()==introFrameCount,"scripture index covers entire intro");
 for(int i=130;i<145;++i)verify(introVerseIndex[i]==introVerseIndex[129],"extended scripture hold preserves approved image");
 StartupTimeline reopen;reopen.begin(instance,7000);verify(!reopen.frame(7000).active,"reopened editor does not replay");
 StartupOnce second;StartupTimeline another;another.begin(second,7000);verify(another.frame(7000).active,"new plugin instance has own intro");
 StartupOnce early;StartupTimeline closed;closed.begin(early,200);StartupTimeline afterClose;afterClose.begin(early,300);verify(!afterClose.frame(300).active,"closing mid-intro does not replay");
 int last=-1;for(int i=0;i<5000;++i){auto f=startupFrame(i/1000.);if(!(f.active&&f.frameIndex>=last&&f.frameIndex<introFrameCount&&(f.bloodIndex==-1||f.bloodIndex==f.frameIndex)))throw std::runtime_error("invalid frame");last=f.frameIndex;}
 verify(!startupFrame(INFINITY).active&&!startupFrame(NAN).active,"invalid times rejected");
 return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}}
