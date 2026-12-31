/* Included after the existing hpc snapshot helpers in the correction candidate. */
static void hpc_correct(const DpPickupCallFrame* frame)
{
 unsigned i;NpsRecord* claim=NULL;NpsContext context;DpRuntime* r=&cand_session.runtime;
 if(hpc.correction.attempted||hpc.platform.callbacks.poisoned||!npc_context(&hpc.platform.callbacks,&context))return;
 for(i=0;i<NPS_CAPACITY;++i){NpsRecord* p=&hpc.platform.scope.records[i];
  if(p->stage==NPS_CLAIMED&&p->route==hpc.platform.route&&p->token==r->adapter.token&&
     (uint32_t)p->original.args[2]==(uint32_t)frame->member&&
     (uint32_t)p->original.args[3]==context.owner){claim=p;break;}
 }
 pac_correct(&hpc.correction,hpc_snapshot_read,NULL,frame,claim,&r->adapter.transaction,
  &r->observer.last.pickup,r->platform.game+0x3483c4c,EIF163_EXTRA_SELECTOR);
 if(hpc.correction.uncertain)
  npc_uncertain(&hpc.platform.callbacks,context,claim?claim->serial:0,r->adapter.token,(uint32_t)frame->member);
}
static void hpc_correction_log(void)
{
 PacCorrection* c=&hpc.correction;
 if(c->attempted&&!c->logged){c->logged=1;
  cand_log("PICKUP-ACTIVATION-CORRECTION attempted=%u write_attempted=%u applied=%u uncertain=%u fault=%08x token=%llu owner=%x member=%x prior_flag=%u destination=%u native_calls=0",c->attempted,c->write_attempted,c->applied,c->uncertain,c->fault,c->snapshot.token,c->snapshot.actor,c->snapshot.member,c->snapshot.flag,EIF163_EXTRA_SELECTOR);
 }
}
