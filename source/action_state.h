/* Bounded read-only port of Lua choose()/can_switch() target discovery.
 * An observed record is not authority to call a function with its address. */
#ifndef USS_ACTION_STATE_H
#define USS_ACTION_STATE_H
#include "inventory_reader.h"
#include "native_layout.h"

typedef struct EifActionLayout {
    uint32_t record,flags,state_byte;
} EifActionLayout;

enum { EIF_ACTION_GLOBAL=0x3326D20, EIF_ACTION_STRIDE=0x1238 };

static int eif_action_layout_read(Reader* reader,uintptr_t game,size_t size,EifActionLayout* out)
{
    /* 61862B lea rcx,[rsi+record], 4DBB66 mov rdx,[r9+flags],
     * A95496 cmp [r13+state byte],bl. Each operand is independently live. */
    static const EifLayoutSite record={0x61862B,3,{0x48,0x8d,0x8e}};
    static const EifLayoutSite flags={0x4DBB66,3,{0x49,0x8b,0x91}};
    static const EifLayoutSite state={0xA95496,3,{0x41,0x38,0x9d}};
    EifActionLayout layout={0};
    if(!eif_layout_displacement(inventory_avatar_read,reader,game,size,&record,&layout.record)||
       !eif_layout_displacement(inventory_avatar_read,reader,game,size,&flags,&layout.flags)||
       !eif_layout_displacement(inventory_avatar_read,reader,game,size,&state,&layout.state_byte)||
       layout.record<0x110||layout.record>0x2000000||(layout.record&7)||
       layout.flags<0x110+0xBB0||layout.flags>0x2000000+0xBB0||(layout.flags&7)||
       layout.state_byte<0x110+0xE10||layout.state_byte>0x2000000+0xE10||(layout.state_byte&7)){
        if(!reader->failure)reader->failure="ACTION_LAYOUT";
        return 0;
    }
    *out=layout;
    return 1;
}

static int eif_action_layout(Reader* reader,uintptr_t game,size_t size,EifActionLayout* out)
{
    if(!eif_action_layout_read(reader,game,size,out))return 0;
    if(out->flags!=out->record+0xBB0||out->state_byte!=out->record+0xE10){
        reader->failure="ACTION_LAYOUT";
        return 0;
    }
    return 1;
}

static int eif_action_layout_current(Reader* reader,uintptr_t game,size_t size,
    const EifActionLayout* before)
{
    EifActionLayout after={0};
    if(!eif_action_layout_read(reader,game,size,&after))return 0;
    const uint32_t bases[]={after.record,after.flags-0xBB0,after.state_byte-0xE10};
    uint32_t successor=0;
    /* The opening layout was coherent. Accept a transition only when each
     * closing operand names that base or the same single successor base. */
    for(unsigned i=0;i<sizeof(bases)/sizeof(bases[0]);++i){
        if(bases[i]==before->record)continue;
        if(successor&&bases[i]!=successor){
            reader->failure="ACTION_LAYOUT";
            return 0;
        }
        successor=bases[i];
    }
    if(!successor)return 1;
    reader->failure="ACTION_LAYOUT_CHANGED";
    return 0;
}

static int action_address(uintptr_t manager,uint32_t field,uint32_t index,size_t bytes,uintptr_t* out)
{
    const uintptr_t displacement=field+(uintptr_t)index*EIF_ACTION_STRIDE;
    if(!address_ok(manager,displacement)||!address_ok(manager+displacement,bytes))return 0;
    *out=manager+displacement;
    return 1;
}

typedef struct UssActionState {
    unsigned valid, switch_ready;
    uintptr_t manager, record, context;
    uint32_t avatar, index, count;
    EifActionLayout layout;
    unsigned char row[24];
    Inventory inventory;
    uintptr_t game_base;
    size_t game_size;
    uint32_t session_role, session_version;
} UssActionState;

static int action_record(Reader* reader,uintptr_t global,uint32_t avatar,
                         UssActionState* result)
{
    unsigned char context_avatar[4];
    uintptr_t game,manager;
    size_t size=0;
    reader->stage = "ACTION_RECORD";
    memset(result,0,sizeof(*result));
    if (!reader->api->module_base) return 0;
    game=reader->api->module_base("game.dll",&size);
    if (!game||size<EIF_ACTION_GLOBAL+8||!address_ok(game,size)||global!=game+EIF_ACTION_GLOBAL||
        !eif_action_layout(reader,game,size,&result->layout)||
        !get_ptr(reader,global,&result->manager) ||
        !get(reader,result->manager+0x70,&result->count,4) ||
        !result->count || result->count>4096 ||
        !lookup(reader,result->manager+0xF8,avatar,&result->index) ||
        result->index>=result->count ||
        !get_ptr(reader,result->manager+0x110+(uintptr_t)result->index*8,&result->context) ||
        !get(reader,result->context+8,context_avatar,4) || u32(context_avatar)!=avatar)
        return 0;
    if (!action_address(result->manager,result->layout.record,result->index,sizeof(result->row),&result->record)||
        !get(reader,result->record,result->row,sizeof(result->row))||
        !get_ptr(reader,global,&manager)||manager!=result->manager||
        !eif_action_layout_current(reader,game,size,&result->layout)||
        u32(result->row)!=avatar) return 0;
    result->avatar=avatar;
    return 1;
}

static UssActionState action_state_sample(const HfApi* api,HfMod* mod,
                                              Reader* diagnostics)
{
    UssActionState result={0}, first={0}, second={0};
    Inventory before,after;
    HfSession session_before={0},session_after={0};
    Reader reader={0};
    uintptr_t base=0,after_base=0,global=0;
    size_t size=0,after_size=0;
    const char* build;
    unsigned char pin[7];
    /* Retained select_state instruction A93ECD -> global3326D20, exact build. */
    static const unsigned char expected[7]={0x4c,0x8b,0x35,0x4c,0x2e,0x89,0x02};
    /* Preserve one shared budget across a selection preflight and readback. */
    if (diagnostics) { reader.calls=diagnostics->calls; reader.bytes=diagnostics->bytes; }
    reader.api=api; reader.slot=-1;
    if (!api || !mod || !uss_sdk_compatible(api) ||
        !api->read || !api->module_base || !api->session || !api->build_id) {
        reader.failure="API_CONTRACT"; goto done;
    }
    build=api->build_id();
    if (!build || strcmp(build,"25480438")) {reader.failure="BUILD_CONTRACT";goto done;}
    api->session(mod,&session_before);
    if (session_before.role>HF_SESSION_JOINER) {reader.failure="SESSION_ROLE";goto done;}
#ifdef EIF_TYPED_PREOWNERSHIP_GRAPH
    reader.check_joined_avatar=diagnostics && diagnostics->check_joined_avatar &&
                              session_before.role==HF_SESSION_JOINER;
#endif
#ifdef EIF_JOINED_DEPARTURE_REATTACH
    if(diagnostics&&diagnostics->departure_peer){
        reader.check_joined_avatar=1;
        reader.departure_peer=diagnostics->departure_peer;
        reader.departure_role=session_before.role;
    }
#endif
    base=api->module_base("game.dll",&size);
    reader.stage="ACTION_PIN";
    if (!base || size<0x3326D28 || size>0x20000000 ||
        !get(&reader,base+0xA93ECD,pin,sizeof(pin)) || memcmp(pin,expected,sizeof(pin))) {
        reader.failure="ACTION_PIN";goto done;
    }
    global=base+0xA93ECD+7+(uintptr_t)(int64_t)(int32_t)u32(pin+3);
    if (global!=base+0x3326D20) {reader.failure="ACTION_PIN";goto done;}
    if (!inventory_sample(&reader,&before) ||
        !action_record(&reader,global,before.avatar,&first) ||
        !inventory_sample(&reader,&after) ||
        !action_record(&reader,global,after.avatar,&second)) {
        if (!reader.failure) reader.failure="ACTION_IDENTITY";
        goto done;
    }
    after_base=api->module_base("game.dll",&after_size);
    api->session(mod,&session_after);
    if (memcmp(&first.layout,&second.layout,sizeof(first.layout))) {
        reader.failure="ACTION_LAYOUT_CHANGED";goto done;
    }
    if (base!=after_base || size!=after_size ||
        memcmp(&before,&after,sizeof(before)) || memcmp(&first,&second,sizeof(first)) ||
        session_before.role!=session_after.role || session_before.version!=session_after.version) {
        reader.failure="ACTION_CONTEXT_CHANGED";goto done;
    }
    result=second; result.valid=1;
    result.inventory=after; result.game_base=base; result.game_size=size;
    result.session_role=session_after.role; result.session_version=session_after.version;
    /* Lua can_switch() readiness; no phase inference or mutation permission. */
    result.switch_ready=before.slots[0]!=0 && before.slots[1]!=0 &&
                        before.active_selector>=1 && before.active_selector<=3;
done:
    if (diagnostics) *diagnostics=reader;
    return result;
}
/* Standalone observations always start with a fresh budget. */
static inline UssActionState uss_observe_action_state(const HfApi* api,HfMod* mod,
                                              Reader* diagnostics)
{
    Reader budget={0};
    UssActionState result=action_state_sample(api,mod,&budget);
    if (diagnostics) *diagnostics=budget;
    return result;
}
#endif
