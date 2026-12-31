#ifndef EIF_SPLIT_CONTRACT_V1_H
#define EIF_SPLIT_CONTRACT_V1_H

#include <stdint.h>
#include <string.h>

/* Private x64 C contract for the cold-start trial. */
#define EIF_SPLIT_VERSION 1u
#define EIF_SPLIT_MAX_ROWS 3u
#define EIF_SPLIT_LABEL_BYTES 24u
#define EIF_SPLIT_USS_ID "majorxace.eif-split-10-uss"
#define EIF_SPLIT_PROVIDER_ID "majorxace.eif-split-20-provider"
#define EIF_SPLIT_USS_IMAGE L"eif_split_uss_private.dll"
#define EIF_SPLIT_PROVIDER_IMAGE L"eif_split_provider_private.dll"
#define EIF_SPLIT_DEFS_EXPORT "eif_split_definitions_v1"
#define EIF_SPLIT_PORT_EXPORT "eif_split_owner_port_v1"

typedef struct EifSplitDefinition {
    uint64_t resource;
    uint32_t local_name;
    uint32_t selector;
    char label[EIF_SPLIT_LABEL_BYTES];
} EifSplitDefinition;

typedef struct EifSplitDefinitions {
    uint32_t version;
    uint32_t size;
    uint32_t count;
    uint32_t reserved;
    EifSplitDefinition rows[EIF_SPLIT_MAX_ROWS];
} EifSplitDefinitions;

typedef enum EifSplitStatus {
    EIF_SPLIT_OK=0,
    EIF_SPLIT_NOT_READY=1,
    EIF_SPLIT_REFUSED=2,
    EIF_SPLIT_BUSY=3
} EifSplitStatus;

/* Boot export copies a versioned description during loader init.
 * Runtime functions accept only the existing game thread. The opaque ticket
 * belongs to one consumer namespace in the current provider owner lifetime. */
typedef int (*EifSplitReadDefs)(uint32_t version,uint32_t bytes,EifSplitDefinitions* out);
typedef struct EifSplitTicket {
    uint64_t owner_generation;
    uint64_t consumer;
} EifSplitTicket;
typedef struct EifSplitPort {
    uint32_t version;
    uint32_t size;
    EifSplitStatus (*resolve_uss)(EifSplitTicket* out);
    EifSplitStatus (*draw)(EifSplitTicket ticket,uint32_t local_name);
    EifSplitStatus (*withdraw)(EifSplitTicket ticket);
} EifSplitPort;
typedef int (*EifSplitReadPort)(uint32_t version,uint32_t bytes,EifSplitPort* out);

/* Optional extension. Resolve the ticket through the original owner port.
 * Submit one applied sample per owner update. LOST includes invalid context
 * and rebinding. RELEASED arms the next hold at startup and after loss.
 * Rows are read on the opening hold only. Empty rows offer no extra entry.
 * Labels are native presentation tokens. OK acknowledges an input sample,
 * with native opening and confirmation decided by the existing worker. */
#define EIF_SPLIT_WHEEL_PORT_EXPORT "eif_split_equipment_wheel_port_v1"
#define EIF_SPLIT_WHEEL_ROWS 4u
typedef enum EifSplitWheelPhase {
    EIF_SPLIT_WHEEL_RELEASED=0,
    EIF_SPLIT_WHEEL_HELD=1,
    EIF_SPLIT_WHEEL_LOST=2
} EifSplitWheelPhase;

typedef struct EifSplitWheelRow {
    uint32_t local_name;
    uint32_t label;
} EifSplitWheelRow;

typedef struct EifSplitWheelRows {
    EifSplitWheelRow rows[EIF_SPLIT_WHEEL_ROWS];
} EifSplitWheelRows;

typedef struct EifSplitWheelPort {
    uint32_t version;
    uint32_t size;
    EifSplitStatus (*input)(EifSplitTicket ticket,uint32_t phase,const EifSplitWheelRows* rows);
} EifSplitWheelPort;
typedef int (*EifSplitReadWheelPort)(uint32_t version,uint32_t bytes,EifSplitWheelPort* out);

static inline int eif_split_valid_defs(const EifSplitDefinitions* defs)
{
    if(!defs||defs->version!=EIF_SPLIT_VERSION||defs->size!=sizeof *defs||
       !defs->count||defs->count>EIF_SPLIT_MAX_ROWS||defs->reserved)return 0;
    for(uint32_t i=0;i<defs->count;++i){
        const EifSplitDefinition* row=&defs->rows[i];
        if(!row->resource||!row->local_name||row->selector<9u||row->selector==UINT32_MAX||
           !row->label[0]||!memchr(row->label,0,sizeof row->label))return 0;
        for(uint32_t j=0;j<i;++j)
            if(defs->rows[j].local_name==row->local_name||defs->rows[j].selector==row->selector||
               defs->rows[j].resource==row->resource)return 0;
    }
    return 1;
}

static inline int eif_split_valid_port(const EifSplitPort* port)
{
    return port&&port->version==EIF_SPLIT_VERSION&&port->size==sizeof *port&&
        port->resolve_uss&&port->draw&&port->withdraw;
}

#endif
