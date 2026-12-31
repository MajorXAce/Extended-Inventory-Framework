/* Both private admissions use the same local record and a fresh native row. */
static int pair_joined_samples_owner(uint32_t actor,const void* record,uint64_t epoch,uint64_t incarnation)
{
    const HfApi* api=cand_api;
    HfSession before={0},after={0};
    SnapshotBinding row={0};
    if(!pair_tmp_is_local(NULL,actor,record,epoch)||
       api->size<offsetof(HfApi,is_authority)+sizeof api->is_authority||!api->is_authority)
        return 0;
    api->session(cand_mod,&before);
    if(before.role>HF_SESSION_JOINER||!asr_session_equal(&before,&eif_pair_actor.session)||
       api->is_authority(cand_mod,actor)!=1||
       !pair_tmp_is_local(NULL,actor,record,epoch))
        return 0;
    const InventoryMembershipRegistry* registry=cand_registry();
    const SnapshotBinding* registered=&registry->owner.binding;
    if(registry->incarnation!=incarnation||
       !snapshot_binding_resolve(pair_tmp_read,NULL,registered->manager,actor,&row)||
       row.row!=registered->row||row.descriptor!=registered->descriptor)
        return 0;
    api->session(cand_mod,&after);
    return asr_session_equal(&before,&after)&&pair_tmp_is_local(NULL,actor,record,epoch)&&
           cand_registry()==registry&&registry->incarnation==incarnation;
}
