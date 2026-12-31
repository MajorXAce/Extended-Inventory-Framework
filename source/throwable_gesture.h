#ifndef EIF_THROWABLE_GESTURE_H
#define EIF_THROWABLE_GESTURE_H
#include "throwable_native_reader.h"

enum {TNG_WAIT_NEUTRAL,TNG_READY,TNG_PENDING,TNG_WHEEL};
enum {TNG_STOCK,TNG_SUPPRESS,TNG_EQUIP};
enum {TNG_NO_WHEEL,TNG_OPEN,TNG_HELD,TNG_RELEASE,TNG_LOST};
typedef struct TngGesture {
    unsigned phase;
    uint64_t started;
    TnrSample last;
} TngGesture;
typedef struct TngResult {unsigned equip,wheel;} TngResult;

static inline TngResult tng_cancel(TngGesture* gesture)
{
    const unsigned wheel=gesture->phase==TNG_WHEEL?TNG_LOST:TNG_NO_WHEEL;
    *gesture=(TngGesture){0};
    return (TngResult){TNG_STOCK,wheel};
}

static inline int tng_same(const TnrSample* first,const TnrSample* second)
{
    return first->root==second->root && first->lane==second->lane &&
        first->actor==second->actor && first->incarnation==second->incarnation &&
        first->device==second->device && first->binding==second->binding &&
        !memcmp(&first->desc,&second->desc,sizeof first->desc);
}

static inline TngResult tng_sample(TngGesture* gesture,const TnrSample* sample,uint64_t now)
{
    if(!sample)return tng_cancel(gesture);
    /* The selected binding row already projects a directional axis.
     * Saved trigger type and action fire pulses do not time Default. */
    const int down=sample->button.level>=0.5f;
    const int neutral=sample->button.level==0.0f && sample->button.since>0.0f;
    if(sample->consumed)return tng_cancel(gesture);
    const int active=gesture->phase==TNG_PENDING || gesture->phase==TNG_WHEEL;
    if(gesture->phase!=TNG_WAIT_NEUTRAL && (!tng_same(&gesture->last,sample) || now<gesture->started ||
       (sample->publication!=gesture->last.publication && sample->publication!=gesture->last.publication+2)))
        return tng_cancel(gesture);
    if(gesture->last.publication==sample->publication && tng_same(&gesture->last,sample))
        return (TngResult){active || gesture->phase==TNG_READY?TNG_SUPPRESS:TNG_STOCK,TNG_NO_WHEEL};

    gesture->last=*sample;
    if(gesture->phase==TNG_WAIT_NEUTRAL){
        if(neutral)gesture->phase=TNG_READY;
        return (TngResult){TNG_STOCK,TNG_NO_WHEEL};
    }
    if(gesture->phase==TNG_READY){
        if(down){gesture->started=now;gesture->phase=TNG_PENDING;}
        return (TngResult){down?TNG_SUPPRESS:TNG_STOCK,TNG_NO_WHEEL};
    }
    if(neutral){
        const TngResult result=gesture->phase==TNG_WHEEL?
            (TngResult){TNG_SUPPRESS,TNG_RELEASE}:
            (TngResult){now-gesture->started<250?TNG_EQUIP:TNG_SUPPRESS,TNG_NO_WHEEL};
        gesture->phase=TNG_READY;
        return result;
    }
    if(!down)return tng_cancel(gesture);
    if(gesture->phase==TNG_WHEEL)return (TngResult){TNG_SUPPRESS,TNG_HELD};
    if(now-gesture->started<250)return (TngResult){TNG_SUPPRESS,TNG_NO_WHEEL};
    gesture->phase=TNG_WHEEL;
    return (TngResult){TNG_SUPPRESS,TNG_OPEN};
}
#endif
