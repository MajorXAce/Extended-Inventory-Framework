/* Private tuning build only (EIF_HOLSTER_TUNING): the hip angle and offset from a file, re-read while playing.
 * holster-tuning-live.ini, see hsp_tuning_path. A change applies at the next stow of a drawn utility.
 * mode=native uses the game's own angle. A file without commit=yes, or with a bad value, is left unapplied. */
#ifndef EIF_HOLSTER_TUNING_INC
#define EIF_HOLSTER_TUNING_INC
static int hsp_tuning_value(const char* text,const char* key,float limit,float* out)
{
 const size_t n=strlen(key);const char* line=text;
 while(line){
  if(!strncmp(line,key,n)&&line[n]=='='){
   char* end=NULL;const float v=strtof(line+n+1,&end);
   if(end==line+n+1||!(v>=-limit&&v<=limit)||(*end&&*end!='\r'&&*end!='\n'))return 0;
   *out=v;return 1;
  }
  line=strchr(line,'\n');if(line)++line;
 }
 return 0;
}
static int hsp_tuning_apply(const char* text)
{
 static const char* const degrees[3]={"x_deg","y_deg","z_deg"};
 static const char* const offsets[3]={"x_offset","y_offset","z_offset"};
 float r[3],p[3];unsigned i,native;
 if(!strstr(text,"\ncommit=yes"))return 0;
 native=strstr(text,"\nmode=native")!=NULL;
 for(i=0;i<3;++i)if(!hsp_tuning_value(text,degrees[i],360.0f,&r[i])||!hsp_tuning_value(text,offsets[i],1.0f,&p[i]))return 0;
 memcpy(hsp_pose_rotation,r,sizeof r);memcpy(hsp_pose_position,p,sizeof p);hsp_pose_native=native;
 cand_log("HOLSTER tuning mode=%s rotation=%.1f,%.1f,%.1f offset=%.3f,%.3f,%.3f",native?"native":"euler",
  r[0],r[1],r[2],p[0],p[1],p[2]);
 return 1;
}
/* The game folder first (helldivers2.exe's own), then %LOCALAPPDATA%\USS-Reforged. 048 read only the second, and
 * the game never picked it up, so each failure is now logged with its Windows error. */
static int hsp_tuning_path(unsigned where,char* path,DWORD size)
{
 static const char name[]="holster-tuning-live.ini";DWORD n;char* slash;
 if(!where){
  n=GetModuleFileNameA(NULL,path,size);
  if(!n||n>=size||!(slash=strrchr(path,'\\')))return 0;
  slash[1]=0;
 }else{
  n=GetEnvironmentVariableA("LOCALAPPDATA",path,size);
  if(!n||n>=size||strcat_s(path,size,"\\USS-Reforged\\"))return 0;
 }
 return !strcat_s(path,size,name);
}
static void hsp_tuning_tick(void)
{
 static uint64_t next;static char last[2048];static unsigned reported;
 char path[MAX_PATH],text[sizeof last];DWORD got=0,error[2]={0,0};HANDLE file=INVALID_HANDLE_VALUE;
 unsigned where;const uint64_t now=GetTickCount64();
 if(now<next)return;
 next=now+1000;
 for(where=0;where<2;++where){
  if(!hsp_tuning_path(where,path,sizeof path)){error[where]=ERROR_BAD_PATHNAME;continue;}
  file=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,0,NULL);
  if(file!=INVALID_HANDLE_VALUE)break;
  error[where]=GetLastError();
 }
 if(file==INVALID_HANDLE_VALUE){
  if(!(reported&4u)){reported|=4u;cand_log("HOLSTER tuning no file: game_folder_error=%lu localappdata_error=%lu",error[0],error[1]);}
  return;
 }
 if(!(reported&(1u<<where))){reported|=1u<<where;cand_log("HOLSTER tuning reading from %s",where?"localappdata":"game_folder");}
 if(!ReadFile(file,text,sizeof text-1,&got,NULL))got=0;
 CloseHandle(file);text[got]=0;
 if(!got||!strcmp(text,last))return;
 strcpy_s(last,sizeof last,text);
 if(!hsp_tuning_apply(text))cand_log("HOLSTER tuning not applied: needs commit=yes and six in-range values");
}
#endif
