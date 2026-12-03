#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include "msm_ipa.h"
int main(int argc,char **argv){
 if(argc==2 && !strcmp(argv[1],"--selftest")){printf("ABI pointer=%zu query=%zu ext=%zu ioctl=%#lx\n",sizeof(void *),sizeof(struct ipa_ioc_query_intf),sizeof(struct ipa_ioc_ext_intf_prop),(unsigned long)IPA_IOC_QUERY_INTF);return 0;}
 int fd=open("/dev/ipa",O_RDONLY);if(fd<0){perror("open ipa");return 1;}

 if(argc==2 && !strcmp(argv[1],"--dump")){int r=ioctl(fd,IPA_IOC_DUMP,0);printf("IPA_DUMP rc=%d errno=%d\n",r,r<0?errno:0);close(fd);return r?1:0;}
 struct {const char *name;enum ipa_client_type c;} eps[]={
 {"APPS_LAN_WAN_PROD",IPA_CLIENT_APPS_LAN_WAN_PROD},{"APPS_LAN_CONS",IPA_CLIENT_APPS_LAN_CONS},
 {"APPS_WAN_CONS",IPA_CLIENT_APPS_WAN_CONS},{"Q6_LAN_CONS",IPA_CLIENT_Q6_LAN_CONS},{"Q6_WAN_CONS",IPA_CLIENT_Q6_WAN_CONS},{"Q6_LAN_PROD",IPA_CLIENT_Q6_LAN_PROD}};
 for(unsigned i=0;i<sizeof(eps)/sizeof(eps[0]);i++)printf("EP name=%s client=%u pipe=%d\n",eps[i].name,eps[i].c,ioctl(fd,IPA_IOC_QUERY_EP_MAPPING,(unsigned long)eps[i].c));
 const char *names[]={"ipa_dflt_rt","ipa_dflt_wan_rt"};
 for(unsigned ip=0;ip<2;ip++)for(unsigned j=0;j<2;j++){struct ipa_ioc_get_rt_tbl_indx t={.ip=ip};strcpy(t.name,names[j]);int r=ioctl(fd,IPA_IOC_QUERY_RT_TBL_INDEX,&t);printf("RT ip=%u name=%s rc=%d errno=%d index=%u\n",ip,t.name,r,r<0?errno:0,t.idx);}
 struct ipa_ioc_query_intf q={0};strcpy(q.name,"rmnet_data0");int r=ioctl(fd,IPA_IOC_QUERY_INTF,&q);
 printf("IPA_INTF_QUERY rc=%d errno=%d tx=%u rx=%u ext=%u exception_client=%u\n",r,r<0?errno:0,q.num_tx_props,q.num_rx_props,q.num_ext_props,q.excp_pipe);
 if(!r && q.num_ext_props>0 && q.num_ext_props<100){
  struct ipa_ioc_query_intf_ext_props *x=calloc(1,sizeof(*x)+q.num_ext_props*sizeof(x->ext[0]));strcpy(x->name,q.name);x->num_ext_props=q.num_ext_props;
  r=ioctl(fd,IPA_IOC_QUERY_INTF_EXT_PROPS,x);printf("IPA_EXT_QUERY rc=%d errno=%d\n",r,r<0?errno:0);
  if(!r)for(unsigned i=0;i<q.num_ext_props;i++){struct ipa_ioc_ext_intf_prop *e=&x->ext[i];printf("rule=%u ip=%u mux=%u action=%u rt=%u bitmap=%x meta_present=%u meta_off=%d meta_mask=%08x meta_val=%08x\n",i,e->ip,e->mux_id,e->action,e->rt_tbl_idx,e->eq_attrib.rule_eq_bitmap,e->eq_attrib.metadata_meq32_present,e->eq_attrib.metadata_meq32.offset,e->eq_attrib.metadata_meq32.mask,e->eq_attrib.metadata_meq32.value);}free(x);
 }
 close(fd);return 0;
}