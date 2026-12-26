#include "Profile.h"
#include <cassert>
using namespace snap32;
int main(){
  assert(checked(255)==Balanced);
  assert(next(Low)==Balanced && next(Balanced)==High && next(High)==Low);
  assert(rest(Low)>rest(Balanced) && rest(Balanced)>rest(High));
  for(unsigned i=0;i<3;i++){
    Load p=checked(i);
    uint32_t last=0xfffffff0u;
    assert(!ready(p,last+rest(p)-1,last));
    assert(ready(p,last+rest(p),last));
  }
}
