// Host stand-in for the part of xsdk's GPU layer gl360.cpp uses, over OpenGL 4.5 (OSMesa). Development only.
#define GL_GLEXT_PROTOTYPES
#include <unistd.h>
#include <string.h>
#include <GL/osmesa.h>
#include <GL/glext.h>
#include <pthread.h>
#include "../rt/rt.h"
#include "xsdk/gpu.h"
#include "xsdk/present.h"
#include "default_shaders.h"
#include <map>
#include <algorithm>
#include <sys/mman.h>
extern std::string g_shots; extern double g_shot_every;
static const int W_=getenv("RESW")?atoi(getenv("RESW")):1280,H_=W_*9/16; static std::vector<u8> g_fb(W_*H_*4); static OSMesaContext g_c; static GLuint g_ubov,g_ubop,g_vb,g_ib,g_vao; static float g_vc[256*4],g_pc[256*4];
struct Src{const XsdkBuiltShader*b;const char*f;}; static const Src S_[]={{&vc_vert,"vc.vert"},{&vc_frag,"vc.frag"},{&vcd_frag,"vcd.frag"},{&vcs_vert,"vcs.vert"},{&vcl_vert,"vcl.vert"},{&vck_vert,"vck.vert"},{&vd_vert,"vd.vert"},{&vd_frag,"vd.frag"}};
struct Lay{int sh;XsdkVertexElement e[8];u32 n,s[8];}; static std::vector<Lay> g_l; static std::map<int,GLuint> g_sh; static std::map<std::pair<int,int>,GLuint> g_pg;
static u32 g_sa[16],g_sn[16]; static const XsdkShader*g_v,*g_p;
static bool g_rc=true; extern "C"{
void xsdk_gpu_set_resolve_clears(bool a,bool){g_rc=a;} void xsdk_gpu_set_blend_constants(const float c[4]){glBlendColor(c[0],c[1],c[2],c[3]);}
void xsdk_log_write(const char*,...){}
static void ctx(){ if(!g_c){static const int at[]={OSMESA_FORMAT,OSMESA_RGBA,OSMESA_DEPTH_BITS,24,OSMESA_STENCIL_BITS,8,OSMESA_PROFILE,OSMESA_CORE_PROFILE,OSMESA_CONTEXT_MAJOR_VERSION,4,OSMESA_CONTEXT_MINOR_VERSION,5,0};g_c=OSMesaCreateContextAttribs(at,0);if(!g_c)fatal("no GL 4.5");} static thread_local bool cur;if(!cur){OSMesaMakeCurrent(g_c,g_fb.data(),GL_UNSIGNED_BYTE,W_,H_);cur=true;} }
NTSTATUS xsdk_gpu_open(void){return 0;}
NTSTATUS xsdk_present_open(XsdkDisplayMode,u32,u32,u32*w,u32*h){*w=W_;*h=H_;return 0;}
NTSTATUS xsdk_present_begin(u32*a,u32){ctx();*a=1;return 0;}
void xsdk_present_end(void){}
u32 xsdk_gpu_fence(void){return 1;} NTSTATUS xsdk_gpu_wait(u32,u32){return 0;}
volatile u32*xsdk_gpu_alloc(u32 n){return (volatile u32*)mmap((void*)0x60000000,n,3,MAP_PRIVATE|MAP_ANONYMOUS|MAP_32BIT,-1,0);}
u32 xsdk_gpu_address(volatile const u32*m){return (u32)(uintptr_t)m;}
void xsdk_gpu_invalidate(u32,u32){}
void xsdk_gpu_set_target(u32,u32){static bool f;if(!f){f=true;ctx();LOG("%s",glGetString(GL_VERSION));glGenVertexArrays(1,&g_vao);glBindVertexArray(g_vao);glGenBuffers(1,&g_vb);glGenBuffers(1,&g_ib);glGenBuffers(1,&g_ubov);glGenBuffers(1,&g_ubop);((void(*)(GLenum,GLenum))OSMesaGetProcAddress("glClipControl"))(GL_LOWER_LEFT,GL_ZERO_TO_ONE);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);}glDisable(GL_BLEND);glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);}
void xsdk_gpu_resolve(u32,u32,u32,u32){glFinish();static u64 t0=plat_ns();static double nx=0;double t=(plat_ns()-t0)/1e9;
static FILE*rec;static std::vector<std::pair<double,double>> rw;static size_t rk;static u32 rn;static bool rd;if(!rd){rd=true;if(const char*q=getenv("REC"))for(double a,b;sscanf(q,"%lf,%lf",&a,&b)==2;){rw.push_back({a,b});q=strchr(q,';');if(!q)break;q++;}}
if(rk<rw.size()){double T=plat_ns()/1e9;if(T>=rw[rk].first&&T<rw[rk].second){if(!rec){char c[600];snprintf(c,600,"ffmpeg -v error -y -f rawvideo -pix_fmt rgba -s %dx%d -framerate 60 -i - -vf vflip -c:v libx264 -preset ultrafast -crf 12 -pix_fmt yuv420p %s_%zu.mp4",W_,H_,getenv("RECF"),rk);rec=popen(c,"w");rn=0;LOG("film %zu begins at %.3f",rk,T);}fwrite(g_fb.data(),1,W_*H_*4,rec);rn++;}else if(T>=rw[rk].second){if(rec)pclose(rec);rec=nullptr;LOG("film %zu: %u pictures in %.3f s",rk,rn,rw[rk].second-rw[rk].first);if(++rk==rw.size())_exit(0);}}
if(!g_shots.empty()&&t>=nx){nx=t+g_shot_every;char n[256];snprintf(n,256,"%s/%06.2f.ppm",g_shots.c_str(),t);FILE*f=fopen(n,"wb");fprintf(f,"P6 %d %d 255\n",W_,H_);std::vector<u8>r(W_*3);for(int y=H_-1;y>=0;y--){for(int x=0;x<W_;x++)memcpy(&r[x*3],&g_fb[(y*W_+x)*4],3);fwrite(r.data(),1,W_*3,f);}fclose(f);}
  GLenum e=glGetError();if(e){static int k;if(k++<5)LOG("GL error %x",e);} if(g_rc){if(getenv("ONLYK"))glClearColor(0,1,0,1);glDisable(GL_SCISSOR_TEST);glColorMask(1,1,1,1);glDepthMask(1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);}}
NTSTATUS xsdk_shader_load(XsdkShader*s,const u32*c,u32 n){Lay l={};l.sh=-1;for(int i=0;i<8;i++)if(S_[i].b->container_bytes==n&&!memcmp(S_[i].b->container,c,n))l.sh=i;g_l.push_back(l);s->address=g_l.size()-1;return 0;}
NTSTATUS xsdk_shader_set_vertex_layout(XsdkShader*s,const XsdkVertexElement*e,u32 n,const u32*st){Lay&l=g_l[s->address];l.n=n;for(u32 i=0;i<n;i++){l.e[i]=e[i];l.s[i]=st[i];}return 0;}
static GLuint sh(int i){GLuint&g=g_sh[i];if(g)return g;bool vtx=strstr(S_[i].f,".vert");std::string p=std::string("x360/")+S_[i].f,t;FILE*f=fopen(p.c_str(),"rb");char b[8192];size_t n=fread(b,1,8192,f);fclose(f);t.assign(b,n);if(vtx)t.insert(t.rfind('}'),"gl_Position.xy*=0.5;");auto rep=[&](std::string a,std::string c){for(size_t q;(q=t.find(a))!=std::string::npos;)t.replace(q,a.size(),c);};rep("layout(push_constant)",!vtx?"layout(std140,binding=1)":"layout(std140,binding=0)");rep("uniform Push {",!vtx?"uniform PusF {":"uniform PusV {");rep("set = 0, ","");g=glCreateShader(!vtx?GL_FRAGMENT_SHADER:GL_VERTEX_SHADER);const char*c=t.c_str();glShaderSource(g,1,&c,0);glCompileShader(g);GLint ok;glGetShaderiv(g,GL_COMPILE_STATUS,&ok);if(!ok){glGetShaderInfoLog(g,8192,0,b);fatal("%s: %s",p.c_str(),b);}return g;}
void xsdk_gpu_set_shaders(const XsdkShader*v,const XsdkShader*p){g_v=v;g_p=p;}
void xsdk_gpu_set_vertex_constants(u32 f,const float*v,u32 n){memcpy(g_vc+f*4,v,n*16);} void xsdk_gpu_set_pixel_constants(u32 f,const float*v,u32 n){if(f<200)memcpy(g_pc+f*4,v,n*16);}
void xsdk_gpu_set_vertices(u32 s,u32 a,u32 n){g_sa[s]=a;g_sn[s]=n;}
void xsdk_gpu_set_scissor(u32 x,u32 y,u32 w,u32 h){static int off=getenv("NOSC")!=nullptr;if(off)return;glEnable(GL_SCISSOR_TEST);glScissor(x,H_-y-h,w,h);}
void xsdk_gpu_set_viewport(float x,float y,float w,float h,float a,float b){/* as the Xenos: clips to twice the view, not to it */ glViewport(x-w/2,H_-y-h-h/2,2*w,2*h);glDepthRange(a,b);}
void xsdk_gpu_blend_state(XsdkBlendState*s,const XsdkBlend*b){static XsdkBlend q[4096];static int n;n=(n+1)%4096;q[n]=*b;s->blend_control=n;s->color_control=0xabc;static XsdkBlend*z=q;(void)z;extern XsdkBlend*g_bq;g_bq=q;}
XsdkBlend*g_bq;
static GLenum bf(u32 f){switch(f){case 0:return GL_ZERO;case 1:return GL_ONE;case 4:return GL_SRC_COLOR;case 5:return GL_ONE_MINUS_SRC_COLOR;case 6:return GL_SRC_ALPHA;case 7:return GL_ONE_MINUS_SRC_ALPHA;case 8:return GL_DST_COLOR;case 9:return GL_ONE_MINUS_DST_COLOR;case 10:return GL_DST_ALPHA;case 11:return GL_ONE_MINUS_DST_ALPHA;case 12:return GL_CONSTANT_COLOR;case 13:return GL_ONE_MINUS_CONSTANT_COLOR;}return GL_ONE;}
static GLenum bo(u32 o){return o==XSDK_BLEND_OP_SUBTRACT?GL_FUNC_SUBTRACT:o==XSDK_BLEND_OP_REVERSE_SUBTRACT?GL_FUNC_REVERSE_SUBTRACT:GL_FUNC_ADD;}
void xsdk_gpu_set_blend(const XsdkBlendState*s){const XsdkBlend&b=g_bq[s->blend_control];glEnable(GL_BLEND);glBlendFuncSeparate(bf(b.color_source),bf(b.color_dest),bf(b.alpha_source),bf(b.alpha_dest));glBlendEquationSeparate(bo(b.color_op),GL_FUNC_ADD);glColorMask(b.write_mask&1,b.write_mask>>1&1,b.write_mask>>2&1,b.write_mask>>3&1);}
static XsdkDepthStencil g_ds[1024];static int g_dn;
void xsdk_gpu_depth_stencil_state(XsdkDepthStencilState*s,const XsdkDepthStencil*d){g_dn=(g_dn+1)%1024;g_ds[g_dn]=*d;s->depth_control=g_dn;}
void xsdk_gpu_set_depth_stencil(const XsdkDepthStencilState*s){const XsdkDepthStencil&d=g_ds[s->depth_control];(d.depth_test?glEnable:glDisable)(GL_DEPTH_TEST);glDepthMask(d.depth_write);glDepthFunc(GL_NEVER+d.depth_compare);(d.stencil_test?glEnable:glDisable)(GL_STENCIL_TEST);static const GLenum O[]={GL_KEEP,GL_ZERO,GL_REPLACE,GL_INCR,GL_DECR,GL_INVERT,GL_INCR_WRAP,GL_DECR_WRAP};if(d.stencil_test){glStencilFunc(GL_NEVER+d.stencil_compare,d.stencil_reference,d.stencil_read_mask);glStencilMask(d.stencil_write_mask);glStencilOp(O[d.stencil_fail],O[d.stencil_depth_fail],O[d.stencil_pass]);}}
void xsdk_gpu_raster_state(XsdkRasterState*s,const XsdkRaster*r){s->mode_control=r->cull|r->front_clockwise<<4;}
void xsdk_gpu_set_raster(const XsdkRasterState*s){u32 c=s->mode_control&15;if(!c)glDisable(GL_CULL_FACE);else{glEnable(GL_CULL_FACE);glCullFace(c==XSDK_CULL_FRONT?GL_FRONT:GL_BACK);}glFrontFace(s->mode_control>>4?GL_CW:GL_CCW);}
static std::map<u32,GLuint> g_tx;
struct TF{GLenum i,f,t;int bs;}; static TF tf(u32 f){switch(f){case XSDK_FORMAT_R5G6B5:return{GL_RGB565,GL_RGB,GL_UNSIGNED_SHORT_5_6_5,0};case XSDK_FORMAT_A1R5G5B5:return{GL_RGB5_A1,GL_BGRA,GL_UNSIGNED_SHORT_1_5_5_5_REV,0};case XSDK_FORMAT_A4R4G4B4:return{GL_RGBA4,GL_BGRA,GL_UNSIGNED_SHORT_4_4_4_4_REV,0};case XSDK_FORMAT_DXT1:return{GL_COMPRESSED_RGBA_S3TC_DXT1_EXT,0,0,8};case XSDK_FORMAT_DXT3:return{GL_COMPRESSED_RGBA_S3TC_DXT3_EXT,0,0,16};case XSDK_FORMAT_DXT5:return{GL_COMPRESSED_RGBA_S3TC_DXT5_EXT,0,0,16};}return{GL_RGBA8,GL_BGRA,GL_UNSIGNED_INT_8_8_8_8_REV,0};}
NTSTATUS xsdk_texture_init(XsdkTexture*t,u32 f,u32 w,u32 h,u32 l,bool){memset(t,0,sizeof*t);t->format=f;t->width=w;t->height=h;t->levels=l;t->size_bytes=(f==XSDK_FORMAT_DXT1?w*h*2/3:f==XSDK_FORMAT_DXT5?w*h*4/3:w*h*4)+4096;return 0;}
void xsdk_texture_attach(XsdkTexture*t,volatile u32*m){t->texels=m;t->address=(u32)(uintptr_t)m;ctx();GLuint&g=g_tx[t->address];if(g)glDeleteTextures(1,&g);glGenTextures(1,&g);glBindTexture(GL_TEXTURE_2D,g);glTexStorage2D(GL_TEXTURE_2D,t->levels,tf(t->format).i,t->width,t->height);}
void xsdk_texture_upload(XsdkTexture*t,u32 l,const void*d,u32 row){glBindTexture(GL_TEXTURE_2D,g_tx[t->address]);TF q=tf(t->format);u32 w=t->width>>l,h=t->height>>l;glPixelStorei(GL_UNPACK_ALIGNMENT,1);if(q.bs)glCompressedTexSubImage2D(GL_TEXTURE_2D,l,0,0,w,h,q.i,row*((h+3)/4),d);else glTexSubImage2D(GL_TEXTURE_2D,l,0,0,w,h,q.f,q.t,d);}
void xsdk_gpu_resolve_texture(const XsdkTexture*t,u32){static std::vector<u8>a,b;a.resize(W_*H_*4);b.resize(a.size());glFinish();glReadPixels(0,0,W_,H_,GL_BGRA,GL_UNSIGNED_INT_8_8_8_8_REV,a.data());for(int y=0;y<H_;y++)memcpy(&b[y*W_*4],&a[(H_-1-y)*W_*4],W_*4);glBindTexture(GL_TEXTURE_2D,g_tx[t->address]);glTexSubImage2D(GL_TEXTURE_2D,0,0,0,W_,H_,GL_BGRA,GL_UNSIGNED_INT_8_8_8_8_REV,b.data());if(g_rc){glDisable(GL_SCISSOR_TEST);glColorMask(1,1,1,1);glDepthMask(1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);}}
void xsdk_texture_sampler_state(XsdkSamplerState*s,const XsdkSampler*p){s->fetch[0]=p->mag_filter|p->min_filter<<1|p->mip_filter<<2|p->address_u<<4|p->address_v<<8|p->level_count<<12;}
void xsdk_gpu_set_texture(u32 i,const XsdkTexture*t,const XsdkSamplerState*s){u32 f=s->fetch[0];glActiveTexture(GL_TEXTURE0+i);glBindTexture(GL_TEXTURE_2D,g_tx[t->address]);bool m=(f>>12)!=1&&t->levels>1;glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,f&1?GL_LINEAR:GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,!m?(f>>1&1?GL_LINEAR:GL_NEAREST):f>>1&1?(f>>2&1?GL_LINEAR_MIPMAP_LINEAR:GL_LINEAR_MIPMAP_NEAREST):(f>>2&1?GL_NEAREST_MIPMAP_LINEAR:GL_NEAREST_MIPMAP_NEAREST));glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,(f>>4&15)==2?GL_CLAMP_TO_EDGE:GL_REPEAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,(f>>8&15)==2?GL_CLAMP_TO_EDGE:GL_REPEAT);}
static void go(u32 pr,u32 ia,u32 n){ static const GLenum P[]={0,GL_POINTS,GL_LINES,GL_LINE_STRIP,GL_TRIANGLES,GL_TRIANGLE_FAN,GL_TRIANGLE_STRIP}; Lay&l=g_l[g_v->address];int f=g_l[g_p->address].sh; GLuint&g=g_pg[{g_l[g_v->address].sh,f}];if(!g){g=glCreateProgram();glAttachShader(g,sh(g_l[g_v->address].sh));glAttachShader(g,sh(f));glLinkProgram(g);GLint ok;glGetProgramiv(g,GL_LINK_STATUS,&ok);if(!ok){char b[4096];glGetProgramInfoLog(g,4096,0,b);fatal("link %s",b);}}
  glUseProgram(g);glBindBuffer(GL_UNIFORM_BUFFER,g_ubov);glBufferData(GL_UNIFORM_BUFFER,4096,g_vc,GL_STREAM_DRAW);glBindBufferBase(GL_UNIFORM_BUFFER,0,g_ubov);glBindBuffer(GL_UNIFORM_BUFFER,g_ubop);glBufferData(GL_UNIFORM_BUFFER,4096,g_pc,GL_STREAM_DRAW);glBindBufferBase(GL_UNIFORM_BUFFER,1,g_ubop);
  std::vector<u16> ix(n);u32 mx=0;for(u32 i=0;i<n;i++){ix[i]=ia?((((volatile u32*)(uintptr_t)(ia&~3u))[((ia&2)/2+i)/2]>>((((ia&2)/2+i)&1)?0:16))&0xffff):i;if(ix[i]>mx)mx=ix[i];}
  u32 tot=(mx+1)*l.s[0]; if(tot>g_sn[0]+l.s[0])LOG("stream short");std::vector<u8> d(tot);memcpy(d.data(),(void*)(uintptr_t)g_sa[0],std::min(tot,g_sn[0]));
  glBindBuffer(GL_ARRAY_BUFFER,g_vb);glBufferData(GL_ARRAY_BUFFER,tot,d.data(),GL_STREAM_DRAW);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,g_ib);glBufferData(GL_ELEMENT_ARRAY_BUFFER,n*2,ix.data(),GL_STREAM_DRAW);
  for(u32 i=0;i<l.n;i++){struct{int n;GLenum t;bool z;}q={4,GL_BYTE,false};switch(l.e[i].format){case XSDK_VERTEX_FLOAT2:q={2,GL_FLOAT};break;case XSDK_VERTEX_FLOAT3:q={3,GL_FLOAT};break;case XSDK_VERTEX_FLOAT4:q={4,GL_FLOAT};break;case XSDK_VERTEX_UBYTE4N:q={4,GL_UNSIGNED_BYTE,true};break;case XSDK_VERTEX_BYTE4N:q={4,GL_BYTE,true};break;case XSDK_VERTEX_SHORT2:q={2,GL_SHORT};break;case XSDK_VERTEX_USHORT2:q={2,GL_UNSIGNED_SHORT};break;case XSDK_VERTEX_SHORT4N:q={4,GL_SHORT,true};break;case XSDK_VERTEX_SHORT4:q={4,GL_SHORT};break;}{u32 loc=l.e[i].usage==XSDK_USAGE_POSITION?0:l.e[i].usage==XSDK_USAGE_COLOR?1:2+l.e[i].usage_index;glEnableVertexAttribArray(loc);glVertexAttribPointer(loc,q.n,q.t,q.z,l.s[0],(void*)(uintptr_t)l.e[i].offset_bytes);}}
  glDrawElements(P[pr],n,GL_UNSIGNED_SHORT,0);}
void xsdk_gpu_draw(u32 p,u32 n){go(p,0,n);} void xsdk_gpu_draw_indexed(u32 p,u32 a,u32 n,bool){go(p,a,n);}
}
bool gfx_open(u32*,u32*);
struct InitG{}; void gfx_mock_init(){ctx();u32 w,h;gfx_open(&w,&h);OSMesaMakeCurrent(nullptr,nullptr,0,0,0);}

void mock_clear(){glDisable(GL_SCISSOR_TEST);glColorMask(1,1,1,1);glDepthMask(1);glClearColor(0,1,0,1);glClearDepth(0);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);}
