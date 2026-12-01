#include <android_native_app_glue.h>
#include <android/log.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <cmath>
#include <vector>
#include <cstdint>
#include <algorithm>

#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "VenturaState", __VA_ARGS__)
struct V3 { float x,y,z; };
struct V4 { float x,y,z,w; };
struct M4 { float v[16]; };
static M4 identity(){ M4 m{}; m.v[0]=m.v[5]=m.v[10]=m.v[15]=1; return m; }
static M4 mul(const M4&a,const M4&b){ M4 r{}; for(int c=0;c<4;c++)for(int row=0;row<4;row++)for(int k=0;k<4;k++)r.v[c*4+row]+=a.v[k*4+row]*b.v[c*4+k]; return r; }
static M4 perspective(float f,float aspect,float n,float z){ M4 m{}; float q=1.f/std::tan(f*.5f); m.v[0]=q/aspect;m.v[5]=q;m.v[10]=(z+n)/(n-z);m.v[11]=-1;m.v[14]=(2*z*n)/(n-z);return m; }
static M4 lookAt(V3 eye,V3 at){
 V3 f{at.x-eye.x,at.y-eye.y,at.z-eye.z}; float fl=std::sqrt(f.x*f.x+f.y*f.y+f.z*f.z); f={f.x/fl,f.y/fl,f.z/fl};
 V3 up{0,1,0}; V3 s{f.y*up.z-f.z*up.y,f.z*up.x-f.x*up.z,f.x*up.y-f.y*up.x}; float sl=std::sqrt(s.x*s.x+s.y*s.y+s.z*s.z); s={s.x/sl,s.y/sl,s.z/sl};
 V3 u{s.y*f.z-s.z*f.y,s.z*f.x-s.x*f.z,s.x*f.y-s.y*f.x};
 M4 m=identity(); m.v[0]=s.x;m.v[4]=s.y;m.v[8]=s.z;m.v[1]=u.x;m.v[5]=u.y;m.v[9]=u.z;m.v[2]=-f.x;m.v[6]=-f.y;m.v[10]=-f.z;
 m.v[12]=-(s.x*eye.x+s.y*eye.y+s.z*eye.z);m.v[13]=-(u.x*eye.x+u.y*eye.y+u.z*eye.z);m.v[14]=(f.x*eye.x+f.y*eye.y+f.z*eye.z);return m;
}
struct Vertex { float p[3]; float c[3]; };
static std::vector<Vertex> verts;
static void tri(V3 a,V3 b,V3 c,float r,float g,float bl){ verts.push_back({{a.x,a.y,a.z},{r,g,bl}});verts.push_back({{b.x,b.y,b.z},{r,g,bl}});verts.push_back({{c.x,c.y,c.z},{r,g,bl}}); }
static void quad(V3 a,V3 b,V3 c,V3 d,float r,float g,float bl){tri(a,b,c,r,g,bl);tri(a,c,d,r,g,bl);}
static void box(float x,float y,float z,float sx,float sy,float sz,float r,float g,float b){
 float x0=x-sx/2,x1=x+sx/2,y0=y,y1=y+sy,z0=z-sz/2,z1=z+sz/2;
 V3 a{x0,y0,z0},bb{x1,y0,z0},c{x1,y1,z0},d{x0,y1,z0},e{x0,y0,z1},f{x1,y0,z1},h{x1,y1,z1},i{x0,y1,z1};
 quad(a,bb,c,d,r,g,b);quad(f,e,i,h,r,g,b);quad(e,a,d,i,r,g,b);quad(bb,f,h,c,r,g,b);quad(d,c,h,i,r,g,b);quad(e,f,bb,a,r,g,b);
}
static void sphere(float x,float y,float z,float radius,int rings,int seg,float r,float g,float b){
 for(int iy=0;iy<rings;iy++){float a0=-1.5707963f+3.1415926f*iy/rings,a1=-1.5707963f+3.1415926f*(iy+1)/rings;
 for(int ix=0;ix<seg;ix++){float t0=6.2831853f*ix/seg,t1=6.2831853f*(ix+1)/seg;
 auto p=[&](float a,float t){return V3{x+radius*std::cos(a)*std::cos(t),y+radius*std::sin(a),z+radius*std::cos(a)*std::sin(t)};};
 V3 p0=p(a0,t0),p1=p(a0,t1),p2=p(a1,t1),p3=p(a1,t0);quad(p0,p1,p2,p3,r,g,b);
 }}
}
static void cylinder(float x,float z,float y0,float y1,float rad,int seg,float r,float g,float b){
 for(int i=0;i<seg;i++){float a=6.2831853f*i/seg,bb=6.2831853f*(i+1)/seg;V3 p0{x+rad*std::cos(a),y0,z+rad*std::sin(a)},p1{x+rad*std::cos(bb),y0,z+rad*std::sin(bb)},p2{x+rad*std::cos(bb),y1,z+rad*std::sin(bb)},p3{x+rad*std::cos(a),y1,z+rad*std::sin(a)};quad(p0,p1,p2,p3,r,g,b);}
}
static GLuint program=0,vbo=0; static GLint mvpLoc=-1; static int width=1,height=1;
static const char* vs="#version 300 es\nlayout(location=0) in vec3 aPos;layout(location=1) in vec3 aColor;uniform mat4 uMVP;out vec3 vColor;void main(){gl_Position=uMVP*vec4(aPos,1.0);vColor=aColor;}";
static const char* fs="#version 300 es\nprecision mediump float;in vec3 vColor;out vec4 outColor;void main(){outColor=vec4(vColor,1.0);}";
static GLuint compile(GLenum type,const char*src){GLuint s=glCreateShader(type);glShaderSource(s,1,&src,nullptr);glCompileShader(s);GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);if(!ok){char log[1024];glGetShaderInfoLog(s,1024,nullptr,log);LOGE("shader: %s",log);glDeleteShader(s);return 0;}return s;}
static bool initGL(){
 GLuint a=compile(GL_VERTEX_SHADER,vs),b=compile(GL_FRAGMENT_SHADER,fs);if(!a||!b)return false;
 program=glCreateProgram();glAttachShader(program,a);glAttachShader(program,b);glLinkProgram(program);glDeleteShader(a);glDeleteShader(b);GLint ok=0;glGetProgramiv(program,GL_LINK_STATUS,&ok);if(!ok)return false;
 mvpLoc=glGetUniformLocation(program,"uMVP");glGenBuffers(1,&vbo);
 verts.clear();
 // snow ground slab
 box(0,-0.28f,0,48,.5f,48,.78f,.84f,.88f);
 // road strip
 box(0,-.015f,0,5,.04f,42,.35f,.39f,.42f);
 // single house, snow roof
 box(0,0.0f,-9,7,3.8f,6,.47f,.40f,.34f);
 box(0,4.0f,-9,7.5f,.45f,6.5f,.91f,.94f,.96f);
 box(0,2.0f,-5.94f,1.25f,2.2f,.12f,.20f,.14f,.12f);
 // large and small lookout towers
 cylinder(10, -8,0,8.5f,1.15f,32,.48f,.49f,.50f);
 cylinder(10, -8,8.5f,9.1f,1.65f,32,.37f,.39f,.41f);
 cylinder(-10,-13,0,5.2f,.78f,28,.48f,.49f,.50f);
 cylinder(-10,-13,5.2f,5.7f,1.1f,28,.37f,.39f,.41f);
 // winter trees, trunk + layered snow crowns (smooth spheres)
 const float trees[][2]={{-15,-4},{-17,3},{-14,12},{15,2},{17,10},{-7,16},{8,16},{18,-16},{-17,-17}};
 for(auto &t:trees){cylinder(t[0],t[1],0,2.2f,.24f,16,.27f,.22f,.17f);sphere(t[0],2.7f,t[1],1.45f,12,20,.78f,.84f,.88f);sphere(t[0],3.7f,t[1],1.1f,12,20,.88f,.92f,.95f);}
 glBindBuffer(GL_ARRAY_BUFFER,vbo);glBufferData(GL_ARRAY_BUFFER,verts.size()*sizeof(Vertex),verts.data(),GL_STATIC_DRAW);
 glUseProgram(program);glEnableVertexAttribArray(0);glEnableVertexAttribArray(1);
 glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)0);glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)(sizeof(float)*3));
 glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDisable(GL_CULL_FACE);return true;
}
static float playerX=0,playerZ=5,joyX=0,joyY=0;static bool dragging=false;static float joyStartX=0,joyStartY=0;
static void drawFrame(){
 glViewport(0,0,width,height);glClearColor(.91f,.94f,.97f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
 if(!program)return;
 V3 eye{playerX+0,5.2f,playerZ+10.5f},target{playerX,1.4f,playerZ-1.0f};
 M4 vp=mul(perspective(1.05f,(float)width/(float)std::max(1,height),.1f,120.f),lookAt(eye,target));
 glUseProgram(program);glUniformMatrix4fv(mvpLoc,1,GL_FALSE,vp.v);glDrawArrays(GL_TRIANGLES,0,(GLsizei)verts.size());
}
static int32_t handleInput(android_app* app,AInputEvent* e){
 if(AInputEvent_getType(e)==AINPUT_EVENT_TYPE_MOTION){
  int action=AMotionEvent_getAction(e)&AMOTION_EVENT_ACTION_MASK;float x=AMotionEvent_getX(e,0),y=AMotionEvent_getY(e,0);
  if(action==AMOTION_EVENT_ACTION_DOWN||action==AMOTION_EVENT_ACTION_POINTER_DOWN){if(x<width*.48f&&y>height*.48f){dragging=true;joyStartX=x;joyStartY=y;joyX=joyY=0;}return 1;}
  if(action==AMOTION_EVENT_ACTION_MOVE&&dragging){joyX=std::clamp((x-joyStartX)/90.f,-1.f,1.f);joyY=std::clamp((y-joyStartY)/90.f,-1.f,1.f);return 1;}
  if(action==AMOTION_EVENT_ACTION_UP||action==AMOTION_EVENT_ACTION_POINTER_UP||action==AMOTION_EVENT_ACTION_CANCEL){dragging=false;joyX=joyY=0;return 1;}
 }
 return 0;
}
static void command(android_app* app,int32_t cmd){
 if(cmd==APP_CMD_INIT_WINDOW&&app->window){EGLDisplay d=eglGetDisplay(EGL_DEFAULT_DISPLAY);eglInitialize(d,nullptr,nullptr);const EGLint cfg[]={EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT,EGL_SURFACE_TYPE,EGL_WINDOW_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_DEPTH_SIZE,16,EGL_NONE};EGLConfig c;EGLint n;eglChooseConfig(d,cfg,&c,1,&n);EGLint fmt;eglGetConfigAttrib(d,c,EGL_NATIVE_VISUAL_ID,&fmt);ANativeWindow_setBuffersGeometry(app->window,0,0,fmt);const EGLint ca[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};EGLContext ctx=eglCreateContext(d,c,EGL_NO_CONTEXT,ca);EGLSurface s=eglCreateWindowSurface(d,c,app->window,nullptr);eglMakeCurrent(d,s,s,ctx);eglQuerySurface(d,s,EGL_WIDTH,&width);eglQuerySurface(d,s,EGL_HEIGHT,&height);initGL();app->userData=(void*)new EGLDisplay(d);app->window->flags; }
}
void android_main(android_app* app){
 app->onAppCmd=command;app->onInputEvent=handleInput;
 while(true){int events;android_poll_source* source;while(ALooper_pollAll(0,nullptr,&events,(void**)&source)>=0){if(source)source->process(app,source);if(app->destroyRequested)return;}
  if(app->window){float speed=.055f;playerX+=joyX*speed;playerZ+=joyY*speed;playerX=std::clamp(playerX,-20.f,20.f);playerZ=std::clamp(playerZ,-20.f,20.f);drawFrame();eglSwapBuffers(eglGetCurrentDisplay(),eglGetCurrentSurface(EGL_DRAW));}
 }
}
