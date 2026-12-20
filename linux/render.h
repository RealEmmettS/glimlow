#pragma once
#include "journey.h"
#include <epoxy/gl.h>
#include <cstdio>
#include <stdexcept>
namespace sf {
inline const char* vertex=R"(#version 330 core
out vec2 coord;
void main(){
    coord=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2));
    gl_Position=vec4(coord*2.-1.,0.,1.);
})";
inline const char* fragment=
#include "glsl.h"
;
struct GL {
    GLuint program=0,vao=0,framebuffer=0,color=0,query=0;
    GLint uniforms[sizeof(Frame)/sizeof(Vec4)]{};
    bool pending=false;
    Size last{};
    Quality quality;
    void init(){
        program=glCreateProgram();
        char log[4096]{};
        GLint ok=0;
        for(auto type:{GL_VERTEX_SHADER,GL_FRAGMENT_SHADER}){
            GLuint shader=glCreateShader(type);
            auto code=type==GL_VERTEX_SHADER?vertex:fragment;
            glShaderSource(shader,1,&code,nullptr);glCompileShader(shader);
            glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
            if(!ok){glGetShaderInfoLog(shader,sizeof log,nullptr,log);throw std::runtime_error(log);}
            glAttachShader(program,shader);glDeleteShader(shader);
        }
        glLinkProgram(program);glGetProgramiv(program,GL_LINK_STATUS,&ok);
        if(!ok){glGetProgramInfoLog(program,sizeof log,nullptr,log);throw std::runtime_error(log);}
        int i=0;
        for(auto name:{"view","camera","waves","flow","tint","accents","ui","morph","extra","theme","groupA","groupB","groupC","motion","sound"})
            uniforms[i++]=glGetUniformLocation(program,name);
        glGenVertexArrays(1,&vao);glGenQueries(1,&query);
        glGenFramebuffers(1,&framebuffer);glGenRenderbuffers(1,&color);
    }
    void release(){
        glDeleteFramebuffers(1,&framebuffer);glDeleteRenderbuffers(1,&color);
        glDeleteQueries(1,&query);glDeleteVertexArrays(1,&vao);glDeleteProgram(program);
        *this=GL{};
    }
    void draw(int width,int height,const Frame& f){
        if(!program) init();
        GLint target;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&target);
        auto size=resolution(width,height,quality.scale);
        glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);
        if(size.w!=last.w || size.h!=last.h){
            glBindRenderbuffer(GL_RENDERBUFFER,color);
            glRenderbufferStorage(GL_RENDERBUFFER,GL_RGBA8,size.w,size.h);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,color);
            if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) throw std::runtime_error("incomplete framebuffer");
            last=size;
        }
        if(pending){
            GLint ready=0;glGetQueryObjectiv(query,GL_QUERY_RESULT_AVAILABLE,&ready);
            if(ready) {
                GLuint64 ns;glGetQueryObjectui64v(query,GL_QUERY_RESULT,&ns);
                quality.sample(ns/1.e6);pending=false;
            }
        }
        glDisable(GL_DEPTH_TEST);glDisable(GL_BLEND);glDisable(GL_SCISSOR_TEST);
        glViewport(0,0,size.w,size.h);
        glUseProgram(program);glBindVertexArray(vao);
        int index=0;
        for(auto v:{f.view,f.camera,f.waves,f.flow,f.tint,f.accents,f.ui,f.mix,f.extra,f.theme,f.groupA,f.groupB,f.groupC,f.motion,f.sound})
            glUniform4f(uniforms[index++],v.x,v.y,v.z,v.w);
        if(!pending) glBeginQuery(GL_TIME_ELAPSED,query);
        glDrawArrays(GL_TRIANGLES,0,3);
        if(!pending) {glEndQuery(GL_TIME_ELAPSED);pending=true;}
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,target);
        glBlitFramebuffer(0,0,size.w,size.h,0,0,width,height,GL_COLOR_BUFFER_BIT,GL_LINEAR);
        glBindFramebuffer(GL_FRAMEBUFFER,target);
    }
};
}
