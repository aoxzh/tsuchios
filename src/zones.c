/* The 22 time zones the settings page can select. Order matches the
 * launcher: index 0 is Beijing / Shanghai. */
#include "tsuchi.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *zone_ids[]={
    "Asia/Shanghai","Asia/Hong_Kong","Asia/Taipei","Asia/Tokyo","Asia/Seoul",
    "Asia/Singapore","Asia/Bangkok","Asia/Kolkata","Asia/Dubai","Europe/Moscow",
    "Europe/Berlin","Europe/Paris","Europe/London","UTC","America/Sao_Paulo",
    "America/New_York","America/Chicago","America/Denver","America/Los_Angeles",
    "Pacific/Honolulu","Australia/Sydney","Pacific/Auckland",NULL};
static const char *zone_labels[]={
    "北京 / 上海","香港","台北","东京","首尔","新加坡","曼谷","印度","迪拜","莫斯科",
    "柏林","巴黎","伦敦","UTC","圣保罗","纽约","芝加哥","丹佛","洛杉矶","檀香山","悉尼","奥克兰"};

int zone_count(void){
    int n=0;
    while(zone_ids[n]) n++;
    return n;
}
const char *zone_id(int i){
    return i>=0&&i<zone_count()?zone_ids[i]:NULL;
}
const char *zone_label(int i){
    return i>=0&&i<zone_count()?zone_labels[i]:NULL;
}
int zone_index(const char *id){
    if(!id||!id[0]) return -1;
    for(int i=0;i<zone_count();i++) if(!strcmp(zone_ids[i],id)) return i;
    return -1;
}
int zone_picked(void){
    const char *e=getenv("TSUCHI_TZ");
    if(e&&*e) return zone_index(e);
    FILE *f=fopen("/data/timezone","r");
    if(!f) return -1;
    char z[96];
    if(!fgets(z,sizeof(z),f)){ fclose(f); return -1; }
    fclose(f);
    z[strcspn(z,"\r\n")]=0;
    return zone_index(z);
}
