/* Bounded WDS bind/start/settings/stop on ONE retained QRTR socket.
 * Wire fields checked against libqmi tag 1.34.0 qmi-service-wds.json.
 * No SIM, profile, provisioning, EFS, modem power or partition operations.
 * --selftest opens no sockets. --run APN performs one transient IPv4 trial.
 */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <linux/qrtr.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
static int fd=-1;
static unsigned txn;
static struct sockaddr_qrtr server;
static uint16_t le16(const unsigned char *p) {return p[0]|((uint16_t)p[1]<<8);}
static uint32_t le32(const unsigned char *p) {return p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static void put16(unsigned char *p,unsigned v) {p[0]=v;p[1]=v>>8;}
static void put32(unsigned char *p,uint32_t v) {p[0]=v;p[1]=v>>8;p[2]=v>>16;p[3]=v>>24;}
static size_t tlv(unsigned char *p,unsigned type,const void *v,size_t n) {p[0]=type;put16(p+1,n);memcpy(p+3,v,n);return n+3;}
static const unsigned char *get(const unsigned char *p,size_t n,unsigned type,size_t *size) {
 if(n<7 || le16(p+5)!=n-7) return NULL;
 for(size_t i=7;i+3<=n;) {size_t z=le16(p+i+1);if(i+3+z>n)return NULL;if(p[i]==type){*size=z;return p+i+3;}i+=3+z;}return NULL;
}
static int xchg(unsigned id,const unsigned char *payload,size_t plen,unsigned char *reply,size_t cap) {
 unsigned char req[512];unsigned t=++txn;
 if(plen>sizeof(req)-7)return -1;
 req[0]=0;put16(req+1,t);put16(req+3,id);put16(req+5,plen);if(plen)memcpy(req+7,payload,plen);
 if(sendto(fd,req,plen+7,0,(struct sockaddr *)&server,sizeof(server))!=(ssize_t)(plen+7)){perror("sendto");return -1;}
 for(unsigned i=0;i<30;i++) {
  struct pollfd p={fd,POLLIN,0};int rc=poll(&p,1,15000);if(rc<=0){printf("message=0x%04x timeout_or_poll_error=%d\n",id,rc);return -1;}
  struct sockaddr_qrtr from;socklen_t len=sizeof(from);ssize_t n=recvfrom(fd,reply,cap,0,(struct sockaddr *)&from,&len);
  if(n<7 || from.sq_node!=server.sq_node || from.sq_port!=server.sq_port || reply[0]!=2 || le16(reply+1)!=t || le16(reply+3)!=id)continue;
  size_t z=0;const unsigned char *result=get(reply,n,2,&z);if(!result||z!=4){puts("malformed QMI result");return -1;}
  printf("message=0x%04x result=%u error=%u\n",id,le16(result),le16(result+2));
  if(le16(result)){size_t q=0;const unsigned char *v=get(reply,n,0x10,&q);if(v&&q==2)printf("call_end_reason=%u\n",le16(v));v=get(reply,n,0x11,&q);if(v&&q==4)printf("verbose_call_end_type=%u reason=%d\n",le16(v),(int16_t)le16(v+2));return -1;}
  return n;
 }return -1;
}
static int lookup(void) {
 struct sockaddr_qrtr local={.sq_family=AF_QIPCRTR,.sq_node=0,.sq_port=0};socklen_t len=sizeof(local);
 fd=socket(AF_QIPCRTR,SOCK_DGRAM,0);if(fd<0){perror("socket");return -1;}
 if(getsockname(fd,(struct sockaddr *)&local,&len)){perror("getname");return -1;}
 local.sq_port=0;
 if(bind(fd,(struct sockaddr *)&local,sizeof(local)) || getsockname(fd,(struct sockaddr *)&local,&len)){perror("bind/getname");return -1;}
 struct sockaddr_qrtr ctrl={.sq_family=AF_QIPCRTR,.sq_node=local.sq_node,.sq_port=QRTR_PORT_CTRL};
 unsigned char req[20]={0};put32(req,10);put32(req+4,1);
 if(sendto(fd,req,sizeof(req),0,(struct sockaddr *)&ctrl,sizeof(ctrl))!=sizeof(req)){perror("lookup send");return -1;}
 for(unsigned i=0;i<100;i++) {
  struct pollfd p={fd,POLLIN,0};if(poll(&p,1,5000)<=0)return -1;
  unsigned char r[256];ssize_t n=recv(fd,r,sizeof(r),0);
  if(n>=20 && le32(r)==4 && le32(r+4)==1 && le32(r+12)==0 && le32(r+16)!=0) {
   server=(struct sockaddr_qrtr){.sq_family=AF_QIPCRTR,.sq_node=le32(r+12),.sq_port=le32(r+16)};
   printf("WDS endpoint=%u:%u local=%u:%u retained_socket=yes\n",server.sq_node,server.sq_port,local.sq_node,local.sq_port);return 0;
  }
 }return -1;
}
static void stats(const char *phase) {
 unsigned char p[32],r[4096],m[4];size_t z=0;put32(m,0x3ff);size_t n=tlv(p,1,m,4);
 int len=xchg(0x24,p,n,r,sizeof(r));printf("WDS_STATS phase=%s",phase);
 if(len>0)for(unsigned t=0x10;t<=0x1e;t++){const unsigned char *v=get(r,len,t,&z);if(v&&(z==4||z==8)){unsigned long long a=le32(v);if(z==8)a|=(unsigned long long)le32(v+4)<<32;printf(" tlv%02x=%llu",t,a);}}
 puts("");
}
static void capability(void) {
 unsigned char r[4096];size_t z=0;int n=xchg(0x22,NULL,0,r,sizeof(r));const unsigned char *v=n>0?get(r,n,1,&z):NULL;if(v&&z)printf("WDS_CONNECTION_STATUS=%u\n",v[0]);
 n=xchg(0x23,NULL,0,r,sizeof(r));v=n>0?get(r,n,1,&z):NULL;if(v&&z==16)printf("WDS_CHANNEL_RATES tx=%u rx=%u max_tx=%u max_rx=%u\n",le32(v),le32(v+4),le32(v+8),le32(v+12));
 n=xchg(0x37,NULL,0,r,sizeof(r));v=n>0?get(r,n,1,&z):NULL;if(v&&z)printf("WDS_BEARER_TECH=%u\n",v[0]);
}
static void ipv4(char *out,uint32_t v) {sprintf(out,"%u.%u.%u.%u",v>>24,(v>>16)&255,(v>>8)&255,v&255);}
static int command(const char *c) {printf("exec: %s\n",c);fflush(stdout);int r=system(c);printf("command_status=%d\n",r);return r;}
static int selftest(void) {
 unsigned char p[32]={2,1,0,0x20,0,7,0,2,4,0,0,0,0,0};size_t n=0;
 const unsigned char *v=get(p,14,2,&n);if(!v||n!=4||le16(v)!=0)return 1;
 p[9]=30;if(get(p,14,2,&n))return 2;
 unsigned char b[8];put32(b,0x01020304);if(le32(b)!=0x01020304)return 3;
 char ip[16];ipv4(ip,0x0a010203);if(strcmp(ip,"10.1.2.3"))return 4;
 puts("PASS: strict TLV bounds, uint16 lengths, little-endian integers and IPv4 conversion; no sockets opened");return 0;
}
int main(int argc,char **argv) {
 setvbuf(stdout,NULL,_IOLBF,0);
 if(argc==2&&!strcmp(argv[1],"--selftest"))return selftest();
 if(argc!=3||strcmp(argv[1],"--run")||strlen(argv[2])>100){fprintf(stderr,"usage: %s --selftest | --run APN\n",argv[0]);return 2;}
 alarm(100);if(lookup())return 3;
 unsigned char p[256],r[4096],ep[8]={4,0,0,0,0,0,0,0},mux=1;size_t n=0;
 n+=tlv(p+n,0x10,ep,8);n+=tlv(p+n,0x11,&mux,1);
 if(xchg(0xa2,p,n,r,sizeof(r))<0){close(fd);return 4;}
 unsigned char family=4;n=0;n+=tlv(p+n,0x14,argv[2],strlen(argv[2]));n+=tlv(p+n,0x19,&family,1);
 int len=xchg(0x20,p,n,r,sizeof(r));if(len<0){close(fd);return 5;}
 size_t z=0;const unsigned char *v=get(r,len,1,&z);if(!v||z!=4){close(fd);return 6;}
 uint32_t handle=le32(v);printf("packet_data_handle=%u apn=%s\n",handle,argv[2]);
 unsigned char mask[4];put32(mask,(1<<4)|(1<<8)|(1<<9)|(1<<13));n=tlv(p,0x10,mask,4);
 len=xchg(0x2d,p,n,r,sizeof(r));int ping_status=-1;char ip[16]={0},gw[16]={0},netmask[16]={0},dns[16]={0};unsigned prefix=0,mtu=0;
 if(len>0) {
  uint32_t addr=0,maskval=0;v=get(r,len,0x1e,&z);if(v&&z==4){addr=le32(v);ipv4(ip,addr);}
  v=get(r,len,0x20,&z);if(v&&z==4)ipv4(gw,le32(v));
  v=get(r,len,0x21,&z);if(v&&z==4){maskval=le32(v);ipv4(netmask,maskval);while(maskval&0x80000000U){prefix++;maskval<<=1;}}
  v=get(r,len,0x15,&z);if(v&&z==4)ipv4(dns,le32(v));
  v=get(r,len,0x29,&z);if(v&&z==4)mtu=le32(v);
  printf("ipv4=%s prefix=%u gateway=%s netmask=%s dns=%s mtu=%u\n",ip,prefix,gw,netmask,dns,mtu);
  if(addr&&prefix&&prefix<=32) {
   char cmd[256];snprintf(cmd,sizeof(cmd),"ip addr add %s/%u dev rmnet_data0",ip,prefix);int ar=command(cmd);
   if(!ar) {
    command("ip link set rmnet_data0 up");int rr=command("ip route add default dev rmnet_data0 metric 700");
    command("ip -4 addr show dev rmnet_data0; ip -4 route; cat /sys/class/net/rmnet_data0/statistics/rx_packets /sys/class/net/rmnet_data0/statistics/tx_packets");
    capability(); stats("before"); command("/tmp/wayne-rx-counters before");
    ping_status=command("/tmp/wayne-dl-traffic"); stats("after"); capability();
    command("cat /sys/class/net/rmnet_data0/statistics/rx_packets /sys/class/net/rmnet_data0/statistics/tx_packets");
    command("/tmp/wayne-rx-counters after");
    if(!rr)command("ip route del default dev rmnet_data0 metric 700");
    snprintf(cmd,sizeof(cmd),"ip addr del %s/%u dev rmnet_data0",ip,prefix);command(cmd);
   }
  }
 }
 unsigned char h[4];put32(h,handle);n=tlv(p,1,h,4);int stopped=xchg(0x21,p,n,r,sizeof(r));printf("stop_confirmed=%s ping_status=%d\n",stopped>0?"yes":"no",ping_status);
 close(fd);return ping_status==0?0:7;
}