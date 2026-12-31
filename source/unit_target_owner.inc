/* Include AFTER actual owning candidate, not a runtime subscription or mailbox handler. */
#include "unit_targets.h"
static int ut_owner_valid(const UtSource* s){
 ExtraPlatformReader* p=&cand_session.runtime.platform;
 return ro_owner_thread()&&!cand.stopped&&!InterlockedCompareExchange(&cand_session.retired,0,0)&&
 !cand_session.runtime.retired&&cand_now_fn&&
 p->api==s->api&&p->mod==s->mod&&p->game==s->game&&p->exe==s->exe&&p->game_size==s->game_size&&p->exe_size==s->exe_size&&
 &cand_session.epoch_cell==s->epoch_cell&&cand_session.epoch_cell==s->epoch&&p->epoch==s->epoch&&cand_session.thread==s->owner_thread&&cand_now_fn==s->now;
}
static int ut_owner_source(UtSource* out){UtSource s={0};ExtraPlatformReader* p=&cand_session.runtime.platform;
 if(!out||!ro_owner_thread()||!cand_now_fn)return 0;
 s.api=p->api;s.mod=p->mod;s.game=p->game;s.exe=p->exe;s.game_size=p->game_size;s.exe_size=p->exe_size;
 s.epoch_cell=&cand_session.epoch_cell;s.epoch=p->epoch;s.owner_thread=cand_session.thread;s.now=cand_now_fn;s.valid=ut_owner_valid;
 if(!ut_owner_valid(&s))return 0;*out=s;return 1;
}
static int ut_owner_frame(UtRequest* r,uint64_t ticket,const char* run,UtPacket* out){UtSource s;
 if(!r||!r->enabled||r->busy||!ut_owner_source(&s))return 0;
 return ut_capture(r,&s,ticket,run,out);
}
