// OpenGL 3.3 renderer: instanced lit meshes, shadow map, sky, snow, glow sprites, bloom, composite.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "demo.h"
#include <GL/glcorearb.h>

#define GLF \
 X(VIEWPORT,Viewport) X(CLEAR,Clear) X(CLEARCOLOR,ClearColor) X(ENABLE,Enable) X(DISABLE,Disable) \
 X(BLENDFUNC,BlendFunc) X(DEPTHMASK,DepthMask) X(DEPTHFUNC,DepthFunc) X(COLORMASK,ColorMask) X(POLYGONOFFSET,PolygonOffset) \
 X(GENTEXTURES,GenTextures) X(DELETETEXTURES,DeleteTextures) X(BINDTEXTURE,BindTexture) X(ACTIVETEXTURE,ActiveTexture) \
 X(TEXIMAGE2D,TexImage2D) X(TEXPARAMETERI,TexParameteri) X(TEXPARAMETERFV,TexParameterfv) X(PIXELSTOREI,PixelStorei) X(READPIXELS,ReadPixels) \
 X(GENBUFFERS,GenBuffers) X(BINDBUFFER,BindBuffer) X(BUFFERDATA,BufferData) \
 X(GENVERTEXARRAYS,GenVertexArrays) X(BINDVERTEXARRAY,BindVertexArray) X(ENABLEVERTEXATTRIBARRAY,EnableVertexAttribArray) \
 X(VERTEXATTRIBPOINTER,VertexAttribPointer) X(VERTEXATTRIBDIVISOR,VertexAttribDivisor) \
 X(DRAWARRAYS,DrawArrays) X(DRAWELEMENTSINSTANCED,DrawElementsInstanced) \
 X(CREATESHADER,CreateShader) X(SHADERSOURCE,ShaderSource) X(COMPILESHADER,CompileShader) X(GETSHADERIV,GetShaderiv) \
 X(GETSHADERINFOLOG,GetShaderInfoLog) X(CREATEPROGRAM,CreateProgram) X(ATTACHSHADER,AttachShader) X(LINKPROGRAM,LinkProgram) \
 X(GETPROGRAMIV,GetProgramiv) X(GETPROGRAMINFOLOG,GetProgramInfoLog) X(USEPROGRAM,UseProgram) X(GETUNIFORMLOCATION,GetUniformLocation) \
 X(UNIFORM1I,Uniform1i) X(UNIFORM1F,Uniform1f) X(UNIFORM2F,Uniform2f) X(UNIFORM3F,Uniform3f) X(UNIFORM4F,Uniform4f) \
 X(UNIFORM3FV,Uniform3fv) X(UNIFORMMATRIX4FV,UniformMatrix4fv) \
 X(GENFRAMEBUFFERS,GenFramebuffers) X(DELETEFRAMEBUFFERS,DeleteFramebuffers) X(BINDFRAMEBUFFER,BindFramebuffer) \
 X(FRAMEBUFFERTEXTURE2D,FramebufferTexture2D) X(CHECKFRAMEBUFFERSTATUS,CheckFramebufferStatus) X(GENRENDERBUFFERS,GenRenderbuffers) \
 X(DELETERENDERBUFFERS,DeleteRenderbuffers) X(BINDRENDERBUFFER,BindRenderbuffer) X(RENDERBUFFERSTORAGEMULTISAMPLE,RenderbufferStorageMultisample) \
 X(FRAMEBUFFERRENDERBUFFER,FramebufferRenderbuffer) X(BLITFRAMEBUFFER,BlitFramebuffer) X(DRAWBUFFER,DrawBuffer) X(READBUFFER,ReadBuffer) \
 X(GETSTRING,GetString) X(GETINTEGERV,GetIntegerv) X(FINISH,Finish)
#define X(U, N) static PFNGL##U##PROC gl##N;
GLF
#undef X

int g_w = 1280, g_h = 720, g_msaa = 4;
float g_scale = 1;
bool g_shadows = true;
#define C(r,g,b) {r/255.f, g/255.f, b/255.f}
const vec3 PAL[16] = { C(0,0,0), C(255,255,255), C(136,57,50), C(103,182,189), C(139,63,150), C(85,160,73), C(64,49,141),
    C(191,206,114), C(139,84,41), C(87,66,0), C(184,105,98), C(80,80,80), C(120,120,120), C(148,224,137), C(120,105,196), C(159,159,159) };
#undef C

// ---------------------------------------------------------------- shaders
static const char *HDR = "#version 330 core\n";
static const char *SKY_GLSL =
"uniform int uSky; uniform float uT; uniform vec3 uTop,uHor,uMoon,uPal[16]; uniform vec4 uLev; uniform vec3 uSkyP;\n" // uSkyP = moon size, stars, aurora
"float h13(vec3 p){p=fract(p*.1031);p+=dot(p,p.zyx+31.32);return fract((p.x+p.y)*p.z);}\n"
"uniform sampler2D uNoise;float vn(vec2 p){vec2 i=floor(p),f=p-i;f=f*f*(3.-2.*f);return textureLod(uNoise,(i+f+.5)/256.,0.).r;}\n"
"vec3 lin(vec3 c){return pow(c,vec3(2.2));}\n"
"float stars(vec3 d,float n,float th){vec3 p=d*n,i=floor(p);float h=h13(i);if(h<th)return 0.;\n"
" vec3 o=vec3(h13(i+7.),h13(i+13.),h13(i+23.))*.5+.25;float r=length(fract(p)-o);\n"
" return smoothstep(.22,.0,r)*(.6+.4*sin(uT*(1.+4.*h13(i+3.))+h*900.))*(h-th)/(1.-th)*2.5;}\n"
"vec3 bars(float y){vec3 c=mix(lin(uPal[6])*.25,lin(uPal[4])*.12,smoothstep(-.6,.6,y));\n"
" const int k[8]=int[8](2,10,7,13,5,3,14,4);\n"
" for(int i=0;i<8;i++){float p=.52*sin(uT*.9+float(i)*.42)*cos(uT*.23+float(i)*.11);float a=abs(y-p)/.052;\n"
"  if(a<1.){float s=floor((1.-a*a)*8.+.5)/8.;c=lin(uPal[k[i]])*(.12+1.25*s)+pow(s,8.)*.3;}}\n"
" return c*(1.+.35*uLev.w);}\n"
"vec3 sky(vec3 d,bool detail){\n"
" if(uSky==1)return bars(d.y);\n"
" if(uSky==2){vec3 c=mix(vec3(.006,.004,.02),vec3(.03,.008,.05),vn(d.xy*3.+d.z));\n"
"  if(detail)c+=vec3(.8,.9,1.)*(stars(d,70.,.985)+stars(d,130.,.988));return c;}\n"
" float y=max(d.y,0.);vec3 c=mix(uHor,uTop,pow(y,.45));\n"
" if(uSkyP.z>0.&&d.y>.02){vec2 a=normalize(d.xz);float w=vn(a*2.2+vec2(uT*.05,uT*.07))*.35;\n"
"  float q=(d.y-.16-w)*7.;if(q>-.35&&q<4.5){float b=exp(-max(q,0.)*1.1)*smoothstep(-.35,.1,q);\n"
"  float ray=.45+.55*vn(a*26.+vec2(uT*.35,uT*.15));\n"
"  c+=uSkyP.z*b*ray*mix(vec3(.02,.42,.22),vec3(.25,.06,.45),clamp(q*.55,0.,1.));}}\n"
" if(detail){\n"
"  c+=vec3(.85,.92,1.)*uSkyP.y*(stars(d,75.,.988)+.7*stars(d,140.,.985))*smoothstep(.0,.15,d.y);\n"
"  if(uSkyP.x>0.){float a=acos(clamp(dot(d,uMoon),-1.,1.))/uSkyP.x;\n"
"   if(a<1.02){vec3 mx=normalize(cross(vec3(0,1,0),uMoon)),my=cross(uMoon,mx);vec2 q=vec2(dot(d,mx),dot(d,my))/uSkyP.x;\n"
"   float cr=vn(q*2.3+5.)*.5+vn(q*5.+9.)*.3+vn(q*11.)*.2;\n"
"   vec3 m=vec3(.68,.65,.55)*(.72+.55*smoothstep(.3,.65,cr));\n"
"   c=mix(c,m,smoothstep(1.02,.985,a));}\n"
"   if(a>1.&&a<8.)c+=vec3(.35,.4,.55)*.4*exp((1.-a)*1.6);}}\n"
" return c;}\n";

static const char *MESH_VS =
"layout(location=0)in vec3 P;layout(location=1)in vec3 N;layout(location=2)in vec2 UV;\n"
"layout(location=3)in mat4 M;layout(location=7)in vec4 C;layout(location=8)in vec4 A;\n"
"uniform mat4 uVP,uSh;invariant gl_Position;out vec3 w,n,o;flat out vec3 sz;out vec2 uv;out vec4 sh;flat out vec4 c,a;\n"
"void main(){vec4 q=M*vec4(P,1);w=q.xyz;o=P;sz=vec3(length(M[0].xyz),length(M[1].xyz),length(M[2].xyz));uv=UV;c=vec4(pow(C.rgb,vec3(2.2)),C.a);a=A;\n"
" n=M[0].xyz*(N.x/dot(M[0].xyz,M[0].xyz))+M[1].xyz*(N.y/dot(M[1].xyz,M[1].xyz))+M[2].xyz*(N.z/dot(M[2].xyz,M[2].xyz));\n"
" sh=uSh*vec4(w+normalize(n)*.05,1);gl_Position=uVP*q;}\n";
static const char *MESH_FS =
"in vec3 w,n,o;flat in vec3 sz;in vec2 uv;in vec4 sh;flat in vec4 c,a;out vec4 F;\n"
"uniform vec3 uEye,uSun,uSunC,uAu,uAd;uniform float uFog,uShOn;uniform sampler2DShadow uShT;uniform vec4 uLp[4];uniform vec3 uLc[4];uniform int uNL;\n"
"void main(){vec3 N=normalize(n),V=normalize(uEye-w);if(dot(N,V)<0.&&abs(dot(N,V))>.3)N=-N;\n"
" vec3 col=c.rgb;int pat=int(a.y+.5);float gloss=mix(24.,120.,a.x),spec=.12+a.x;\n"
" if(pat==1){float s=smoothstep(.47,.53,abs(fract(uv.x*a.z+uv.y)-.5)*2.);col=mix(col,vec3(.9),s);}\n"
" else if(pat==2){float g=step(.985,h13(floor(w*28.)+floor(V*14.)));col*=.92+.08*vn(w.xz*1.7);col+=g*.45;}\n"
" else if(pat==3){vec3 p=o*sz;vec3 q=sz.x>sz.y&&sz.x>sz.z?p.yzx:sz.y>sz.z?p.zxy:p;\n"   // grain follows the longest side
"   vec2 k=vec2(q.x*17.+q.y*23.+c.r*90.,q.z*1.3);col*=.55+.45*vn(k)+.3*vn(k*vec2(3.,1.7));}\n"
" else if(pat==5){col*=.8+.35*vn(w.xz*.7)+.12*sin(w.z*5.+3.*vn(w.xz*.8));}\n"
" else if(pat==6){float g=vn(vec2((o.x+w.x)*14.,(o.z+w.z)*3.+w.y*9.));col*=.55+.75*g;}\n"
" else if(pat==7){float k=uv.x,g=fract(k);col=k<1.?lin(mix(vec3(.05,.30,.12),vec3(.11,.50,.19),g)):k<2.5?vec3(.89,.91,1.):k<3.5?vec3(.07,.03,.015):\n"
"   k<5.5?lin(mix(vec3(.72,.54,.22),vec3(.95,.82,.48),g)):vec3(.79,.73,.62)*(.8+.2*g);}\n"
" float d=max(dot(N,uSun),0.),s=1.;if(uShOn>.5&&d>0.){vec3 q=sh.xyz*.5+.5;if(all(lessThan(abs(sh.xy),vec2(.99)))&&q.z<1.){s=0.;q.z-=.0016;\n"
"   for(int i=0;i<4;i++)s+=texture(uShT,vec3(q.xy+(vec2(i&1,i>>1)-.5)*.0022,q.z));s*=.25;}}\n"
" vec3 L=mix(uAd,uAu,N.y*.5+.5)*col;d*=s;vec3 H=normalize(uSun+V);\n"
" if(d>0.)L+=uSunC*d*(col+spec*pow(max(dot(N,H),0.),gloss));\n"
" for(int i=0;i<uNL;i++){vec3 l=uLp[i].xyz-w;float D=length(l);if(D>uLp[i].w)continue;l/=D;float at=max(1.-D/uLp[i].w,0.);at*=at;\n"
"   L+=uLc[i]*at*(col*max(dot(N,l)*.8+.2,0.)+spec*pow(max(dot(N,normalize(l+V)),0.),gloss));}\n"
" float fr=1.-max(dot(N,V),0.);fr*=fr;fr*=fr;\n"
" if(a.x>.01){vec3 R=reflect(-V,N);vec3 e=sky(R,true);if(uSky!=1&&R.y<0.)e=uAd*1.5+uHor*.4;L=mix(L,e*mix(col*1.6,vec3(1),fr)*1.4,clamp(a.x*(.55+.45*fr),0.,1.));}\n"
" else L+=fr*.18*uAu;\n"
" L+=col*c.a;\n"
" if(pat!=4){float D=length(uEye-w);D*=uFog;L=mix(uHor,L,exp(-D*sqrt(D)));}\n"
" if(pat==4)L=col*c.a;\n"
" F=vec4(L,1);}\n";
static const char *DEPTH_FS = "void main(){}\n";

static const char *FULL_VS = "out vec2 uv;void main(){uv=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(uv*2.-1.,1.,1.);}\n";
static const char *SKY_FS =
"in vec2 uv;out vec4 F;uniform vec3 uX,uY,uZ;void main(){vec2 p=uv*2.-1.;F=vec4(sky(normalize(uZ+p.x*uX+p.y*uY),true),1);}\n";
static const char *SNOW_VS =
"uniform mat4 uVP;uniform vec3 uEye;uniform float uT,uH;out float al;\n"
"float h(float n){return fract(sin(n)*43758.5453);}\n"
"void main(){float i=float(gl_VertexID);vec3 b=vec3(34,22,34);vec3 p=vec3(h(i*1.13),h(i*2.71+.3),h(i*3.37+.7))*b;\n"
" float sp=.8+1.2*h(i*5.1);p.y-=uT*sp*1.3;p.x+=uT*.35+sin(uT*sp+i)*.5;p.z+=cos(uT*.8*sp+i*2.)*.5;\n"
" p=mod(p-uEye+b*.5,b)+uEye-b*.5;gl_Position=uVP*vec4(p,1);float d=max(gl_Position.w,.1);\n"
" float s=uH*(.040+.05*h(i*7.7))/d;gl_PointSize=clamp(s,1.,uH*.018);al=clamp(s,.0,1.)*smoothstep(.6,2.5,d)*smoothstep(18.,11.,d);}\n";
static const char *SNOW_FS =
"in float al;out vec4 F;void main(){float r=length(gl_PointCoord-.5)*2.;float a=smoothstep(1.,.25,r)*al;F=vec4(vec3(.8,.87,1.)*a*.75,a);}\n";
static const char *GLOW_VS =
"layout(location=0)in vec3 P;layout(location=1)in vec3 Q;layout(location=2)in vec3 C;uniform mat4 uVP;out vec3 q,c;\n"
"void main(){q=Q;c=C;gl_Position=uVP*vec4(P,1);}\n";
static const char *GLOW_FS =
"in vec3 q,c;out vec4 F;void main(){float a;if(q.z<.5){float r=length(q.xy);a=max(1.-r,0.);a=a*a*.35+pow(a,8.)*1.2;}\n"
" else{float x=1.-abs(q.x);a=x*x*(1.-.8*q.y);}F=vec4(c*a,0);}\n";
static const char *BRIGHT_FS =
"in vec2 uv;out vec4 F;uniform sampler2D uA;uniform vec2 uPx;void main(){vec3 c=vec3(0);\n"
" for(int i=0;i<4;i++){vec3 s=min(texture(uA,uv+(vec2(i&1,i>>1)*2.-1.)*uPx).rgb,vec3(6.));float l=max(s.r,max(s.g,s.b));c+=s*max(l-.75,0.)/max(l,.001);}F=vec4(c*.25,1);}\n";
static const char *BLUR_FS =
"in vec2 uv;out vec4 F;uniform sampler2D uA;uniform vec2 uPx;void main(){vec3 c=texture(uA,uv).rgb*.227;\n"
" c+=(texture(uA,uv+uPx*1.385).rgb+texture(uA,uv-uPx*1.385).rgb)*.316;c+=(texture(uA,uv+uPx*3.231).rgb+texture(uA,uv-uPx*3.231).rgb)*.0703;F=vec4(c,1);}\n";
static const char *COMP_FS =
"in vec2 uv;out vec4 F;uniform sampler2D uA,uB,uD,uBootT;uniform vec4 uP;uniform float uExp,uT,uAsp,uHgt;uniform vec3 uPal[16];\n"
"float hh(float n){return fract(sin(n*12.9898)*43758.5453);}\n"
"void main(){vec3 c=texture(uA,uv).rgb+texture(uB,uv).rgb*.65+texture(uD,uv).rgb*.55;c*=uExp;\n"
" c=clamp((c*(2.51*c+.03))/(c*(2.43*c+.59)+.14),0.,1.);c=mix(sqrt(c),sqrt(sqrt(c)),.17);\n"
" vec2 v=uv-.5;c*=1.-dot(v,v)*.55;c*=.97+.03*sin(uv.y*uHgt*1.5708);c*=1.-uP.w;\n"
" float y=1.-uv.y;\n"
" if(uP.z>0.){float r=floor(y*18.),f=fract(y*18.);float g=clamp(uP.z*2.-hh(r+3.)*.9,0.,1.);float d=abs(f-.5)*2.;\n"
"  if(d<g*1.01){const int k[8]=int[8](6,14,3,13,7,10,2,4);float s=floor((1.-d*d)*6.+.5)/6.;c=uPal[k[int(r)%8]]*(.35+.75*s);}}\n"
" if(uP.x>.5){float r=floor(y*34.);float dir=mod(r,2.)*2.-1.;float tt=clamp(uP.y*1.7-hh(r)*.7,0.,1.);float off=dir*tt*tt*1.12;float x=uv.x-off;\n"
"  if(x>=0.&&x<=1.){c=texture(uBootT,vec2((x-.5)*uAsp*272./384.+.5,uv.y)).rgb;}\n"
"  else if(tt>0.){float e=x<0.?-x:x-1.;if(e<.12){float f=1.-abs(fract(y*34.)-.5)*2.;c=mix(c,uPal[int(mod(r+floor(uT*20.),14.))+2]*(.4+f),1.-e/.12);}}}\n"
" F=vec4(c,1);}\n";
static const char *TEXT_VS =
"layout(location=0)in vec2 P;layout(location=1)in vec2 U;layout(location=2)in vec4 C;uniform vec2 uR;out vec2 u;out vec4 c;\n"
"void main(){u=U;c=C;gl_Position=vec4(P.x/uR.x*2.-1.,1.-P.y/uR.y*2.,0,1);}\n";
static const char *TEXT_FS =
"in vec2 u;in vec4 c;out vec4 F;uniform sampler2D uA;void main(){float a=u.x<0.?1.:texture(uA,u).r;if(a<.5)discard;F=c;}\n";

static GLuint p_mesh, p_depth, p_sky, p_snow, p_glow, p_bright, p_blur, p_comp, p_text;

static GLuint shader(GLenum t, const char *a, const char *b) {
    GLuint s = glCreateShader(t);
    const char *src[] = {HDR, a, b};
    glShaderSource(s, 3, src, NULL); glCompileShader(s);
    GLint ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[4096]; glGetShaderInfoLog(s, sizeof log, NULL, log); fprintf(stderr, "shader error:\n%s\n%s\n", log, b); exit(1); }
    return s;
}
static GLuint program(const char *vs, const char *lib, const char *fs) {
    GLuint p = glCreateProgram();
    glAttachShader(p, shader(GL_VERTEX_SHADER, "", vs));
    glAttachShader(p, shader(GL_FRAGMENT_SHADER, lib, fs));
    glLinkProgram(p);
    GLint ok; glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { char log[4096]; glGetProgramInfoLog(p, sizeof log, NULL, log); fprintf(stderr, "link error:\n%s\n", log); exit(1); }
    return p;
}
static GLuint cur;
static void use(GLuint p) { glUseProgram(cur = p); }
static GLint U(const char *n) { return glGetUniformLocation(cur, n); }
static void u1(const char *n, float x) { glUniform1f(U(n), x); }
static void ui(const char *n, int x) { glUniform1i(U(n), x); }
static void u3(const char *n, vec3 v) { glUniform3f(U(n), v.x, v.y, v.z); }
static void um(const char *n, const mat4 *m) { glUniformMatrix4fv(U(n), 1, 0, m->m); }

// ---------------------------------------------------------------- targets
typedef struct { GLuint fbo, tex; int w, h; } Target;
static Target t_scene, t_b1[2], t_b2[2], t_boot, t_cap;
static GLuint ms_fbo, ms_col, ms_dep, sh_fbo, sh_tex, font_tex, noise_tex, vao_empty;
#define SHRES 1024

static void check(const char *n) {
    GLenum s = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (s != GL_FRAMEBUFFER_COMPLETE) { fprintf(stderr, "framebuffer %s incomplete (0x%x)\n", n, s); exit(1); }
}
static void target(Target *t, int w, int h, GLenum ifmt, GLenum filt) {
    if (t->tex) { glDeleteTextures(1, &t->tex); glDeleteFramebuffers(1, &t->fbo); }
    t->w = w; t->h = h;
    glGenTextures(1, &t->tex); glBindTexture(GL_TEXTURE_2D, t->tex);
    glTexImage2D(GL_TEXTURE_2D, 0, ifmt, w, h, 0, GL_RGBA, ifmt == GL_RGBA8 ? GL_UNSIGNED_BYTE : GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filt); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filt);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &t->fbo); glBindFramebuffer(GL_FRAMEBUFFER, t->fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t->tex, 0);
    check("target");
}
void gfx_resize(int w, int h) {
    g_w = w < 16 ? 16 : w; g_h = h < 16 ? 16 : h;
    int sw = (int)(g_w * g_scale), sh = (int)(g_h * g_scale);
    if (sw < 16) sw = 16;
    if (sh < 16) sh = 16;
    target(&t_scene, sw, sh, GL_R11F_G11F_B10F, GL_LINEAR);
    for (int i = 0; i < 2; i++) {
        target(&t_b1[i], sw/4 + 1, sh/4 + 1, GL_R11F_G11F_B10F, GL_LINEAR);
        target(&t_b2[i], sw/16 + 1, sh/16 + 1, GL_R11F_G11F_B10F, GL_LINEAR);
    }
    if (!ms_fbo) { glGenFramebuffers(1, &ms_fbo); glGenRenderbuffers(1, &ms_col); glGenRenderbuffers(1, &ms_dep); }
    GLint mx; glGetIntegerv(GL_MAX_SAMPLES, &mx);
    int s = g_msaa > mx ? mx : g_msaa;
    if (s < 2) s = 0;
    glBindFramebuffer(GL_FRAMEBUFFER, ms_fbo);
    glBindRenderbuffer(GL_RENDERBUFFER, ms_col); glRenderbufferStorageMultisample(GL_RENDERBUFFER, s, GL_R11F_G11F_B10F, sw, sh);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, ms_col);
    glBindRenderbuffer(GL_RENDERBUFFER, ms_dep); glRenderbufferStorageMultisample(GL_RENDERBUFFER, s, GL_DEPTH_COMPONENT24, sw, sh);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, ms_dep);
    check("multisample");
}
unsigned gfx_capture_fbo(void) {
    if (t_cap.w != g_w || t_cap.h != g_h) target(&t_cap, g_w, g_h, GL_RGBA8, GL_NEAREST);
    return t_cap.fbo;
}
void gfx_read(uint8_t *rgb) {
    glBindFramebuffer(GL_FRAMEBUFFER, gfx_capture_fbo());
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, g_w, g_h, GL_RGB, GL_UNSIGNED_BYTE, rgb);
}
void gfx_finish(void) { glFinish(); }

// ---------------------------------------------------------------- instances and sprites
typedef struct { mat4 m; float c[4], a[4]; } Inst;
typedef struct { GLuint vao, ibo; int ni; Inst *inst; int n, cap, vis; float bound; } Batch;
static Batch bat[M_COUNT];
typedef struct { float p[3], q[3], c[3]; } GlowV;
typedef struct { vec3 a, b; float wa, wb; vec3 c; bool beam; } Sprite;
static Sprite *spr; static int nspr, cspr;
static GlowV *gv; static int cgv;
static GLuint glow_vao, glow_vbo, text_vao, text_vbo;

void gfx_begin(void) { for (int i = 0; i < M_COUNT; i++) bat[i].n = 0; nspr = 0; }
void put(Mesh m, mat4 M, vec3 col, float emis, float refl, int pat, float param) {
    Batch *b = &bat[m];
    if (b->n == b->cap) b->inst = realloc(b->inst, sizeof(Inst) * (b->cap = b->cap ? b->cap * 2 : 64));
    b->inst[b->n++] = (Inst){M, {col.x, col.y, col.z, emis}, {refl, (float)pat, param, 0}};
}
static void sprite(Sprite s) {
    if (nspr == cspr) spr = realloc(spr, sizeof(Sprite) * (cspr = cspr ? cspr * 2 : 256));
    spr[nspr++] = s;
}
void glow(vec3 p, float size, vec3 col) { sprite((Sprite){p, p, size, size, col, false}); }
void beam(vec3 a, vec3 b, float wa, float wb, vec3 col) { sprite((Sprite){a, b, wa, wb, col, true}); }

bool gfx_init(void) {
#define X(U, N) if (!(gl##N = (PFNGL##U##PROC)SDL_GL_GetProcAddress("gl" #N))) { fprintf(stderr, "OpenGL 3.3 function gl" #N " is missing\n"); return false; }
    GLF
#undef X
    fprintf(stderr, "renderer: %s\n", (const char *)glGetString(GL_RENDERER));
    p_mesh = program(MESH_VS, SKY_GLSL, MESH_FS); p_depth = program(MESH_VS, "", DEPTH_FS);
    p_sky = program(FULL_VS, SKY_GLSL, SKY_FS); p_snow = program(SNOW_VS, "", SNOW_FS); p_glow = program(GLOW_VS, "", GLOW_FS);
    p_bright = program(FULL_VS, "", BRIGHT_FS); p_blur = program(FULL_VS, "", BLUR_FS); p_comp = program(FULL_VS, "", COMP_FS);
    p_text = program(TEXT_VS, "", TEXT_FS);
    glGenVertexArrays(1, &vao_empty);
    for (int i = 0; i < M_COUNT; i++) {
        MeshData d = mesh_build(i); Batch *b = &bat[i]; GLuint vb, eb;
        for (int k = 0; k < d.nv; k++) b->bound = fmaxf(b->bound, len(v3(d.v[k].p[0], d.v[k].p[1], d.v[k].p[2])));
        b->ni = d.ni;
        glGenVertexArrays(1, &b->vao); glBindVertexArray(b->vao);
        glGenBuffers(1, &vb); glBindBuffer(GL_ARRAY_BUFFER, vb); glBufferData(GL_ARRAY_BUFFER, d.nv * sizeof(Vertex), d.v, GL_STATIC_DRAW);
        glGenBuffers(1, &eb); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, eb); glBufferData(GL_ELEMENT_ARRAY_BUFFER, d.ni * 4, d.i, GL_STATIC_DRAW);
        for (int a = 0; a < 3; a++) {
            glEnableVertexAttribArray(a);
            glVertexAttribPointer(a, a == 2 ? 2 : 3, GL_FLOAT, 0, sizeof(Vertex), (void *)(uintptr_t)(a * 12));
        }
        glGenBuffers(1, &b->ibo); glBindBuffer(GL_ARRAY_BUFFER, b->ibo);
        for (int a = 0; a < 6; a++) {
            glEnableVertexAttribArray(3 + a);
            glVertexAttribPointer(3 + a, 4, GL_FLOAT, 0, sizeof(Inst), (void *)(uintptr_t)(a * 16));
            glVertexAttribDivisor(3 + a, 1);
        }
        free(d.v); free(d.i);
    }
    glGenVertexArrays(1, &glow_vao); glBindVertexArray(glow_vao);
    glGenBuffers(1, &glow_vbo); glBindBuffer(GL_ARRAY_BUFFER, glow_vbo);
    for (int a = 0; a < 3; a++) { glEnableVertexAttribArray(a); glVertexAttribPointer(a, 3, GL_FLOAT, 0, sizeof(GlowV), (void *)(uintptr_t)(a * 12)); }
    glGenVertexArrays(1, &text_vao); glBindVertexArray(text_vao);
    glGenBuffers(1, &text_vbo); glBindBuffer(GL_ARRAY_BUFFER, text_vbo);
    for (int a = 0; a < 3; a++) { glEnableVertexAttribArray(a); glVertexAttribPointer(a, a == 2 ? 4 : 2, GL_FLOAT, 0, 32, (void *)(uintptr_t)(a * 8)); }
    static uint8_t nz[256 * 256];
    for (int i = 0; i < 256 * 256; i++) nz[i] = (uint8_t)(hash1(i) * 255.99f);
    glGenTextures(1, &noise_tex); glBindTexture(GL_TEXTURE_2D, noise_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 256, 256, 0, GL_RED, GL_UNSIGNED_BYTE, nz);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    // shadow map with hardware comparison
    glGenTextures(1, &sh_tex); glBindTexture(GL_TEXTURE_2D, sh_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, SHRES, SHRES, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glGenFramebuffers(1, &sh_fbo); glBindFramebuffer(GL_FRAMEBUFFER, sh_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, sh_tex, 0);
    glDrawBuffer(GL_NONE); glReadBuffer(GL_NONE); check("shadow");
    target(&t_boot, 384, 272, GL_RGBA8, GL_NEAREST);
    glEnable(GL_PROGRAM_POINT_SIZE);
    return true;
}
void gfx_font(const uint8_t *px, int w, int h) {
    glGenTextures(1, &font_tex); glBindTexture(GL_TEXTURE_2D, font_tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}
static void sky_uniforms(const Frame *f, float t, Levels l) {
    glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D, noise_tex); glActiveTexture(GL_TEXTURE0); ui("uNoise", 4);
    ui("uSky", f->sky); u1("uT", t); u3("uTop", f->top); u3("uHor", f->hor); u3("uMoon", norm(f->moon));
    u3("uSkyP", v3(f->moonsize, f->stars, f->aurora)); glUniform4f(U("uLev"), l.lead, l.arp, l.bass, l.drum);
    glUniform3fv(U("uPal"), 16, &PAL[0].x);
}
// Upload only the instances whose bounding sphere touches the volume given by n planes (xyz normal, w offset).
static void cull(const float (*pl)[4], int n) {
    static Inst *vis; static int cap;
    for (int i = 0; i < M_COUNT; i++) {
        Batch *b = &bat[i]; b->vis = 0;
        if (!b->n) continue;
        if (cap < b->n) vis = realloc(vis, sizeof(Inst) * (cap = b->n * 2));
        for (int k = 0; k < b->n; k++) {
            const float *m = b->inst[k].m.m;
            float s = fmaxf(m[0]*m[0] + m[1]*m[1] + m[2]*m[2], fmaxf(m[4]*m[4] + m[5]*m[5] + m[6]*m[6], m[8]*m[8] + m[9]*m[9] + m[10]*m[10]));
            float r = sqrtf(s) * b->bound; int p = 0;
            while (p < n && pl[p][0]*m[12] + pl[p][1]*m[13] + pl[p][2]*m[14] + pl[p][3] > -r) p++;
            if (p == n) vis[b->vis++] = b->inst[k];
        }
        glBindBuffer(GL_ARRAY_BUFFER, b->ibo);
        glBufferData(GL_ARRAY_BUFFER, b->vis * sizeof(Inst), vis, GL_STREAM_DRAW);
    }
}
static void planes(const mat4 *M, float (*pl)[4]) {      // left, right, bottom, top of a view-projection matrix
    for (int p = 0; p < 4; p++) {
        float s = p & 1 ? -1 : 1, l;
        for (int j = 0; j < 4; j++) pl[p][j] = M->m[j*4+3] + s * M->m[j*4 + p/2];
        l = sqrtf(pl[p][0]*pl[p][0] + pl[p][1]*pl[p][1] + pl[p][2]*pl[p][2]);
        for (int j = 0; j < 4; j++) pl[p][j] /= l;
    }
}
static void draw_batches(void) {
    for (int i = 0; i < M_COUNT; i++) if (bat[i].vis) {
        glBindVertexArray(bat[i].vao);
        glDrawElementsInstanced(GL_TRIANGLES, bat[i].ni, GL_UNSIGNED_INT, 0, bat[i].vis);
    }
}
static void full(void) { glBindVertexArray(vao_empty); glDrawArrays(GL_TRIANGLES, 0, 3); }
static void pass(Target *dst, GLuint src, float px, float py) {
    glBindFramebuffer(GL_FRAMEBUFFER, dst->fbo); glViewport(0, 0, dst->w, dst->h);
    glBindTexture(GL_TEXTURE_2D, src); ui("uA", 0); glUniform2f(U("uPx"), px, py); full();
}
static float exposure = 1;
void gfx_scene(const Frame *f, float t, Levels l) {
    exposure = f->exposure > 0 ? f->exposure : 1;
    float pl[4][4];
    glEnable(GL_DEPTH_TEST); glDepthMask(1); glDepthFunc(GL_LEQUAL); glDisable(GL_BLEND);
    vec3 sun = norm(f->sundir); mat4 shm = ident();
    bool shadows = g_shadows && f->shradius > 0;
    if (shadows) {
        float R = f->shradius;
        shm = mul(ortho(R, R, 1, R * 5), lookat(add(f->shcenter, mulf(sun, R * 2.5f)), f->shcenter, v3(0, 1, .01f)));
        glBindFramebuffer(GL_FRAMEBUFFER, sh_fbo); glViewport(0, 0, SHRES, SHRES);
        glClear(GL_DEPTH_BUFFER_BIT); glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(1.5f, 2);
        use(p_depth); um("uVP", &shm); planes(&shm, pl); cull(pl, 4); bat[M_DOT].vis = 0; draw_batches(); glDisable(GL_POLYGON_OFFSET_FILL);
    }
    float asp = (float)g_w / g_h, th = tanf(f->fov / 2);
    vec3 fw = norm(sub(f->at, f->eye)), up = v3(sinf(f->roll), cosf(f->roll), 0);
    mat4 V = lookat(f->eye, f->at, up), VP = mul(persp(f->fov, asp, .1f, 260), V);
    vec3 rx = v3(V.m[0], V.m[4], V.m[8]), ry = v3(V.m[1], V.m[5], V.m[9]);

    glBindFramebuffer(GL_FRAMEBUFFER, ms_fbo); glViewport(0, 0, t_scene.w, t_scene.h);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    planes(&VP, pl); cull(pl, 4);
    // Depth first, so the expensive lighting shader runs once per visible sample.
    glColorMask(0, 0, 0, 0); use(p_depth); um("uVP", &VP); draw_batches(); glColorMask(1, 1, 1, 1); glDepthMask(0);
    use(p_mesh); sky_uniforms(f, t, l); um("uVP", &VP); um("uSh", &shm); u3("uEye", f->eye);
    u3("uSun", sun); u3("uSunC", f->suncol); u3("uAu", f->ambup); u3("uAd", f->ambdn); u1("uFog", f->fog); u1("uShOn", shadows);
    ui("uNL", f->nlights);
    for (int i = 0; i < f->nlights; i++) {
        char n[32];
        snprintf(n, sizeof n, "uLp[%d]", i); glUniform4f(U(n), f->light[i].p.x, f->light[i].p.y, f->light[i].p.z, f->light[i].r);
        snprintf(n, sizeof n, "uLc[%d]", i); u3(n, f->light[i].c);
    }
    glBindTexture(GL_TEXTURE_2D, sh_tex); ui("uShT", 0);
    draw_batches();

    glDepthMask(0);
    use(p_sky); sky_uniforms(f, t, l); u3("uX", mulf(rx, th * asp)); u3("uY", mulf(ry, th)); u3("uZ", fw); full();
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE);
    if (nspr) {
        if (cgv < nspr * 6) gv = realloc(gv, sizeof(GlowV) * (cgv = nspr * 6 + 600));
        int k = 0;
        for (int i = 0; i < nspr; i++) {
            Sprite *s = &spr[i]; vec3 q[4];
            if (s->beam) {
                vec3 side = norm(cross(sub(s->b, s->a), sub(f->eye, s->a)));
                q[0] = sub(s->a, mulf(side, s->wa)); q[1] = add(s->a, mulf(side, s->wa));
                q[2] = add(s->b, mulf(side, s->wb)); q[3] = sub(s->b, mulf(side, s->wb));
            } else {
                vec3 a = mulf(rx, s->wa), b = mulf(ry, s->wa);
                q[0] = sub(sub(s->a, a), b); q[1] = sub(add(s->a, a), b); q[2] = add(add(s->a, a), b); q[3] = add(sub(s->a, a), b);
            }
            static const int ix[6] = {0,1,2,0,2,3};
            static const float qx[4] = {-1,1,1,-1}, qy[4] = {-1,-1,1,1}, by[4] = {0,0,1,1};
            for (int j = 0; j < 6; j++) {
                int c = ix[j];
                gv[k++] = (GlowV){{q[c].x, q[c].y, q[c].z}, {qx[c], s->beam ? by[c] : qy[c], s->beam}, {s->c.x, s->c.y, s->c.z}};
            }
        }
        glBindVertexArray(glow_vao); glBindBuffer(GL_ARRAY_BUFFER, glow_vbo);
        glBufferData(GL_ARRAY_BUFFER, k * sizeof(GlowV), gv, GL_STREAM_DRAW);
        use(p_glow); um("uVP", &VP); glDrawArrays(GL_TRIANGLES, 0, k);
    }
    if (f->snow) {
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        use(p_snow); um("uVP", &VP); u3("uEye", f->eye); u1("uT", t); u1("uH", t_scene.h);
        glBindVertexArray(vao_empty); glDrawArrays(GL_POINTS, 0, f->snow);
    }
    glDepthMask(1); glDisable(GL_BLEND); glDisable(GL_DEPTH_TEST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, ms_fbo); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, t_scene.fbo);
    glBlitFramebuffer(0, 0, t_scene.w, t_scene.h, 0, 0, t_scene.w, t_scene.h, GL_COLOR_BUFFER_BIT, GL_NEAREST);

    use(p_bright); pass(&t_b1[0], t_scene.tex, 1.f / t_scene.w, 1.f / t_scene.h);
    use(p_blur);
    for (int i = 0; i < 2; i++) { pass(&t_b1[1], t_b1[0].tex, 1.f / t_b1[0].w, 0); pass(&t_b1[0], t_b1[1].tex, 0, 1.f / t_b1[0].h); }
    pass(&t_b2[0], t_b1[0].tex, 1.f / t_b1[0].w, 0);
    for (int i = 0; i < 2; i++) { pass(&t_b2[1], t_b2[0].tex, 1.f / t_b2[0].w, 0); pass(&t_b2[0], t_b2[1].tex, 0, 1.f / t_b2[0].h); }
}
void gfx_boot_target(void) { glBindFramebuffer(GL_FRAMEBUFFER, t_boot.fbo); glDisable(GL_DEPTH_TEST); }
void gfx_composite(Post p, float t, unsigned fbo) {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo); glViewport(0, 0, g_w, g_h); glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND);
    GLuint tx[4] = {t_scene.tex, t_b1[0].tex, t_b2[0].tex, t_boot.tex};
    static const char *nm[4] = {"uA", "uB", "uD", "uBootT"};
    use(p_comp);
    for (int i = 3; i >= 0; i--) { glActiveTexture(GL_TEXTURE0 + i); glBindTexture(GL_TEXTURE_2D, tx[i]); ui(nm[i], i); }
    glUniform4f(U("uP"), p.boot, p.tear, p.bars, p.fade);
    u1("uExp", exposure); u1("uT", t); u1("uAsp", (float)g_w / g_h); u1("uHgt", g_h);
    glUniform3fv(U("uPal"), 16, &PAL[0].x); full();
}
void gfx_text_draw(const float *v, int n, int w, int h) {
    if (!n) return;
    glViewport(0, 0, w, h); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    use(p_text); glUniform2f(U("uR"), w, h); glBindTexture(GL_TEXTURE_2D, font_tex); ui("uA", 0);
    glBindVertexArray(text_vao); glBindBuffer(GL_ARRAY_BUFFER, text_vbo);
    glBufferData(GL_ARRAY_BUFFER, n * 32, v, GL_STREAM_DRAW); glDrawArrays(GL_TRIANGLES, 0, n);
    glDisable(GL_BLEND);
}
