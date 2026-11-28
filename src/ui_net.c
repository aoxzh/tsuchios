/* Wi-Fi network list and connect flow. The radio backend lives in wifi.c;
 * this file owns the page state and the user-visible retry messages. */
#include "tsuchi.h"
#include "ui_internal.h"
#include <stdio.h>
#include <string.h>

void ui_net_scan(App*a){
    a->net_count=0; a->net_sel=0;
    /* BaseOS owns the radio but not the credentials; wifi.c picks the backend
     * (wpa_supplicant on BaseOS, nmcli on stock firmware). */
    if(wifi_backend()==0){ ui_show_toast(a,"没有找到 WiFi 管理进程"); a->dirty=1; return; }
    ui_show_toast(a,"正在扫描 WiFi…");
    if(a->disp_ok){ ui_render(a); disp_present(a); }
    int n=wifi_scan(a,a->net_ssid,a->net_signal,a->net_sec,20);
    a->net_count=n>0?n:0;
    if(n<0) ui_show_toast(a,"WiFi 还没就绪，请稍后再试");
    else if(n==0) ui_show_toast(a,"没有扫描到网络");
}
static int net_try(App*a){
    if(a->net_count<=0)return -1;
    return wifi_connect_saved(a,a->net_ssid[a->net_sel])==0?0:-1;
}
static void net_open_pass(App*a){
    if(a->net_count<=0)return;
    a->pass_kind=0;
    snprintf(a->wifi_target,sizeof(a->wifi_target),"%s",a->net_ssid[a->net_sel]);
    a->wifi_pass_len=0; a->wifi_pass[0]=0;
    a->wifi_pass_key=0; a->wifi_pass_shift=0; a->wifi_pass_sym=0;
    a->screen=SCR_WIFIPASS; a->dirty=1;
}
void ui_net_connect(App*a){
    if(a->net_count<=0)return;
    if(net_try(a)==0){ ui_show_toast(a,tr("已连接 %s"),a->net_ssid[a->net_sel]); wifi_read_ssid(a); }
    else if(a->net_sec[a->net_sel]) net_open_pass(a);
    else ui_show_toast(a,"连接失败，请检查网络");
    a->dirty=1;
}
void ui_draw_net(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    char sub[128];
    if(a->wifi){
        snprintf(sub,sizeof(sub),"%s%s%s",a->wifi_ssid[0]?a->wifi_ssid:tr("已连接"),
                 a->wifi_ip[0]?" · ":"",a->wifi_ip);
    } else snprintf(sub,sizeof(sub),"%s","未连接");
    ui_page_header(a,p,"网络",sub);
    if(a->net_count==0) draw_text_center(a,360,300,20,p.dim,
        wifi_backend()==0?"没有找到 WiFi 管理进程":"按 Y 扫描 WiFi 网络");
    int start=0; if(a->net_sel>5)start=a->net_sel-5; if(start>a->net_count-7)start=a->net_count-7; if(start<0)start=0;
    for(int j=0;j<7;j++){
        int i=start+j; if(i>=a->net_count)break;
        int y=130+j*66; int sel=(i==a->net_sel);
        if(sel) ui_sel_row(a,28,y,664,56);
        draw_text(a,52,y+7,22,sel?p.text:p.dim,a->net_ssid[i]);
        char b[80];
        snprintf(b,sizeof(b),tr("信号 %d%%  %s%s"),a->net_signal[i],a->net_sec[i]?tr("加密"):tr("开放"),
                 (!strcmp(a->net_ssid[i],a->wifi_ssid)&&a->wifi)?tr("  · 已连接"):"");
        draw_text(a,52,y+34,14,p.dim,b);
    }
    ui_scrollbar(a,130,462,7,a->net_count,a->net_sel);
    draw_text_center(a,360,660,16,p.dim,
        a->net_count>7?"A 连接   ↑↓ 选择   Y 扫描   B 返回":"A 连接   Y 扫描   B 返回");
}
