// replay <trace.bin> <folder>: draws x360/trace.cpp's file with the host's stand-in for the GPU. Development only.
#include <pthread.h>
#include "../rt/rt.h"
#include <stdarg.h>
#include "xsdk/gpu.h"
#include "xsdk/present.h"
#include "default_shaders.h"
#include <map>
#include <stdlib.h>
u64 plat_ns(){static u64 t;return t+=1000000000ull;} std::string g_shots;double g_shot_every=0;std::string g_root;bool gfx_open(u32*,u32*){return true;}
void logf_(const char*f,...){va_list a;va_start(a,f);vprintf(f,a);puts("");va_end(a);} void fatal(const char*f,...){va_list a;va_start(a,f);vprintf(f,a);puts("");exit(1);}
static FILE*F;static u32 r(){u32 v;if(fread(&v,1,4,F)!=4)exit(0);return v;} static float rf(){return U2F(r());}
int main(int,char**av){
    F=fopen(av[1],"rb");g_shots=av[2];XsdkShader S[8];u32 z;xsdk_present_begin(&z,0);xsdk_gpu_set_target(1280,720);xsdk_gpu_set_resolve_clears(false,false);
    static const XsdkBuiltShader*const B[8]={&vc_vert,&vcs_vert,&vcl_vert,&vck_vert,&vc_frag,&vcd_frag,&vd_vert,&vd_frag}; for(int i=0;i<8;i++)xsdk_shader_load(&S[i],B[i]->container,B[i]->container_bytes);      // as gfx_open loads them
    {XsdkVertexElement e[3]={};static const u32 us[3]={XSDK_USAGE_POSITION,XSDK_USAGE_COLOR,XSDK_USAGE_TEXCOORD},ff[3]={XSDK_VERTEX_FLOAT3,XSDK_VERTEX_UBYTE4N,XSDK_VERTEX_FLOAT2},of[3]={0,12,16},sd[1]={24};for(int n=0;n<3;n++){e[n].usage=us[n];e[n].format=ff[n];e[n].offset_bytes=of[n];}xsdk_shader_set_vertex_layout(&S[0],e,3,sd);xsdk_shader_set_vertex_layout(&S[6],e,3,sd);
    static const u32 f2[3]={XSDK_VERTEX_SHORT4,XSDK_VERTEX_UBYTE4N,XSDK_VERTEX_USHORT2},o2[3]={0,8,12},s2[1]={16};for(int n=0;n<3;n++)e[n].format=f2[n],e[n].offset_bytes=o2[n];xsdk_shader_set_vertex_layout(&S[1],e,3,s2);}
    {XsdkVertexElement q[5]={};static const u32 u5[5]={XSDK_USAGE_POSITION,XSDK_USAGE_TEXCOORD,XSDK_USAGE_TEXCOORD,XSDK_USAGE_TEXCOORD,XSDK_USAGE_TEXCOORD},f5[5]={XSDK_VERTEX_SHORT4,XSDK_VERTEX_USHORT2,XSDK_VERTEX_BYTE4N,XSDK_VERTEX_UBYTE4N,XSDK_VERTEX_UBYTE4N},o5[5]={0,12,8,16,20},sl[1]={16},sk[1]={24};for(int n=0;n<5;n++)q[n].usage=u5[n],q[n].usage_index=n?n-1:0,q[n].format=f5[n],q[n].offset_bytes=o5[n];xsdk_shader_set_vertex_layout(&S[2],q,3,sl);xsdk_shader_set_vertex_layout(&S[3],q,5,sk);}
    static std::map<u32,XsdkTexture> T; static u8*vb=(u8*)malloc(8<<20); static std::vector<u8> d;
    extern void*low(u32); u32*lo=(u32*)xsdk_gpu_alloc(8<<20);
    for(;;){u32 k=r();switch(k){case 1:xsdk_gpu_set_target(1280,720);break;case 2:xsdk_gpu_resolve(0,0,0,0);break;case 3:{u32 v=r(),p=r();xsdk_gpu_set_shaders(&S[v],&S[p]);break;}
    case 4:{u32 f=r(),n=r();std::vector<float>v(n*4);for(auto&x:v)x=rf();xsdk_gpu_set_vertex_constants(f,v.data(),n);break;} case 5:{u32 n=r();if(n>8<<20)fatal("vb");fread(lo,1,n,F);xsdk_gpu_set_vertices(0,(u32)(uintptr_t)lo,n);break;}
    case 6:{u32 x=r(),y=r(),w=r(),h=r();xsdk_gpu_set_scissor(x,y,w,h);break;} case 7:{float q[6];for(float&x:q)x=rf();xsdk_gpu_set_viewport(q[0],q[1],q[2],q[3],q[4],q[5]);break;}
    case 8:{XsdkBlend b={};b.color_source=r();b.color_dest=r();b.color_op=r();b.alpha_source=r();b.alpha_dest=r();b.write_mask=r();XsdkBlendState s;xsdk_gpu_blend_state(&s,&b);xsdk_gpu_set_blend(&s);break;} case 17:{float q[4];for(float&x:q)x=rf();xsdk_gpu_set_blend_constants(q);break;} case 9:{u32 v=r(),q=r();XsdkDepthStencil d={};d.depth_test=v&1;d.depth_write=v>>1&1;d.depth_compare=v>>4&7;d.stencil_test=v>>8&1;d.stencil_compare=v>>9&7;d.stencil_fail=v>>12&7;d.stencil_depth_fail=v>>15&7;d.stencil_pass=v>>18&7;d.stencil_reference=q;d.stencil_read_mask=q>>8;d.stencil_write_mask=q>>16;XsdkDepthStencilState s={};xsdk_gpu_depth_stencil_state(&s,&d);xsdk_gpu_set_depth_stencil(&s);break;} case 10:{XsdkRasterState s={};s.mode_control=r();xsdk_gpu_set_raster(&s);break;}
    case 11:{u32 a=r(),f=r(),w=r(),h=r(),l=r();XsdkTexture&t=T[a];xsdk_texture_init(&t,f,w,h,l,true);xsdk_texture_attach(&t,(volatile u32*)(uintptr_t)a);break;} case 12:{u32 a=r(),l=r(),row=r(),n=r();d.resize(n);fread(d.data(),1,n,F);xsdk_texture_upload(&T[a],l,d.data(),row);break;} case 13:xsdk_gpu_resolve_texture(&T[r()],0);break;
    case 14:{u32 a=r();XsdkSamplerState s={};s.fetch[0]=r();xsdk_gpu_set_texture(0,&T[a],&s);break;} case 15:{u32 p=r(),n=r();xsdk_gpu_draw(p,n);break;} case 16:{u32 f=r(),n=r();std::vector<float>v(n*4);for(auto&x:v)x=rf();xsdk_gpu_set_pixel_constants(f,v.data(),n);break;} default:fatal("command %u",k);}}
}
