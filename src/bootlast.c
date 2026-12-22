/* Optional boot into the last played ROM, the GarlicOS / MinUI habit.
 * Off by default: the launcher still comes up in about two seconds.
 * The claim file lives on tmpfs, so a reboot can offer the game once and
 * a frontend restart after the game does not launch it again. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

int boot_last_on(int value){
    return value==1;
}

int boot_last_claim(const char *flag){
    if(!flag||!flag[0]||strchr(flag,'\n')||strstr(flag,"..")) return 0;
    if(access(flag,F_OK)==0) return 0;
    FILE *f=fopen(flag,"w");
    if(!f) return 0;
    if(fputs("1\n",f)<0){ fclose(f); return 0; }
    if(fclose(f)!=0) return 0;
    return 1;
}

int boot_last_pick(const char *history, const char *hidden, char *out, int cap){
    if(!history||!history[0]||!out||cap<=1) return -1;
    out[0]=0;
    FILE *f=fopen(history,"r");
    if(!f) return 1;
    char line[600];
    while(fgets(line,sizeof(line),f)){
        line[strcspn(line,"\r\n")]=0;
        if(!line[0]||line[0]=='#') continue;
        if(strstr(line,"..")) continue;
        if(hidden&&hidden[0]&&hidden_has(hidden,line)) continue;
        if(access(line,R_OK)!=0) continue;
        size_t n=strlen(line);
        if((int)n>=cap){ fclose(f); return -1; }
        memcpy(out,line,n+1);
        fclose(f);
        return 0;
    }
    fclose(f);
    return 1;
}
