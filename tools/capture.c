#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <stdlib.h>

#define W 720
#define H 720
#define CAPSZ (W*H*4)

struct disp_rect { int x, y; unsigned int width, height; };
struct disp_rectsz { unsigned int width, height; };
struct disp_s_frame2 {
    unsigned int format;
    struct disp_rectsz size[3];
    struct disp_rect crop;
    int fd;
};
struct disp_capture_info2 {
    struct disp_rect window;
    struct disp_s_frame2 out_frame;
};
struct ion_allocation_data { size_t len, align; unsigned int heap_id_mask, flags; int handle; };
struct ion_fd_data { int handle, fd; };
#define ION_IOC_ALLOC _IOWR('I', 0, struct ion_allocation_data)
#define ION_IOC_SHARE _IOWR('I', 4, struct ion_fd_data)

static void write_bmp(const char *path, const unsigned char *px, int w, int h){
    FILE *f=fopen(path,"wb"); if(!f){perror("bmp");return;}
    int row=(w*3+3)&~3; unsigned char hdr[54]={0};
    int filesize=54+row*h;
    hdr[0]='B';hdr[1]='M'; *(int*)(hdr+2)=filesize; *(int*)(hdr+10)=54;
    *(int*)(hdr+14)=40; *(int*)(hdr+18)=w; *(int*)(hdr+22)=h;
    *(short*)(hdr+26)=1; *(short*)(hdr+28)=24; *(int*)(hdr+34)=row*h;
    fwrite(hdr,1,54,f);
    unsigned char *line=calloc(1,row);
    for(int y=h-1;y>=0;y--){
        const unsigned char *s=px+(size_t)y*w*4;
        for(int x=0;x<w;x++){ line[x*3+0]=s[x*4+0]; line[x*3+1]=s[x*4+1]; line[x*3+2]=s[x*4+2]; }
        fwrite(line,1,row,f);
    }
    free(line); fclose(f);
    printf("wrote %s\n",path);
}

int main(int argc,char**argv){
    const char *out = argc>1?argv[1]:"/tmp/cap.bmp";
    int dfd=open("/dev/disp",O_RDWR); if(dfd<0){perror("disp");return 1;}
    int ifd=open("/dev/ion",O_RDWR); if(ifd<0){perror("ion");return 1;}
    struct ion_allocation_data a; memset(&a,0,sizeof(a));
    a.len=CAPSZ; a.align=4096; a.heap_id_mask=1; a.flags=3; a.handle=-1;
    if(ioctl(ifd,ION_IOC_ALLOC,&a)){perror("alloc");return 1;}
    struct ion_fd_data f; f.handle=a.handle; f.fd=-1;
    if(ioctl(ifd,ION_IOC_SHARE,&f)){perror("share");return 1;}
    close(ifd);
    unsigned char *px=mmap(0,CAPSZ,PROT_READ|PROT_WRITE,MAP_SHARED,f.fd,0);
    if(px==MAP_FAILED){perror("mmap");return 1;}
    memset(px,0xCC,CAPSZ);

    unsigned long args[4];
    args[0]=0;args[1]=0;args[2]=0;args[3]=0;
    errno=0; long r=ioctl(dfd,0x140,args); printf("CAPTURE_START ret=%ld errno=%d\n",r,errno);

    struct disp_capture_info2 info; memset(&info,0,sizeof(info));
    info.window.x=0; info.window.y=0; info.window.width=W; info.window.height=H;
    info.out_frame.format=0; /* ARGB8888 */
    info.out_frame.size[0].width=W; info.out_frame.size[0].height=H;
    info.out_frame.crop.x=0; info.out_frame.crop.y=0; info.out_frame.crop.width=W; info.out_frame.crop.height=H;
    info.out_frame.fd=f.fd;
    args[0]=0;args[1]=(unsigned long)&info;args[2]=0;args[3]=0;
    errno=0; r=ioctl(dfd,0x143,args); printf("CAPTURE_COMMIT2 ret=%ld errno=%d\n",r,errno);
    usleep(150000);
    args[0]=0;args[1]=0;args[2]=0;args[3]=0;
    errno=0; r=ioctl(dfd,0x144,args); printf("CAPTURE_QUERY ret=%ld errno=%d\n",r,errno);
    args[0]=0;args[1]=0;args[2]=0;args[3]=0;
    errno=0; r=ioctl(dfd,0x141,args); printf("CAPTURE_STOP ret=%ld errno=%d\n",r,errno);
    /* dump first pixels */
    printf("px: %08x %08x %08x %08x\n", ((unsigned*)px)[0],((unsigned*)px)[1],((unsigned*)px)[W],((unsigned*)px)[W+1]);
    write_bmp(out,px,W,H);
    munmap(px,CAPSZ);
    return 0;
}
