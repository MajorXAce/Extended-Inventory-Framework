/* Own fixed-build diagnostic. Only the SDK read callback touches game addresses. */
#ifndef USS_INVENTORY_READER_H
#define USS_INVENTORY_READER_H
#include "sdk_compat.h"
#include "avatar_record_layout.h"
#include "eif_session.h"
#include <string.h>
#include <stdio.h>
#include <stdatomic.h>

#ifdef EIF_TYPED_PREOWNERSHIP_GRAPH
enum JoinedAvatarRead { JOINED_AVATAR_ORDINARY, JOINED_AVATAR_REFUSED, JOINED_AVATAR_PENDING
#ifdef EIF_JOINED_DEPARTURE_REATTACH

    ,JOINED_AVATAR_DEPARTURE
#endif
};
#define NATIVE_NO_AVATAR_KEY UINT32_C(0x7fff)
#endif

typedef struct Reader {
#ifdef EIF_TYPED_PREOWNERSHIP_GRAPH
    unsigned graph_branch,graph_lookup,graph_samples,graph_local,graph_avatar,graph_key,graph_index;
    unsigned check_joined_avatar;
    enum JoinedAvatarRead joined_avatar;
#ifdef EIF_JOINED_DEPARTURE_REATTACH
    uint64_t departure_peer;
    uint32_t departure_role;
#endif
#endif
    const HfApi* api;
    unsigned char* evidence;
    size_t evidence_size,evidence_capacity;
    unsigned calls, bytes;
#ifdef EIF_PRE_PICKUP_ACTOR_DOMAIN
    unsigned read_refusals;
#endif
    const char* failure;
    const char* stage;
    int slot; /* 0..3 inventory, 4 held, -1 not in a slot check */
    unsigned pass, predicate_valid;
    uint32_t expected_entity, observed_entity, observed_kind;
    unsigned final_valid, final_reasons, difference_mask;
    uint32_t first_unit, second_unit, first_avatar, second_avatar;
    uint32_t descriptor_u12[2], descriptor_u16[2], descriptor_u20[2];
    /* Log-only: native row kind and the kind USS accepted for a refused candidate, and how a kind-0 weapon was judged. */
    uint32_t diag_native_kind, diag_effective_kind;
    const char* diag_fallback;
    /* Log-only refusal detail. Nothing here is read by a decision, and filling it adds no game read.
     * `detail` is a short sub-reason for a refusal whose `failure` is a broader label (for example CORE_SCOPE).
     * The pin_* fields describe a refused game.dll signature: `pin_site` is its index 0..4 (-1 when the module itself was
     * unusable), `pin_rva` its offset from the game.dll base (an address offset, never an entity id), `pin_byte` the first
     * signature byte that differed (-1 when the refusal was not a byte difference), `pin_actual` / `pin_expected` that byte's
     * values, and `pin_global_rva` / `pin_expected_global_rva` the global the decoded RIP-relative operand pointed at versus the
     * one this build requires. `pin_cause` names the check that refused: MODULE_BASE, MODULE_SIZE, READ, BYTE or GLOBAL. */
    const char* detail;
    unsigned pin_valid;int pin_site,pin_byte;uint32_t pin_rva,pin_global_rva,pin_expected_global_rva;unsigned pin_actual,pin_expected;
    const char* pin_cause;
    /* Support proof seen in THIS observation only. It becomes lasting only if the whole observation is accepted
     * (uss_support_proof_commit); a failed or incoherent observation drops it with the reader. */
    unsigned char pending_proof[2][8];
    unsigned pending_proof_count;
} Reader;
typedef struct Inventory {
    uintptr_t roots[5];
    uintptr_t row_address;
    uintptr_t owner_records; /* Per-observation qualified EntityManager record array. */
    unsigned char avatar_header[24], row[48];
    uint32_t local_unit, avatar, slots[4], active_selector, held;
    unsigned char identities[5][24];
    uint32_t observed_kinds[5]; /* Effective categories; support-only fallback is read-only. */
    uint32_t native_kinds[5]; /* Original runtime row values, retained separately. */
} Inventory;

static uint32_t u32(const void* p) { uint32_t n; memcpy(&n,p,4); return n; }
static uintptr_t ptr_value(const void* p) { uintptr_t n; memcpy(&n,p,8); return n; }
static int address_ok(uintptr_t a, size_t n)
{
    return a >= 0x10000 && a <= UINT64_C(0x00007fffffffffff) &&
           n <= UINT64_C(0x00007fffffffffff)-a;
}
static int reader_evidence(Reader* r,uintptr_t address,const void* bytes,size_t length)
{
    uint32_t size=(uint32_t)length;
    if (!r->evidence) return 1;
    if (length>UINT32_MAX || r->evidence_size>r->evidence_capacity ||
        r->evidence_capacity-r->evidence_size<12 ||
        length>r->evidence_capacity-r->evidence_size-12) {
        r->failure="EVIDENCE_BOUNDS";return 0;
    }
    memcpy(r->evidence+r->evidence_size,&address,8);
    memcpy(r->evidence+r->evidence_size+8,&size,4);
    memcpy(r->evidence+r->evidence_size+12,bytes,length);
    r->evidence_size+=12+length;return 1;
}
static int get(Reader* r, uintptr_t a, void* out, size_t n)
{
    unsigned char temporary[72];
    if (!n || n>sizeof(temporary) || !address_ok(a,n) ||
        r->calls>=2165 || r->bytes>20000 || n>20000-r->bytes) { r->failure="READ_BOUNDS"; return 0; }
    ++r->calls; r->bytes+=(unsigned)n;
    if (r->api->read(a,temporary,n)!=0) {
#ifdef EIF_PRE_PICKUP_ACTOR_DOMAIN
        ++r->read_refusals;
#endif
        r->failure="READ_STATUS"; return 0;
    }
    if (!reader_evidence(r,a,temporary,n)) return 0;
    memcpy(out,temporary,n); /* Failed partial writes never reach decoded output. */
    return 1;
}
static int get_ptr(Reader* r, uintptr_t a, uintptr_t* out)
{
    return get(r,a,out,8) && address_ok(*out,72);
}
static int inventory_avatar_read(void* user,uint64_t at,void* out,unsigned size)
{return get((Reader*)user,(uintptr_t)at,out,size);}
#ifdef EIF_TYPED_PREOWNERSHIP_GRAPH
static int lookup(Reader* r, uintptr_t table, uint32_t key, uint32_t* index)
{
 unsigned char h[20],row[8];uint32_t cap,empty,mult,p;uintptr_t data;
 r->graph_lookup=0;r->graph_key=key;r->graph_index=UINT32_MAX;
 if(!get(r,table,h,20)){r->graph_lookup=3;return 0;}
 data=ptr_value(h);cap=u32(h+8);empty=u32(h+12);mult=u32(h+16);
 if(!cap||cap>1048576||(cap&(cap-1))||!address_ok(data,(size_t)cap*8)){r->graph_lookup=4;return 0;}
 for(p=0;p<cap&&p<128;++p){uint32_t bucket=(key*mult+p)&(cap-1);
  if(!get(r,data+(uintptr_t)bucket*8,row,8)){r->graph_lookup=3;return 0;}
  if(u32(row)==key){*index=u32(row+4);r->graph_index=*index;r->graph_lookup=*index==UINT32_MAX?5:1;return *index!=UINT32_MAX;}
  if(u32(row)==empty){r->graph_lookup=2;return 0;}
 }r->graph_lookup=6;return 0;
}
#else
static int lookup(Reader* r, uintptr_t table, uint32_t key, uint32_t* index)
{
    unsigned char h[20],row[8];
    uint32_t cap,empty,mult,p;
    uintptr_t data;
    if(!get(r,table,h,20)) return 0;
    data=ptr_value(h); cap=u32(h+8); empty=u32(h+12); mult=u32(h+16);
    if(!cap || cap>1048576 || (cap&(cap-1)) || !address_ok(data,(size_t)cap*8)) return 0;
    for(p=0;p<cap && p<128;++p) {
        uint32_t bucket=(key*mult+p)&(cap-1);
        if(!get(r,data+(uintptr_t)bucket*8,row,8)) return 0;
        if(u32(row)==key) { *index=u32(row+4); return *index!=UINT32_MAX; }
        if(u32(row)==empty) return 0;
    }
    return 0;
}
#endif
static unsigned hex_digit(char c) { return (unsigned)(c<='9'?c-'0':c-'a'+10); }
static int valid_id(uint32_t id) { return id && id!=UINT32_MAX; }

/* No scanner fallback. Mismatch on this exact build refuses the whole attempt. */
/* Only the RIP-relative global operand is consumed by this resolver. The
 * following mov rcx,[rax+disp32] accesses an array we do not read here; 8PM
 * relocates that array. Allow its displacement to vary, retaining its opcode,
 * surrounding code and the exact decoded player-manager global target. Actual
 * inventory/owner identities still require the full coherent graph below. */
/* Record which resolver signature refused and why (log-only). `site` -1 means the module itself was unusable. */
static void pin_refusal(Reader* r,int site,uint32_t rva,const char* cause)
{
    r->pin_valid=1;r->pin_site=site;r->pin_rva=rva;r->pin_byte=-1;r->pin_cause=cause;
}
static int resolve(Reader* r, uintptr_t base, size_t size, uintptr_t globals[5])
{
    static const uint32_t rvas[]={0x518C2A,0x3A4BDE,0x3A9E00,0x4AABCA,0xC30B8};
    static const uint32_t targets[]={0x3326B90,0x3326468,0x3326738,0x3326420,0x3326DC0};
    static const char* patterns[]={
        "488b1d????????488bf9448b4308443b4328720c488bcbe8ca490d00448b4308",
        "488b05????????488d542448488b88????????448b4108e8361a2600488b0d2f",
        "4c8b05????????33db8bcb458b4830458b5038440fafd2418d71ff4585c9744c",
        "4c8b15????????7517b8ffffffff8bc84869c1d0010000490342604883c408c3",
        "488b3d????????4c89742438448b4f28448b5f30440fafd8458d71ff4585c90f"};
    unsigned i,j;
    if(size<0x3326DC8 || size>0x20000000 || !address_ok(base,size)) { pin_refusal(r,-1,0,"MODULE_SIZE"); return 0; }
    for(i=0;i<5;++i) {
        unsigned char bytes[32];
        size_t length=strlen(patterns[i])/2;
        int32_t displacement;
        int64_t resolved;
        if(length>sizeof(bytes) || !get(r,base+rvas[i],bytes,length)) {
            pin_refusal(r,(int)i,rvas[i],"READ"); r->detail=r->failure; /* keep the precise read failure (bounds or status) */
            return 0;
        }
        for(j=0;j<length;++j) if(patterns[i][j*2]!='?') {
            unsigned expected=16*hex_digit(patterns[i][j*2])+hex_digit(patterns[i][j*2+1]);
            if(bytes[j]!=expected) {
                pin_refusal(r,(int)i,rvas[i],"BYTE"); r->pin_byte=(int)j; r->pin_actual=bytes[j]; r->pin_expected=expected;
                return 0;
            }
        }
        memcpy(&displacement,bytes+3,4);
        resolved=(int64_t)rvas[i]+7+displacement; /* RVA the RIP-relative operand points at (7 = instruction length) */
        if(resolved!=targets[i]) {
            pin_refusal(r,(int)i,rvas[i],"GLOBAL"); r->pin_global_rva=(uint32_t)resolved; r->pin_expected_global_rva=targets[i];
            return 0;
        }
        globals[i]=base+targets[i];
    }
    return 1;
}
/* Some HellForge weapon clones (for example Compendium's EAT-77) report runtime kind 0 although the game places them
 * in the native support slot. Live log: component_record returned no usable record for that clone (NO_RECORD), i.e. the SDK
 * did not expose one; that is NOT proof that no loadout record physically exists. So the proof is slot residency: when the
 * game itself puts a kind-0 weapon in the support slot, its identity (the 8-byte resource id, the same for every copy of
 * that weapon) is remembered as support. A pair member that later leaves the slot keeps that identity, so it is still
 * recognised. Nothing here writes to the game; native kind 2 never uses this table, and kinds 1, 3 and other non-zero
 * values are never promoted.
 * Rules that keep the table honest:
 *  - Seen-in-slot identities are PENDING inside the Reader. They become lasting only when the whole observation is accepted
 *    (uss_support_proof_commit, called by Core after every coherence/re-read check passed). A failed or incoherent
 *    observation leaves nothing behind.
 *  - Replacement is least-recently-used, and every successful lookup refreshes the entry, so a stored pair member that is
 *    read each observation is never the one evicted. The current pair members' identities are additionally PROTECTED
 *    (uss_support_proof_protect) and are never evicted; if no unprotected entry exists a new identity is simply not
 *    recorded (fail closed). */
#define USS_SUPPORT_PROOF_CAPACITY 8
typedef struct UssSupportProof {
    unsigned char identity[8];
    uint32_t stamp;           /* last use; larger = more recent */
    unsigned char protect;    /* 1 while the identity belongs to the current pair owner */
} UssSupportProof;
static UssSupportProof uss_support_proof[USS_SUPPORT_PROOF_CAPACITY];
static unsigned uss_support_proof_count;
static uint32_t uss_support_proof_clock;
static inline void uss_support_proof_reset(void)
{
    memset(uss_support_proof,0,sizeof uss_support_proof);
    uss_support_proof_count=0;uss_support_proof_clock=0;
}
static inline int support_proof_index(const unsigned char identity[8])
{
    unsigned i;
    for(i=0;i<uss_support_proof_count;++i)if(!memcmp(uss_support_proof[i].identity,identity,8))return (int)i;
    return -1;
}
static inline int support_proof_has(const unsigned char identity[8]){return support_proof_index(identity)>=0;}
/* A successful lookup refreshes recency (least-recently-used replacement). */
static inline int support_proof_use(const unsigned char identity[8])
{
    int i=support_proof_index(identity);
    if(i<0)return 0;
    uss_support_proof[i].stamp=++uss_support_proof_clock;
    return 1;
}
/* 1 when the identity is now recorded (or already was); 0 for an empty identity or when every slot is protected. */
static inline int support_proof_note(const unsigned char identity[8])
{
    static const unsigned char zero[8]={0};
    unsigned i,victim=0;int found=0;
    if(!identity || !memcmp(identity,zero,8))return 0;
    if(support_proof_use(identity))return 1;
    if(uss_support_proof_count<USS_SUPPORT_PROOF_CAPACITY){
        victim=uss_support_proof_count++;
    }else{
        for(i=0;i<USS_SUPPORT_PROOF_CAPACITY;++i){
            if(uss_support_proof[i].protect)continue;
            if(!found || uss_support_proof[i].stamp<uss_support_proof[victim].stamp){victim=i;found=1;}
        }
        if(!found)return 0; /* fail closed: never evict a protected (active pair) identity */
    }
    memcpy(uss_support_proof[victim].identity,identity,8);
    uss_support_proof[victim].stamp=++uss_support_proof_clock;
    uss_support_proof[victim].protect=0;
    return 1;
}
/* Protect exactly the given identities (the current pair's members); pass NULL for none. */
static inline void uss_support_proof_protect(const unsigned char a[8],const unsigned char b[8])
{
    unsigned i;
    for(i=0;i<uss_support_proof_count;++i)
        uss_support_proof[i].protect=(unsigned char)((a && !memcmp(uss_support_proof[i].identity,a,8)) ||
                                                      (b && !memcmp(uss_support_proof[i].identity,b,8)));
}
/* Remember, for this observation only, that the game placed this kind-0 weapon in the support slot. */
static inline void support_proof_pending(Reader* r,const unsigned char identity[8])
{
    unsigned i;
    if(!r || !identity)return;
    for(i=0;i<r->pending_proof_count;++i)if(!memcmp(r->pending_proof[i],identity,8))return;
    if(r->pending_proof_count<sizeof(r->pending_proof)/sizeof(r->pending_proof[0]))
        memcpy(r->pending_proof[r->pending_proof_count++],identity,8);
}
/* Call only after the observation as a whole was accepted. */
static inline void uss_support_proof_commit(Reader* r)
{
    unsigned i;
    if(!r)return;
    for(i=0;i<r->pending_proof_count;++i)(void)support_proof_note(r->pending_proof[i]);
    r->pending_proof_count=0;
}
static inline int support_proof_pending_has(const Reader* r,const unsigned char identity[8])
{
    unsigned i;
    if(!r)return 0;
    for(i=0;i<r->pending_proof_count;++i)if(!memcmp(r->pending_proof[i],identity,8))return 1;
    return 0;
}
static uint32_t weapon_support_kind(Reader* r,const unsigned char descriptor[24],uint32_t native_kind)
{
    if(native_kind!=0 || !descriptor)return native_kind;
    if(support_proof_use(descriptor)){if(r)r->diag_fallback="IDENTITY_PROVEN";return 2;}
    if(support_proof_pending_has(r,descriptor)){r->diag_fallback="SLOT_PROVEN_PENDING";return 2;}
    if(r)r->diag_fallback="UNPROVEN";
    return native_kind;
}
static int weapon(Reader* r, uintptr_t global, uintptr_t manager, uint32_t id, unsigned char out[24], uint32_t* kind)
{
    unsigned char h[72],again[72],row[20],descriptor[24];
    uintptr_t unit,now;
    uint32_t i,count;
    if(!valid_id(id)) return 1; /* Empty slots remain raw sentinels, never dereferenced. */
    r->stage="WEAPON_HEADER_LOOKUP";
    if(!get(r,manager,h,72) || !lookup(r,manager+0x20,id,&i)) return 0;
    count=u32(h+12);
    r->stage="WEAPON_COUNT_ARRAYS";
    if(count>16384 || count>u32(h) || i>=count || i>=16384) return 0;
    if(!address_ok(ptr_value(h+56),(size_t)count*8) ||
       !address_ok(ptr_value(h+64),(size_t)count*48)) return 0;
    r->stage="WEAPON_DESCRIPTOR_ROW";
    if(!get_ptr(r,ptr_value(h+56)+(uintptr_t)i*8,&unit) || !get(r,unit,out,24) ||
       !get(r,ptr_value(h+64)+(uintptr_t)i*48,row,20)) return 0;
    r->stage="WEAPON_PREDICATE";
    r->predicate_valid=1; r->expected_entity=id;
    r->observed_entity=u32(out+8); r->observed_kind=u32(row+12);
    *kind=u32(row+12);
    /* Category admission belongs to future typed gameplay services. This reader
     * only observes the already-read kind, retaining structural ID checks. */
    if(u32(out+8)!=id) return 0;
    r->stage="WEAPON_RECHECK";
    return get_ptr(r,global,&now) && now==manager && get(r,manager,again,72) &&
           !memcmp(h,again,72) && get(r,unit,descriptor,24) && !memcmp(out,descriptor,24);
}
#ifdef EIF_TYPED_PREOWNERSHIP_GRAPH
typedef struct JoinedAvatarSlot {
 uintptr_t local_user;
 uint64_t local_peer,host_peer;
#ifdef EIF_JOINED_DEPARTURE_REATTACH
 uint64_t roster_peer;
#endif
 uint32_t roster_count,lobby_count,count_offset,peer_offset,network_offset;
 unsigned char capacity;
} JoinedAvatarSlot;

/* Match the native player-manager operand, then use its current displacement. */
static int joined_player_offset(Reader* r,uintptr_t at,const unsigned char* opcode,
                               unsigned length,uint32_t* offset)
{
 unsigned char bytes[16];
 if(!get(r,at,bytes,length+4)||memcmp(bytes,opcode,length))return 0;
 *offset=u32(bytes+length);
 return *offset && *offset<0x1000000;
}

#ifdef EIF_JOINED_DEPARTURE_REATTACH
/* Absence supplies no authority. Require no contradictory self or roster peer
 * and keep the ordinary joined predicate for callers without a published owner. */
static int joined_departure_lobby(const Reader* r,const JoinedAvatarSlot* slot)
{
 if(!r->departure_peer)return eif_own_session(HF_SESSION_JOINER,slot->lobby_count,slot->local_peer,slot->host_peer);
 return !slot->local_peer||slot->local_peer==r->departure_peer;
}

static int joined_departure_roster(const Reader* r,const JoinedAvatarSlot* slot)
{
 const int ordinary=r->departure_role==HF_SESSION_JOINER&&
     eif_own_session(HF_SESSION_JOINER,slot->lobby_count,slot->local_peer,slot->host_peer);
 if(!r->departure_peer||ordinary)return slot->roster_count&&slot->roster_peer==slot->local_peer;
 return !slot->roster_peer||slot->roster_peer==r->departure_peer;
}

/* The action reader uses slot zero. Positive reattachment must prove that
 * the same native slot really belongs to the retained peer. */
static int joined_real_slot(Reader* r,uintptr_t game,uintptr_t player,uint32_t key,uint64_t self)
{
 static const unsigned char count_op[]={0x41,0x8b,0xc0,0x44,0x8b,0x91};
 static const unsigned char peer_op[]={0x45,0x85,0xd2,0x74,0x17,0x4c,0x8d,0x89};
 static const unsigned char network_op[]={0x48,0xc1,0xe0,0x05,0x4d,0x03,0xe6,0x42,0x8b,0x94,0x30};
 static const unsigned char capacity_op[]={0x41,0x8d,0x40,0x01,0x83,0xf8};
 unsigned char capacity[sizeof capacity_op+1];
 uint32_t count_offset,peer_offset,network_offset,count,again;
 uint64_t roster_peer;
 return joined_player_offset(r,game+0x62c721,count_op,sizeof count_op,&count_offset)&&
        joined_player_offset(r,game+0x62c72b,peer_op,sizeof peer_op,&peer_offset)&&
        joined_player_offset(r,game+0xacc665,network_op,sizeof network_op,&network_offset)&&network_offset==0x3a8&&
        get(r,game+0x54086a,capacity,sizeof capacity)&&!memcmp(capacity,capacity_op,sizeof capacity_op)&&
        capacity[sizeof capacity_op]>0&&capacity[sizeof capacity_op]<128&&
        get(r,player+count_offset,&count,4)&&count&&count<=capacity[sizeof capacity_op]&&
        get(r,player+peer_offset,&roster_peer,8)&&roster_peer==self&&
        key&&key<NATIVE_NO_AVATAR_KEY&&get(r,player+network_offset,&again,4)&&again==key;
}
#endif

/* The existing owner graph reads slot zero. Prove that the same slot belongs
 * to the local peer before treating its sentinel as an expected absence. */
static int joined_avatar_slot(Reader* r,uintptr_t game,uintptr_t player_global,
                             uintptr_t player,JoinedAvatarSlot* slot)
{
 static const unsigned char count_op[]={0x41,0x8b,0xc0,0x44,0x8b,0x91};
 static const unsigned char peer_op[]={0x45,0x85,0xd2,0x74,0x17,0x4c,0x8d,0x89};
 static const unsigned char network_op[]={0x48,0xc1,0xe0,0x05,0x4d,0x03,0xe6,0x42,0x8b,0x94,0x30};
 static const unsigned char capacity_op[]={0x41,0x8d,0x40,0x01,0x83,0xf8};
 unsigned char capacity_code[sizeof capacity_op+1];
 uintptr_t player_now;
 uint64_t roster_peer;
 uint32_t key;
 return (joined_player_offset(r,game+0x62c721,count_op,sizeof count_op,&slot->count_offset)) &&
        (joined_player_offset(r,game+0x62c72b,peer_op,sizeof peer_op,&slot->peer_offset)) &&
        (joined_player_offset(r,game+0xacc665,network_op,sizeof network_op,&slot->network_offset)) &&
        (slot->network_offset==0x3a8) &&
        (get(r,game+0x54086a,capacity_code,sizeof capacity_code)) &&
        (!memcmp(capacity_code,capacity_op,sizeof capacity_op)) &&
        ((slot->capacity=capacity_code[sizeof capacity_op])>0 && slot->capacity<128) &&
        (get_ptr(r,player_global,&player_now)) &&
        (player_now==player) &&
        (get_ptr(r,game+0x347cef0,&slot->local_user)) &&
        (get(r,slot->local_user+0x162d8,&slot->lobby_count,4)) &&
        (get(r,slot->local_user+0xb398,&slot->local_peer,8)) &&
        (get(r,slot->local_user+0xb3a8,&slot->host_peer,8)) &&
#ifdef EIF_JOINED_DEPARTURE_REATTACH
        (joined_departure_lobby(r,slot)) &&
#else
        (eif_own_session(HF_SESSION_JOINER,slot->lobby_count,slot->local_peer,slot->host_peer)) &&
#endif
        (get(r,player+slot->count_offset,&slot->roster_count,4)) &&
#ifdef EIF_JOINED_DEPARTURE_REATTACH
        (slot->roster_count<=slot->capacity) &&
        (get(r,player+slot->peer_offset,&roster_peer,8)) &&
        ((slot->roster_peer=roster_peer,joined_departure_roster(r,slot))) &&
#else
        (slot->roster_count && slot->roster_count<=slot->capacity) &&
        (get(r,player+slot->peer_offset,&roster_peer,8)) &&
        (roster_peer==slot->local_peer) &&
#endif
        (get(r,player+slot->network_offset,&key,4)) &&
        (key==NATIVE_NO_AVATAR_KEY);
}

static int graph(Reader* r,const uintptr_t globals[5],Inventory* out,const AvatarRecordLayout* layout)
{
 unsigned k;uint32_t oi,ii,hi;uintptr_t owned,rows,held_rows;uint64_t avatar_at,avatar_array;unsigned char arrays[24],descriptor[24];
 memset(out,0,sizeof(*out));r->predicate_valid=0;r->expected_entity=r->observed_entity=r->observed_kind=0;r->slot=-1;
 r->graph_lookup=0;r->graph_local=r->graph_avatar=0;r->graph_key=0;r->graph_index=UINT32_MAX;
 r->stage="MANAGER_ROOTS";
 for(k=0;k<5;++k){r->graph_branch=1+k;if(!get_ptr(r,globals[k],&out->roots[k]))return 0;}
 r->stage="LOCAL_OWNER_AVATAR";r->graph_branch=10;
 if(!get(r,out->roots[1]+0x3A8,&out->local_unit,4))return 0;r->graph_local=out->local_unit;
 if(r->check_joined_avatar && out->local_unit==NATIVE_NO_AVATAR_KEY){
  r->joined_avatar=JOINED_AVATAR_REFUSED;
  return 0; /* The native resolver stops here, before the compact map. */
 }
 r->graph_branch=11;if(!valid_id(out->local_unit))return 0;
 r->graph_branch=12;if(!lookup(r,out->roots[0]+0xF21A88,out->local_unit,&oi))return 0;
 r->graph_branch=13;if(oi>1048576)return 0;
 r->graph_branch=14;if(!arl_record(layout,out->roots[0],oi,&avatar_at,&avatar_array))return 0;
 r->graph_branch=15;if(!get(r,(uintptr_t)avatar_at,out->avatar_header,24))return 0;
 out->owner_records=(uintptr_t)avatar_array;out->avatar=u32(out->avatar_header+8);r->graph_avatar=out->avatar;
 r->stage="INVENTORY_LOOKUP_ARRAYS";r->graph_branch=16;if(!valid_id(out->avatar))return 0;
 r->graph_branch=20;if(!lookup(r,out->roots[2]+40,out->avatar,&ii))return 0;
 r->graph_branch=21;if(ii>4096)return 0;
 r->graph_branch=22;if(!get(r,out->roots[2]+64,arrays,24))return 0;rows=ptr_value(arrays+16);
 r->stage="INVENTORY_OWNER_ROW";r->graph_branch=23;
 if(!address_ok(ptr_value(arrays),(size_t)(ii+1)*8)||!address_ok(rows,(size_t)(ii+1)*48))return 0;
 r->graph_branch=24;if(!get_ptr(r,ptr_value(arrays)+(uintptr_t)ii*8,&owned))return 0;
 r->graph_branch=25;if(!get(r,owned,descriptor,24))return 0;
 r->graph_branch=26;if(memcmp(descriptor,out->avatar_header,24))return 0;
 r->graph_branch=27;if(!get(r,rows+(uintptr_t)ii*48,out->row,48))return 0;
 out->row_address=rows+(uintptr_t)ii*48;for(k=0;k<4;++k)out->slots[k]=u32(out->row+k*4);out->active_selector=u32(out->row+28);
 r->stage="HELD_LOOKUP_ROW";r->graph_branch=30;if(!lookup(r,out->roots[3]+0x30,out->avatar,&hi))return 0;
 r->graph_branch=31;if(hi>=16384)return 0;
 r->graph_branch=32;if(!get_ptr(r,out->roots[3]+0x60,&held_rows))return 0;
 r->graph_branch=33;if(!get(r,held_rows+(uintptr_t)hi*0x1D0,&out->held,4))return 0;
 for(k=0;k<5;++k){r->graph_branch=40+k;r->slot=(int)k;r->predicate_valid=0;
  if(!weapon(r,globals[4],out->roots[4],k<4?out->slots[k]:out->held,out->identities[k],&out->observed_kinds[k]))return 0;
  out->native_kinds[k]=out->observed_kinds[k];
  if(valid_id(k<4?out->slots[k]:out->held)&&(k==2||(k==4&&out->held==out->slots[2]))){
   if(out->native_kinds[k]==0)support_proof_pending(r,out->identities[k]);out->observed_kinds[k]=weapon_support_kind(r,out->identities[k],out->native_kinds[k]);if(r->failure)return 0;
  }
 }r->graph_branch=0;return 1;
}
#else
static int graph(Reader* r, const uintptr_t globals[5], Inventory* out,const AvatarRecordLayout* layout)
{
    unsigned k;
    uint32_t oi,ii,hi;
    uintptr_t owned,rows,held_rows;uint64_t avatar_at,avatar_array;
    unsigned char arrays[24],descriptor[24];
    memset(out,0,sizeof(*out));
    r->predicate_valid=0;
    r->expected_entity=0; r->observed_entity=0; r->observed_kind=0;
    r->slot=-1; r->stage="MANAGER_ROOTS";
    for(k=0;k<5;++k) if(!get_ptr(r,globals[k],&out->roots[k])) return 0;
    r->stage="LOCAL_OWNER_AVATAR";
    if(!get(r,out->roots[1]+0x3A8,&out->local_unit,4) || !valid_id(out->local_unit) ||
       !lookup(r,out->roots[0]+0xF21A88,out->local_unit,&oi) || oi>1048576 ||
       !arl_record(layout,out->roots[0],oi,&avatar_at,&avatar_array) ||
       !get(r,(uintptr_t)avatar_at,out->avatar_header,24)) return 0;
    out->owner_records=(uintptr_t)avatar_array;
    out->avatar=u32(out->avatar_header+8);
    r->stage="INVENTORY_LOOKUP_ARRAYS";
    if(!valid_id(out->avatar) || !lookup(r,out->roots[2]+40,out->avatar,&ii) || ii>4096 ||
       !get(r,out->roots[2]+64,arrays,24)) return 0;
    rows=ptr_value(arrays+16);
    r->stage="INVENTORY_OWNER_ROW";
    if(!address_ok(ptr_value(arrays),(size_t)(ii+1)*8) || !address_ok(rows,(size_t)(ii+1)*48) ||
       !get_ptr(r,ptr_value(arrays)+(uintptr_t)ii*8,&owned) ||
       !get(r,owned,descriptor,24) || memcmp(descriptor,out->avatar_header,24) ||
       !get(r,rows+(uintptr_t)ii*48,out->row,48)) return 0;
    out->row_address=rows+(uintptr_t)ii*48;
    for(k=0;k<4;++k) out->slots[k]=u32(out->row+k*4);
    out->active_selector=u32(out->row+28);
    r->stage="HELD_LOOKUP_ROW";
    if(!lookup(r,out->roots[3]+0x30,out->avatar,&hi) || hi>=16384 ||
       !get_ptr(r,out->roots[3]+0x60,&held_rows) ||
       !get(r,held_rows+(uintptr_t)hi*0x1D0,&out->held,4)) return 0;
    for(k=0;k<5;++k) {
        r->slot=(int)k; r->predicate_valid=0;
        if(!weapon(r,globals[4],out->roots[4],k<4?out->slots[k]:out->held,out->identities[k],&out->observed_kinds[k])) return 0;
        out->native_kinds[k]=out->observed_kinds[k];
        if(valid_id(k<4?out->slots[k]:out->held) && (k==2 || (k==4 && out->held==out->slots[2]))) {
            /* This weapon is the occupant of the native support slot (or is held from it): the proof point. */
            if(out->native_kinds[k]==0)support_proof_pending(r,out->identities[k]);
            out->observed_kinds[k]=weapon_support_kind(r,out->identities[k],out->native_kinds[k]);
            if(r->failure)return 0;
        }
    }
    return 1;
}
#endif
/* Final reasons: bit1 reserved (former unproven event/avatar check), copied samples=2, module base=4, size=8.
 * Difference bits: roots=1, avatar descriptor=2, local unit=4, row=8,
 * slots=16, held=32, weapon descriptors=64, observed kinds=128, avatar ID=256, row address=512.
 * These explain a refusal; they never turn partial evidence into approval. */
static int final_context(Reader* r, const Inventory* first, const Inventory* second,
                         uintptr_t base, uintptr_t after_base,
                         size_t size, size_t after_size)
{
    unsigned differences=0, reasons=0;
    if(memcmp(first->roots,second->roots,sizeof(first->roots))) differences|=1;
    if(first->owner_records!=second->owner_records)differences|=1024;
    if(memcmp(first->avatar_header,second->avatar_header,24)) differences|=2;
    if(first->local_unit!=second->local_unit) differences|=4;
    if(memcmp(first->row,second->row,48)) differences|=8;
    if(memcmp(first->slots,second->slots,sizeof(first->slots))) differences|=16;
    if(first->held!=second->held) differences|=32;
    if(memcmp(first->identities,second->identities,sizeof(first->identities))) differences|=64;
    if(memcmp(first->observed_kinds,second->observed_kinds,sizeof(first->observed_kinds)) ||
       memcmp(first->native_kinds,second->native_kinds,sizeof(first->native_kinds))) differences|=128;
    if(first->avatar!=second->avatar) differences|=256;
    if(first->row_address!=second->row_address) differences|=512;
    /* Keep the original whole-sample equality guard, including every copied field. */
    if(memcmp(first,second,sizeof(*first))) reasons|=2;
    if(base!=after_base) reasons|=4;
    if(size!=after_size) reasons|=8;
    r->stage="FINAL_CONTEXT"; r->slot=-1; r->predicate_valid=0;
    r->expected_entity=0; r->observed_entity=0; r->observed_kind=0;
    r->final_valid=1; r->final_reasons=reasons; r->difference_mask=differences;
    r->first_unit=first->local_unit; r->second_unit=second->local_unit;
    r->first_avatar=first->avatar; r->second_avatar=second->avatar;
    /* Copied words only: documented unit/network/flags interpretation is not
     * an assumed conversion from the SDK event's entity field. */
    r->descriptor_u12[0]=u32(first->avatar_header+12);
    r->descriptor_u12[1]=u32(second->avatar_header+12);
    r->descriptor_u16[0]=u32(first->avatar_header+16);
    r->descriptor_u16[1]=u32(second->avatar_header+16);
    r->descriptor_u20[0]=u32(first->avatar_header+20);
    r->descriptor_u20[1]=u32(second->avatar_header+20);
    if(reasons) { r->failure="CONTEXT_CHANGED"; return 0; }
    return 1;
}
/* Local target follows the ownership chain, as in Lua sample().
 * Spawn event IDs are metadata; their relationship to avatar IDs is unverified. */
static int inventory_sample(Reader* r, Inventory* output)
{
    uintptr_t base,globals[5];
    size_t size=0,after_size=0;
    Inventory first,second;AvatarRecordLayout layout;
#ifdef EIF_TYPED_PREOWNERSHIP_GRAPH
    ++r->graph_samples;
#endif
    base=r->api->module_base("game.dll",&size);
    r->slot=-1; r->stage="MODULE_PINS";
    if(!base) { pin_refusal(r,-1,0,"MODULE_BASE"); r->failure="MODULE_PINS"; return 0; }
    /* The broad label stays MODULE_PINS for compatibility; the precise cause is in the pin_* fields set by resolve(). */
    if(!resolve(r,base,size,globals)) { r->failure="MODULE_PINS"; return 0; }
    r->stage="AVATAR_RECORD_LAYOUT";
    if(!arl_begin(&layout,inventory_avatar_read,r,base,size)){r->failure="AVATAR_RECORD_LAYOUT";return 0;}
    r->pass=1;
    if(!graph(r,globals,&first,&layout)) {
#ifdef EIF_TYPED_PREOWNERSHIP_GRAPH
        if(r->joined_avatar==JOINED_AVATAR_REFUSED){
            JoinedAvatarSlot before={0},after={0};
            r->failure="JOINED_AVATAR_CONTEXT";
            if((r->graph_samples==1) &&
               (first.roots[0]==layout.manager+0x1440) &&
               joined_avatar_slot(r,base,globals[1],first.roots[1],&before) &&
#ifdef EIF_JOINED_DEPARTURE_REATTACH
               (r->departure_peer||(arl_final(&layout))) &&
#else
               (arl_final(&layout)) &&
#endif
               joined_avatar_slot(r,base,globals[1],first.roots[1],&after) &&
               (before.local_user==after.local_user) && (before.local_peer==after.local_peer) &&
               (before.host_peer==after.host_peer) && (before.roster_count==after.roster_count) &&
               (before.capacity==after.capacity) &&
               (before.lobby_count==after.lobby_count) && (before.count_offset==after.count_offset) &&
               (before.peer_offset==after.peer_offset) && (before.network_offset==after.network_offset)
#ifdef EIF_JOINED_DEPARTURE_REATTACH
               && (before.roster_peer==after.roster_peer)
               && (!r->departure_peer||(arl_final(&layout)))
#endif
              ){
#ifdef EIF_JOINED_DEPARTURE_REATTACH
                if(r->departure_peer){
                    r->joined_avatar=JOINED_AVATAR_DEPARTURE;
                    r->failure="JOINED_AVATAR_DEPARTURE";
                    return 0;
                }
#endif
                r->joined_avatar=JOINED_AVATAR_PENDING;
                r->failure="JOINED_AVATAR_PENDING";
            }
            return 0;
        }
#endif
        if(!r->failure) r->failure="GRAPH_IDENTITY";
        return 0;
    }
    r->pass=2;
    if(!graph(r,globals,&second,&layout)) {
        if(!r->failure) r->failure="GRAPH_IDENTITY";
        return 0;
    }
    if(!arl_final(&layout)){r->failure="AVATAR_RECORD_LAYOUT_CHANGED";return 0;}
    /* Always collect final module metadata, even when another check will refuse. */
    {
        uintptr_t after_base=r->api->module_base("game.dll",&after_size);
        if(!final_context(r,&first,&second,base,after_base,size,after_size)) return 0;
    }
    *output=first;
    return 1;
}
#endif

