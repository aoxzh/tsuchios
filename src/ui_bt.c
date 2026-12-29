/* Bluetooth page and the best-effort PIN/confirmation-code flow. Device
 * work stays in bt.c; this file owns the list, status and input hand-off. */
#include "tsuchi.h"
#include "ui_internal.h"
#include <stdio.h>
#include <string.h>

void ui_draw_bt(App*a){
    Pal p=ui_pal(a);
    char sub[128];
    if(!device_profile()->has_bt && !a->bt_ready){
        snprintf(sub,sizeof(sub),"%s","无内置蓝牙");
    } else if(a->bt_scanning) snprintf(sub,sizeof(sub),"%s","正在启动/扫描…");
    else if(a->bt_note[0]) snprintf(sub,sizeof(sub),"%s",a->bt_note);
    else if(!a->bt_ready) snprintf(sub,sizeof(sub),"%s","按 Y 扫描");
    else snprintf(sub,sizeof(sub),"%s",a->bt_powered?"已就绪 · Y 扫描":"已关闭 · START 开启");
    ui_page_header(a,p,"蓝牙",sub);
    if(a->bt_count==0){
        const char *msg = (!device_profile()->has_bt && !a->bt_ready)
            ? "此机型未内置蓝牙模块"
            : (a->bt_scanning?"正在扫描附近的蓝牙设备…":"按 Y 扫描；配对过的设备会留在这里");
        draw_text_center(a,360,300,20,p.dim,msg);
    }
    int start=0; if(a->bt_sel>5)start=a->bt_sel-5; if(start>a->bt_count-7)start=a->bt_count-7; if(start<0)start=0;
    for(int j=0;j<7;j++){
        int i=start+j; if(i>=a->bt_count)break;
        int y=144+j*62; int sel=(i==a->bt_sel);
        if(sel) ui_sel_row(a,28,y,664,54);
        draw_text(a,52,y+6,21,sel?p.text:p.dim,a->bt_name[i]);
        char b[80];
        snprintf(b,sizeof(b),"%s%s",a->bt_mac[i],
                 a->bt_connected[i]?tr(" · 已连接"):(a->bt_paired[i]?tr(" · 已配对"):tr(" · 新设备")));
        draw_text(a,52,y+32,14,a->bt_connected[i]?p.accent:p.dim,b);
    }
    if(bt_busy()) draw_text_center(a,360,624,14,p.dim,tr("正在处理…"));
    draw_text_center(a,360,598,14,p.dim,tr("需要 PIN/确认码时按 SELECT 输入"));
    ui_scrollbar(a,144,434,7,a->bt_count,a->bt_sel);
    static const char *hk[]={"A","X","Y","START","B"};
    static const char *hl[]={"连接","断开","扫描","开关","返回"};
    ui_footer_hints(a,p,664,hk,hl,5);
}
void ui_bt_connect_pin(App*a){
    int rc=bt_pair_pin(a,a->wifi_pass);
    if(rc!=0) ui_show_toast(a,"请稍候…");
    a->wifi_pass_len=0; a->wifi_pass[0]=0;
    a->screen=SCR_BT; a->dirty=1;
}
