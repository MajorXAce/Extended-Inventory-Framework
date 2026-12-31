#ifndef EIF_CONSUMER_SNAPSHOT_H
#define EIF_CONSUMER_SNAPSHOT_H
enum {ECD_OK=0,ECD_REFUSED,ECD_CAPTURE_FAILED,ECD_CHANGED};
unsigned eif_consumer_snapshot(unsigned ticket,const char* run);
#endif
