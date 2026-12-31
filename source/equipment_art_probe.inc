/* Radial 069 picture test. EIF_ART_PROBE builds only; never a release profile.
 *
 * The art is a separate data-only mod with its own package. Nothing here names one of
 * its materials until the loader reports that package resident, so a missing or failed
 * art mod leaves the wheel on stock pictures. When resident, the stock Drop setup's
 * three wheel binds get private six-wedge copies, and the two utility rows show one
 * pair of test icons per open. Stock rows 0-3 stay stock: they are the control. */
#ifdef EIF_COMBINED_PICTURE_IDS
#include "eif_combined_art_ids.h"
#else
#include "eif_art_probe_ids.h"
#endif
static volatile LONG ewa_ready,ewa_set,ewa_opens;

#ifdef EIF_ART_ITEMS
/* Combined test only: the carried item's own live Drop picture. At release USS supplies
 * its pictures; EIF must not keep an item list. Anything else keeps the game's icon. */
static uint64_t ewa_item_picture(uint64_t resource,uint64_t icon)
{
    if(!InterlockedCompareExchange(&ewa_ready,0,0))return icon;
    switch(resource){
    case 0:return ewa_icons[3];                             /* empty position: belt with arrow */
    case UINT64_C(0xfc13460592ca79aa):return ewa_icons[0];  /* Solo Silo remote */
    case UINT64_C(0x51f50d6321f52f3d):return ewa_icons[1];  /* C4 detonator */
    default:return icon;
    }
}

/* The same test list for the belt wheel, which draws pictures without the Drop arrow.
 * ICON is what the position would show today and stays for anything not listed. */
static uint64_t ewa_equipment_picture(unsigned role,const EquipmentWheelEntry* entry,uint64_t icon)
{
    if(!InterlockedCompareExchange(&ewa_ready,0,0))return icon;
    if(entry->resource==UINT64_C(0xfc13460592ca79aa))return ewa_icons[5];  /* Solo Silo remote */
    if(entry->resource==UINT64_C(0x51f50d6321f52f3d))return ewa_icons[6];  /* C4 detonator */
    switch(role){
    case EWN_ROLE_SAMPLES:return ewa_icons[2];                            /* the position holds only samples */
    case EWN_ROLE_THROWABLE:                                              /* the game shows one grenade for all */
        return !entry->selector||entry->selector==EWN_STOCK_THROWABLE_SELECTOR?ewa_icons[7]:icon;
    case EWN_ROLE_UTILITY:return entry->selector?icon:ewa_icons[4];       /* empty: the plain belt */
    default:return icon;
    }
}
#endif

/* Replaces the three CALLs to the material binder in the stock Drop setup. The setup's
 * later material settings then apply to the material that was bound. */
static uint64_t ewa_bind(void* widget,uint64_t key,unsigned flag)
{
    if(InterlockedCompareExchange(&ewa_ready,0,0)&&InterlockedCompareExchange(&ewd_enabled,0,0))
        for(unsigned i=0;i<3;++i){
            if(key!=ewa_stock_wheel[i])continue;
            key=ewa_wheel[i];
            if(i==0){                     /* the background is bound first, once per open */
#ifdef EIF_ART_ITEMS
                if(InterlockedIncrement(&ewa_opens)==1&&ewn_log)ewn_log(ewn_log_user,"WHEELART six-wedge art bound");
#else
                const LONG set=(InterlockedIncrement(&ewa_opens)-1)%5;
                InterlockedExchange(&ewa_set,set);
                ewd_pictures[0]=ewa_icons[2*set];
                ewd_pictures[1]=ewa_icons[2*set+1];
                if(ewn_log){
                    char line[80];
                    _snprintf_s(line,sizeof line,_TRUNCATE,"ARTPROBE open set=%ld",set+1);
                    ewn_log(ewn_log_user,line);
                }
#endif
            }
            break;
        }
    return ewn_bind_original(widget,key,flag);
}

/* SDK tick (game thread): ask for the art package until the engine has all of it. */
void ewa_tick(HfMod* mod,const HfApi* api)
{
    static uint64_t next;
    static int last=-1;
    if(InterlockedCompareExchange(&ewa_ready,0,0)||!api||api->version<17||!api->load_package||
       GetTickCount64()<next)return;
    const int state=api->load_package(mod,EWA_PACKAGE);
    next=GetTickCount64()+(state==HF_PACKAGE_LOADING?250:5000);
    if(state!=last&&ewn_log){
        char line[80];
        _snprintf_s(line,sizeof line,_TRUNCATE,"ARTPROBE package state=%d",state);
        ewn_log(ewn_log_user,line);
    }
    last=state;
    if(state==HF_PACKAGE_RESIDENT)InterlockedExchange(&ewa_ready,1);
}
