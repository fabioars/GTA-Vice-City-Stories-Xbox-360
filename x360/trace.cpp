// Writes the GPU calls of chosen frames to a file, the same on either byte order; x360/replay.cpp draws them. Development only.
#include <pthread.h>
#include "../rt/rt.h"
#include "xsdk/gpu.h"
#include "xsdk/present.h"
#include <sys/mman.h>
static FILE*F; static bool on=true; static u32 sa,sn,vs=~0u,ps_=~0u; static u32 g_next=0x60000000;
static void w(u32 v){u8 b[4]={(u8)v,(u8)(v>>8),(u8)(v>>16),(u8)(v>>24)};fwrite(b,1,4,F);}
static void wf(float f){w(F2U(f));}
extern std::string g_shots; extern double g_shot_every; static int g_frames;
#define DO(c) if(on){w(c);
extern "C"{
void xsdk_gpu_set_resolve_clears(bool,bool){} void xsdk_gpu_set_blend_constants(const float c[4]){DO(17)for(int i=0;i<4;i++)wf(c[i]);}}
void xsdk_log_write(const char*,...){} NTSTATUS xsdk_gpu_open(void){F=fopen((g_shots+"/trace.bin").c_str(),"wb");return 0;}
NTSTATUS xsdk_present_open(XsdkDisplayMode,u32,u32,u32*W,u32*h){*W=1280;*h=720;return 0;} NTSTATUS xsdk_present_begin(u32*a,u32){*a=1;return 0;} void xsdk_present_end(void){}
u32 xsdk_gpu_fence(void){return 1;} NTSTATUS xsdk_gpu_wait(u32,u32){return 0;}
volatile u32*xsdk_gpu_alloc(u32 n){void*p=mmap((void*)g_next,n,3,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);if(p==MAP_FAILED)return 0;g_next+=(n+65535)&~65535;return (volatile u32*)p;} u32 xsdk_gpu_address(volatile const u32*m){return (u32)(uintptr_t)m;} void xsdk_gpu_invalidate(u32,u32){}
void xsdk_gpu_set_target(u32,u32){DO(1)}}
void xsdk_gpu_resolve(u32,u32,u32,u32){DO(2)fflush(F);} g_frames++; static double nx=0;static u64 t0=plat_ns();double t=(plat_ns()-t0)/1e9;on=t>=nx;if(on)nx=t+g_shot_every;}
NTSTATUS xsdk_shader_load(XsdkShader*s,const u32*,u32){static int n;s->address=n++;return 0;} NTSTATUS xsdk_shader_set_vertex_layout(XsdkShader*,const XsdkVertexElement*,u32,const u32*){return 0;}
void xsdk_gpu_set_shaders(const XsdkShader*v,const XsdkShader*p){DO(3)w(v->address);w(p->address);}}
void xsdk_gpu_set_vertex_constants(u32 f,const float*v,u32 n){DO(4)w(f);w(n);for(u32 i=0;i<n*4;i++)wf(v[i]);}} void xsdk_gpu_set_pixel_constants(u32 f,const float*v,u32 n){if(f<200){DO(16)w(f);w(n);for(u32 i=0;i<n*4;i++)wf(v[i]);}}}
void xsdk_gpu_set_vertices(u32,u32 a,u32 n){DO(5)w(n);for(u32 i=0;i<n;i+=4)w(*(u32*)(uintptr_t)(a+i));}}
void xsdk_gpu_set_scissor(u32 x,u32 y,u32 W,u32 h){DO(6)w(x);w(y);w(W);w(h);}} void xsdk_gpu_set_viewport(float x,float y,float W,float h,float a,float b){DO(7)wf(x);wf(y);wf(W);wf(h);wf(a);wf(b);}}
static XsdkBlend B[4096]; void xsdk_gpu_blend_state(XsdkBlendState*s,const XsdkBlend*b){static int n;n=(n+1)%4096;B[n]=*b;s->blend_control=n;}
void xsdk_gpu_set_blend(const XsdkBlendState*s){const XsdkBlend&b=B[s->blend_control];DO(8)w(b.color_source);w(b.color_dest);w(b.color_op);w(b.alpha_source);w(b.alpha_dest);w(b.write_mask);}}
void xsdk_gpu_depth_stencil_state(XsdkDepthStencilState*s,const XsdkDepthStencil*d){s->depth_control=d->depth_test|d->depth_write<<1|d->depth_compare<<4|d->stencil_test<<8|d->stencil_compare<<9|d->stencil_fail<<12|d->stencil_depth_fail<<15|d->stencil_pass<<18;s->stencil_ref_mask=d->stencil_reference|d->stencil_read_mask<<8|d->stencil_write_mask<<16;} void xsdk_gpu_set_depth_stencil(const XsdkDepthStencilState*s){DO(9)w(s->depth_control);w(s->stencil_ref_mask);}}
void xsdk_gpu_raster_state(XsdkRasterState*s,const XsdkRaster*r){s->mode_control=r->cull|r->front_clockwise<<4;} void xsdk_gpu_set_raster(const XsdkRasterState*s){DO(10)w(s->mode_control);}}
NTSTATUS xsdk_texture_init(XsdkTexture*t,u32 f,u32 W,u32 h,u32 l,bool){memset(t,0,sizeof*t);t->format=f;t->width=W;t->height=h;t->levels=l;t->size_bytes=W*h*4+4096;return 0;}
void xsdk_texture_attach(XsdkTexture*t,volatile u32*m){t->address=(u32)(uintptr_t)m;w(11);w(t->address);w(t->format);w(t->width);w(t->height);w(t->levels);}
void xsdk_texture_upload(XsdkTexture*t,u32 l,const void*d,u32 row){bool bc=t->format==XSDK_FORMAT_DXT1||t->format==XSDK_FORMAT_DXT3||t->format==XSDK_FORMAT_DXT5;u32 n=row*(bc?((t->height>>l)+3)/4:t->height>>l);w(12);w(t->address);w(l);w(row);w(n);if(t->format==XSDK_FORMAT_A8R8G8B8)for(u32 i=0;i<n/4;i++)w(((u32*)d)[i]);else for(u32 i=0;i<n/2;i++){u16 v=((u16*)d)[i];u8 b[2]={(u8)v,(u8)(v>>8)};fwrite(b,1,2,F);}}
void xsdk_gpu_resolve_texture(const XsdkTexture*t,u32){w(13);w(t->address);}
void xsdk_texture_sampler_state(XsdkSamplerState*s,const XsdkSampler*p){s->fetch[0]=p->mag_filter|p->min_filter<<1|p->mip_filter<<2|p->address_u<<4|p->address_v<<8|p->level_count<<12;}
void xsdk_gpu_set_texture(u32,const XsdkTexture*t,const XsdkSamplerState*s){DO(14)w(t->address);w(s->fetch[0]);}}
void xsdk_gpu_draw(u32 p,u32 n){DO(15)w(p);w(n);}} void xsdk_gpu_draw_indexed(u32,u32,u32,bool){}
}
