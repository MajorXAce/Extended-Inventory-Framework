/* USS-EIF-DEFAULT-CONTROLS-071, first slice. Built with EIF_INPUT_PRESS_LOG.
 *
 * Read only. It writes to the HellForge log and nothing else: no hook, no patch, no write to game memory, no change to
 * what the game or EIF does with a press.
 *
 * The question it answers: when a button is down, can we tell a throwable press from a stratagem code, a terminal code
 * or a menu press? Once a frame it records, for this PC's own player:
 *   - each input action that goes down or up (flag, level, held time), Equip Throwable and Quick Throw in full
 *   - the three words of character state that the game's own throwable gate (A96350) reads, and that gate's answer
 *   - whether chat or the Escape menu stack is open
 * and, once per mission and after every rebind, the game's table of bindings as raw words.
 */
#ifndef EIF_INPUT_PRESS_LOG_INC
#define EIF_INPUT_PRESS_LOG_INC
enum {IPL_CATEGORIES=13,IPL_PER_CATEGORY=97,IPL_ACTIONS=IPL_CATEGORIES*IPL_PER_CATEGORY,IPL_ROW=32,
      IPL_EQUIP_THROWABLE=2*IPL_PER_CATEGORY+25,IPL_QUICK_THROW=2*IPL_PER_CATEGORY+21,
      IPL_LINE_BUDGET=30000,IPL_NOISY_LINES=40,IPL_NOISY_MS=5000,
      IPL_BIND_ENTRY=0x148,IPL_BIND_RECORD=20,IPL_BIND_RECORDS=16,IPL_BIND_LIMIT=4096};

/* One action's state as the game keeps it (the game writes the first three every frame, 12FC180). */
typedef struct IplRow {uint8_t flag,pad[3];float level,held,aux;uint8_t rest[16];} IplRow;
_Static_assert(sizeof(IplRow)==IPL_ROW,"input action row is 32 bytes");

/* Offsets read out of the instructions that use them, so a build that moves them is declined or followed, not guessed. */
typedef struct IplLayout {
    uint32_t state0,state1,state2,stride;   /* character state words, per player slot */
    uint32_t players,player_stride,rows;    /* input block per player slot, and the action rows inside it */
    uint32_t bind_at,bind_capacity,bind_empty;
} IplLayout;

static struct {
    unsigned checked,usable,lines,stopped;
    uint64_t frame,next_find,next_bind,bind_hash;unsigned bind_why;
    uintptr_t game;IplLayout at;
    uint32_t avatar,index;unsigned have_local,lost_logged,foreground,ui_known,chat,menu,state_known,gate;
    uint64_t s0,s1,s2;
    uint8_t down[IPL_ACTIONS],flag[IPL_ACTIONS],muted[IPL_ACTIONS];
    uint16_t burst[IPL_ACTIONS];uint64_t burst_from[IPL_ACTIONS];
    float held[IPL_ACTIONS],level[2];unsigned past_hold;
    IplRow rows[IPL_ACTIONS];
} ipl;

static int ipl_read(uintptr_t at,void* out,size_t n){return cand_api->read(at,out,n)==0;}   /* SDK read: 0 on success */
static uint32_t ipl_u32(const unsigned char* p){uint32_t v;memcpy(&v,p,4);return v;}

/* The instructions this reader depends on. A zero in the mask marks the four bytes of an offset that is decoded. */
static const unsigned char ipl_gate_code[]={   /* A96350..A96472, the whole gate */
 0x48,0x83,0xec,0x08,0x8b,0x01,0x3b,0x05,0x00,0xd9,0x9e,0x02,0x0f,0x84,0x08,0x01,0x00,0x00,0x3b,0x05,0xb8,0xd8,0x9e,0x02,0x48,0x89,0x5c,0x24,0x18,0x48,0x8b,0x1d,
 0xac,0x09,0x89,0x02,0x75,0x07,0xb8,0xff,0xff,0xff,0xff,0xeb,0x7e,0x44,0x8b,0x8b,0x00,0x01,0x00,0x00,0x45,0x33,0xc0,0x44,0x8b,0x9b,0x08,0x01,0x00,0x00,0x48,0x89,
 0x6c,0x24,0x20,0x44,0x0f,0xaf,0xd8,0x48,0x89,0x74,0x24,0x28,0x41,0x8d,0x69,0xff,0x48,0x89,0x3c,0x24,0x45,0x85,0xc9,0x74,0x3f,0x48,0x8b,0xbb,0xf8,0x00,0x00,0x00,
 0x8b,0xb3,0x04,0x01,0x00,0x00,0x66,0x66,0x0f,0x1f,0x84,0x00,0x00,0x00,0x00,0x00,0x8b,0xcd,0x43,0x8d,0x14,0x18,0x48,0x23,0xd1,0x8b,0x0c,0xd7,0x4c,0x8d,0x14,0xd7,
 0x3b,0xce,0x0f,0x84,0x88,0x00,0x00,0x00,0x3b,0xc8,0x0f,0x84,0x84,0x00,0x00,0x00,0x41,0xff,0xc0,0x45,0x3b,0xc1,0x72,0xd8,0xb8,0xff,0xff,0xff,0xff,0x48,0x8b,0x74,
 0x24,0x28,0x48,0x8b,0x6c,0x24,0x20,0x48,0x8b,0x3c,0x24,0x8b,0xc8,0x48,0xb8,0x00,0x00,0x00,0x60,0x41,0x00,0x00,0x04,0x4c,0x69,0xc1,0x38,0x12,0x00,0x00,0x4d,0x8b,
 0x8c,0x18,0x80,0xe8,0x53,0x00,0x49,0x8b,0xc9,0x48,0x23,0xc8,0x41,0x0f,0xb6,0x84,0x18,0x90,0xe8,0x53,0x00,0x24,0x01,0x0f,0xb6,0xd0,0x48,0x85,0xc9,0xb8,0x01,0x00,
 0x00,0x00,0x0f,0x45,0xd0,0x48,0xb8,0x00,0x02,0x58,0x24,0x00,0x18,0x00,0x10,0x49,0x85,0x84,0x18,0x88,0xe8,0x53,0x00,0x48,0x8b,0x5c,0x24,0x18,0x0f,0x95,0xc0,0x0a,
 0xd0,0x75,0x17,0x41,0xf6,0xc1,0x02,0x74,0x11,0xb0,0x01,0x48,0x83,0xc4,0x08,0xc3,0x3b,0xc8,0x75,0x84,0x41,0x8b,0x42,0x04,0xeb,0x83,0x32,0xc0,0x48,0x83,0xc4,0x08,
 0xc3};
static const unsigned char ipl_caller_code[]={ /* A3E827: the input block the throwable test is handed */
 0x8b,0xc7,0x4d,0x8d,0x86,0x50,0x01,0x00,0x00,0x48,0x69,0xd0,0xec,0x7a,0x0a,0x00,0x49,0x8b,0xce,0x4c,0x03,0xc2,0x8b,0x96,0xc8,0x03,0x00,0x00};
static const unsigned char ipl_test_code[]={   /* 8316F1: the Equip Throwable flag test */
 0xe8,0x8a,0x44,0xd5,0xff,0x44,0x0f,0xb6,0x6c,0x24,0x20,0x44,0x8b,0xc8,0x49,0xc1,0xe1,0x05,0x43,0x80,0xbc,0x21};
static const unsigned char ipl_bind_code[]={   /* 12FA3B8: the binding table lookup */
 0x44,0x8b,0x8e,0xd8,0x7a,0x0a,0x00,0x33,0xd2,0x44,0x0f,0xb7,0xc0,0x8b,0xc3,0xc1,0xe0,0x10,0x44,0x0b,0xc0,0x45,0x8b,0xd0,0x41,0x8d,0x79,0xff,0x44,0x0f,0xaf,0x96,
 0xe0,0x7a,0x0a,0x00,0x45,0x85,0xc9,0x74,0x33,0x4c,0x8b,0x9e,0xd0,0x7a,0x0a,0x00,0x0f,0x1f,0x84,0x00,0x00,0x00,0x00,0x00,0x42,0x8d,0x0c,0x12};

static int ipl_code(uintptr_t game,uint32_t rva,const unsigned char* want,size_t n,const uint16_t* skip,unsigned skips,unsigned char* got)
{
    size_t i;unsigned s;
    if(!ipl_read(game+rva,got,n))return 0;
    for(i=0;i<n;++i){
        for(s=0;s<skips;++s)if(i>=skip[s]&&i<skip[s]+4u)break;
        if(s==skips&&got[i]!=want[i])return 0;
    }
    return 1;
}
static int ipl_layout(uintptr_t game,IplLayout* at)
{
    static const uint16_t gate_skip[]={186,194,209,243};  /* slot stride, then state0, state2, state1 */
    unsigned char gate[sizeof ipl_gate_code],caller[sizeof ipl_caller_code],test[sizeof ipl_test_code+4],bind[sizeof ipl_bind_code];
    if(!ipl_code(game,0xA96350,ipl_gate_code,sizeof ipl_gate_code,gate_skip,4,gate)||
       !ipl_code(game,0xA3E827,ipl_caller_code,sizeof ipl_caller_code,NULL,0,caller)||
       !ipl_code(game,0x8316F1,ipl_test_code,sizeof ipl_test_code,NULL,0,test)||
       !ipl_code(game,0x12FA3B8,ipl_bind_code,sizeof ipl_bind_code,NULL,0,bind)||
       !ipl_read(game+0x8316F1+22,test+22,4))return 0;
    at->state0=ipl_u32(gate+194);at->state2=ipl_u32(gate+209);at->state1=ipl_u32(gate+243);at->stride=ipl_u32(gate+186);
    at->players=ipl_u32(caller+5);at->player_stride=ipl_u32(caller+12);
    at->rows=ipl_u32(test+22)-2u*IPL_PER_CATEGORY*IPL_ROW;   /* the test reads category 2 row 0 plus 32 * action */
    at->bind_capacity=ipl_u32(bind+3);at->bind_empty=at->bind_capacity+4u;at->bind_at=ipl_u32(bind+44);
    return at->state0<0x2000000u&&at->state1<0x2000000u&&at->state2<0x2000000u&&at->stride<0x100000u&&
           at->player_stride<0x1000000u&&at->rows<at->player_stride&&at->bind_at<at->player_stride&&at->bind_capacity<at->player_stride;
}
/* The same answer A96350 gives for a current character, from the same three words. */
static unsigned ipl_gate(uint64_t s0,uint64_t s1,uint64_t s2)
{
    return (s0&2u)&&!(s2&1u)&&!(s0&0x0400004160000000ull)&&!(s1&0x1000180024580200ull);
}

static int ipl_line_ok(void)
{
    if(ipl.stopped)return 0;
    if(ipl.lines>=IPL_LINE_BUDGET){ipl.stopped=1;cand_log("PRESSLOG line budget %u used; logging stopped",(unsigned)IPL_LINE_BUDGET);return 0;}
    ++ipl.lines;return 1;
}

#ifndef IPL_FIND_LOCAL
/* This PC's own character, from the inventory the game shows on screen. */
static int ipl_find_local(uint32_t* avatar)
{
    Reader reader={0};Inventory inventory;
    reader.api=cand_api;reader.slot=-1;
    if(!inventory_sample(&reader,&inventory))return 0;
    *avatar=inventory.avatar;return 1;
}
#define IPL_FIND_LOCAL(a) ipl_find_local(a)
#endif

/* The player slot of the local character, checked every frame against the record itself. */
static int ipl_local(uintptr_t* manager,uint64_t now)
{
    uint32_t avatar=0,slot=0,count=0,record=0;Reader reader={0};
    reader.api=cand_api;reader.slot=-1;
    if(!get_ptr(&reader,ipl.game+0x3326d20,manager))return 0;
    if(now>=ipl.next_find||!ipl.have_local){
        if(now<ipl.next_find)return 0;
        ipl.next_find=now+500;
        if(!IPL_FIND_LOCAL(&avatar)||!get(&reader,*manager+0x70,&count,4)||!count||count>16u||
           !lookup(&reader,*manager+0xf8,avatar,&slot)||slot>=count){ipl.have_local=0;return 0;}
        if(!ipl.have_local||avatar!=ipl.avatar||slot!=ipl.index){
            if(ipl_line_ok())cand_log("PRESSLOG local avatar=%u slot=%u",avatar,slot);
            ipl.state_known=0;
        }
        ipl.avatar=avatar;ipl.index=slot;ipl.have_local=1;
    }
    /* The record starts with its character's entity id (0xBB0 before the first state word). */
    if(!ipl_read(*manager+ipl.at.state0-0xbb0u+(uintptr_t)ipl.index*ipl.at.stride,&record,4)||record!=ipl.avatar){
        ipl.have_local=0;return 0;
    }
    return 1;
}

static void ipl_state(uintptr_t manager)
{
    const uintptr_t slot=(uintptr_t)ipl.index*ipl.at.stride;
    uint64_t s0=0,s1=0,s2=0;unsigned gate;
    if(!ipl_read(manager+ipl.at.state0+slot,&s0,8)||!ipl_read(manager+ipl.at.state1+slot,&s1,8)||
       !ipl_read(manager+ipl.at.state2+slot,&s2,8))return;
    gate=ipl_gate(s0,s1,s2);
    if(ipl.state_known&&s0==ipl.s0&&s1==ipl.s1&&s2==ipl.s2)return;
    if(ipl_line_ok())
        cand_log("PRESSLOG f=%llu state gate=%u s0=%016llx s1=%016llx s2=%016llx",(unsigned long long)ipl.frame,gate,
                 (unsigned long long)s0,(unsigned long long)s1,(unsigned long long)s2);
    ipl.s0=s0;ipl.s1=s1;ipl.s2=s2;ipl.gate=gate;ipl.state_known=1;
}

/* Chat box and the Escape menu stack, the same two fields the USS consumer checks. */
static void ipl_ui(void)
{
    uintptr_t ui=0;uint64_t chat=0;uint32_t stack[6]={0};unsigned has_chat,menu;
    if(!ipl_read(ipl.game+0x347ce28,&ui,8)||!ui||!ipl_read(ui+0x10,&chat,8)||!ipl_read(ui+0x429c,stack,24))return;
    has_chat=chat!=0;menu=stack[5]>=1&&stack[5]<=5?stack[0]:0;
    if(ipl.ui_known&&has_chat==ipl.chat&&menu==ipl.menu)return;
    if(ipl_line_ok())cand_log("PRESSLOG f=%llu ui chat=%u menu_top=%u",(unsigned long long)ipl.frame,has_chat,menu);
    ipl.chat=has_chat;ipl.menu=menu;ipl.ui_known=1;
}

static void ipl_action_line(unsigned i,const char* what,const IplRow* row,uint64_t now)
{
    if(ipl_line_ok())
        cand_log("PRESSLOG f=%llu ms=%llu %s act=%u.%u flag=%u level=%.3f held=%.3f held_before=%.3f gate=%u",
                 (unsigned long long)ipl.frame,(unsigned long long)now,what,i/IPL_PER_CATEGORY,i%IPL_PER_CATEGORY,
                 (unsigned)row->flag,row->level,row->held,ipl.held[i],ipl.gate);
}
static void ipl_actions(uintptr_t manager,uint64_t now,unsigned first)
{
    const uintptr_t block=manager+ipl.at.players+(uintptr_t)ipl.index*ipl.at.player_stride;unsigned i;
    if(!ipl_read(block+ipl.at.rows,ipl.rows,sizeof ipl.rows))return;
    for(i=0;i<IPL_ACTIONS;++i){
        const IplRow* row=&ipl.rows[i];
        const unsigned down=row->level>=0.5f||row->level<=-0.5f,watched=i==IPL_EQUIP_THROWABLE||i==IPL_QUICK_THROW;
        if(first){ipl.down[i]=(uint8_t)down;ipl.flag[i]=row->flag;ipl.held[i]=row->held;continue;}
        if(watched){
            const unsigned k=i==IPL_QUICK_THROW;
            /* Any change of the flag or level, and the frame the hold first reaches 0.25 s. */
            if(row->flag!=ipl.flag[i]||row->level!=ipl.level[k])ipl_action_line(i,"watch",row,now);
            else if(down&&row->held>=0.25f&&ipl.held[i]<0.25f)ipl_action_line(i,"watch-0.25s",row,now);
            ipl.level[k]=row->level;
        }else if((down!=ipl.down[i]||row->flag!=ipl.flag[i])&&!ipl.muted[i]){
            /* Aim and movement axes can flicker every frame. Mute an action that will not stop, and say so. */
            if(now-ipl.burst_from[i]>IPL_NOISY_MS){ipl.burst_from[i]=now;ipl.burst[i]=0;}
            if(++ipl.burst[i]>IPL_NOISY_LINES){
                ipl.muted[i]=1;
                if(ipl_line_ok())cand_log("PRESSLOG muted act=%u.%u (changes too often)",i/IPL_PER_CATEGORY,i%IPL_PER_CATEGORY);
            }else ipl_action_line(i,"act",row,now);
        }
        ipl.down[i]=(uint8_t)down;ipl.flag[i]=row->flag;ipl.held[i]=row->held;
    }
}

/* Every binding the game holds for this player, as raw words. Each record is 20 bytes: four words and the stored time.
 * pass 0 hashes the table; pass 1 logs it. */
static uint64_t ipl_bind_walk(uintptr_t block,unsigned log)
{
    uintptr_t entries=0;uint32_t capacity=0,empty=0;uint64_t hash=1469598103934665603ull;unsigned i,used=0;
    if(!ipl_read(block+ipl.at.bind_at,&entries,8)||!entries||!ipl_read(block+ipl.at.bind_capacity,&capacity,4)||
       !ipl_read(block+ipl.at.bind_empty,&empty,4)||!capacity||capacity>IPL_BIND_LIMIT||(capacity&(capacity-1u)))return 0;
    for(i=0;i<capacity;++i){
        unsigned char entry[IPL_BIND_ENTRY];uint32_t key,count,r,b;char text[600];int length=0;
        if(!ipl_read(entries+(uintptr_t)i*IPL_BIND_ENTRY,entry,sizeof entry))return 0;
        key=ipl_u32(entry);count=ipl_u32(entry+4);
        if(key==empty||(key>>16)>=IPL_CATEGORIES||(key&0xffffu)>=IPL_PER_CATEGORY||!count||count>IPL_BIND_RECORDS)continue;
        ++used;
        for(b=0;b<8u+count*IPL_BIND_RECORD;++b)hash=(hash^entry[b])*1099511628211ull;
        if(!log)continue;
        for(r=0;r<count;++r){
            const unsigned char* at=entry+8+r*IPL_BIND_RECORD;float time;
            memcpy(&time,at+16,4);
            length+=snprintf(text+length,sizeof text-(size_t)length," %08x:%08x:%08x:%08x:%.3f",
                             ipl_u32(at),ipl_u32(at+4),ipl_u32(at+8),ipl_u32(at+12),time);
            if(r%8u==7u||r+1u==count){
                if(ipl_line_ok())cand_log("PRESSLOG bind act=%u.%u n=%u%s",key>>16,key&0xffffu,count,text);
                length=0;
            }
        }
    }
    if(log&&ipl_line_ok())cand_log("PRESSLOG bind end actions=%u capacity=%u",used,capacity);
    return used?hash:0;
}
static void ipl_bindings(uintptr_t manager,uint64_t now)
{
    const uintptr_t block=manager+ipl.at.players+(uintptr_t)ipl.index*ipl.at.player_stride;uint64_t hash;
    if(now<ipl.next_bind)return;
    ipl.next_bind=now+2000;
    hash=ipl_bind_walk(block,0);
    if(!hash&&!ipl.bind_why){      /* 051 never got a table: say once what the read found */
        uintptr_t entries=0;uint32_t capacity=0,empty=0;
        const unsigned ok=ipl_read(block+ipl.at.bind_at,&entries,8)&&ipl_read(block+ipl.at.bind_capacity,&capacity,4)&&
                          ipl_read(block+ipl.at.bind_empty,&empty,4);
        ipl.bind_why=1;
        if(ipl_line_ok())cand_log("PRESSLOG bind unavailable read=%u entries=%llx capacity=%u empty=%08x",ok,
                                  (unsigned long long)entries,capacity,empty);
    }
    if(!hash||hash==ipl.bind_hash)return;
    ipl.bind_hash=hash;
    (void)ipl_bind_walk(block,1);
}

/* Called once a frame from cand_tick, before EIF does anything else with the frame. */
static void ipl_tick(unsigned mission,uint64_t now,unsigned foreground)
{
    uintptr_t manager=0;unsigned first;
    ++ipl.frame;
    if(!mission){ipl.have_local=ipl.state_known=ipl.ui_known=0;ipl.bind_hash=0;ipl.next_find=0;return;}
    if(ipl.stopped)return;
    if(!ipl.checked){
        size_t size=0;
        ipl.checked=1;ipl.game=cand_api->module_base("game.dll",&size);
        ipl.usable=ipl.game&&size>0x347ce30u&&ipl_layout(ipl.game,&ipl.at);
        cand_log("PRESSLOG start usable=%u state=%x,%x,%x stride=%x players=%x player_stride=%x rows=%x bindings=%x",
                 ipl.usable,ipl.at.state0,ipl.at.state1,ipl.at.state2,ipl.at.stride,ipl.at.players,ipl.at.player_stride,ipl.at.rows,ipl.at.bind_at);
    }
    if(!ipl.usable)return;
    if(!ipl_local(&manager,now)){
        if(!ipl.lost_logged){ipl.lost_logged=1;if(ipl_line_ok())cand_log("PRESSLOG f=%llu no local character",(unsigned long long)ipl.frame);}
        ipl.state_known=0;return;
    }
    first=!ipl.state_known;
    if(ipl.lost_logged)ipl.lost_logged=0;
    if(foreground!=ipl.foreground){
        ipl.foreground=foreground;if(ipl_line_ok())cand_log("PRESSLOG f=%llu foreground=%u",(unsigned long long)ipl.frame,foreground);
    }
    ipl_state(manager);
    ipl_ui();
    ipl_actions(manager,now,first);
    ipl_bindings(manager,now);
}
#endif
