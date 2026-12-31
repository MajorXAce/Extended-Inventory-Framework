/* Read-only replica proof used by the Samples observer switch. */
static int js_identity_scope(JsIdentityScope* scope)
{
    const ExtraPlatformReader* platform=&cand_session.runtime.platform;
    if(!dpr_owner(&cand_session.runtime)||cand.stopped||!h1_game||h1_game!=platform->game||
       cand_api->game_state(cand_mod)!=HF_STATE_MISSION||!cand_session.epoch_cell||
       !platform->exe||!pair_tmp_read(NULL,platform->exe+0x1b135b8u,&scope->registry,8)||
       !scope->registry)
        return 0;
    scope->epoch=cand_session.epoch_cell;
    cand_api->session(cand_mod,&scope->session);
    return (scope->session.role==HF_SESSION_HOST||scope->session.role==HF_SESSION_JOINER)&&
           asr_session_equal(&scope->session,&scope->session);
}

static int js_identity_same_scope(const JsIdentityScope* a,const JsIdentityScope* b)
{
    return a->epoch==b->epoch&&a->registry==b->registry&&asr_session_equal(&a->session,&b->session);
}

static int js_identity_descriptor(uint32_t entity,JsIdentityDescriptor* desc)
{
    typedef const void* (*Descriptor)(uint32_t);
    const HfApi* api=cand_api;
    if(api->size<offsetof(HfApi,function)+sizeof api->function||!api->function)return 0;
    const uintptr_t target=api->function(cand_mod,"EntityDescriptor");
    if(target!=h1_game+0xfd9d40u)return 0;
    desc->address=(uintptr_t)((Descriptor)target)(entity);
    return snapshot_binding_read(pair_tmp_read,NULL,desc->address,desc->bytes,sizeof desc->bytes)&&
           binding_u32(desc->bytes+8)==entity;
}

static int jsc_close(const JsIdentityScope* before)
{
    JsIdentityScope after={0};
    return js_identity_scope(&after)&&js_identity_same_scope(before,&after);
}

static int jsc_live(const JsIdentityScope* scope,uint32_t key,JscEntity* out)
{
    const HfApi* api=cand_api;
    JscEntity view={0};
    EntityInstance end={0};
    JsIdentityDescriptor again={0};
    if(api->size<offsetof(HfApi,entity_of_network)+sizeof api->entity_of_network||
       !api->entity_of_network||!api->is_authority||
       !entity_instance_capture(pair_tmp_read,NULL,scope->epoch,scope->registry,key,&view.life)||
       !js_identity_descriptor(key,&view.descriptor))return 0;
    view.net=h1_compact(key);
    view.authority=view.descriptor.bytes[0x14]&1u;
    if(view.net>=0x7fffu||binding_u32(view.descriptor.bytes+0x10)!=view.net||
       api->entity_of_network(cand_mod,view.net)!=key||
       api->is_authority(cand_mod,key)!=(int)view.authority||
       !js_identity_descriptor(key,&again)||again.address!=view.descriptor.address||
       memcmp(again.bytes,view.descriptor.bytes,sizeof again.bytes)||
       api->entity_of_network(cand_mod,view.net)!=key||
       !entity_instance_capture(pair_tmp_read,NULL,scope->epoch,scope->registry,key,&end)||
       !entity_instance_same_lifetime(&view.life,&end))return 0;
    *out=view;
    return 1;
}

static int jsc_same(const JscEntity* a,const JscEntity* b)
{
    return a->net==b->net&&a->authority==b->authority&&
        a->descriptor.address==b->descriptor.address&&
        !memcmp(a->descriptor.bytes,b->descriptor.bytes,sizeof a->descriptor.bytes)&&
        entity_instance_same_lifetime(&a->life,&b->life);
}
