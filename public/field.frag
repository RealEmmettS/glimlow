#version 300 es
precision highp float;
// Generated from src/art.hlsl by tools/shaders.py.
uniform vec4 view, camera, waves, flow, tint, accents, ui, morph, extra, theme;
in vec2 coord;
out vec4 frag;
float saturate(float x){ return clamp(x,0.,1.); }
vec2 rotate(vec2 p, vec2 cs) {
    return p*cs.x + vec2(-p.y,p.x)*cs.y;
}
vec2 plane(vec2 uv) {
    return (2.0*uv-1.0)*vec2(max(1.0,view.x),max(1.0,1.0/view.x));
}
vec3 lagoon() { return mix(vec3(.014,.81,.78),vec3(.09,.48,1.0),tint.x); }
vec3 iris() { return mix(vec3(.37,.16,.94),vec3(.9,.14,.46),tint.y); }
vec3 honey() { return mix(vec3(1.0,.52,.25),vec3(1.0,.80,.52),tint.z); }
vec4 presentArt(vec2 uv,vec3 c) {
    // Soft shoulder prevents hot regions from clipping to white.
    c=max(c,0.0);
    c=c*c/(.52+c*c) * .83;
    if(theme.y>0.0) {
        // Preserve the intensity contours. Original pigments steer nearby
        // hues, with cooler shadows, warmer glints and a slow tidal drift.
        float peak=max(max(c.x,c.y),c.z);
        float floorColor=min(min(c.x,c.y),c.z);
        float chroma=(peak-floorColor)/max(.001,peak);
        float pigment=dot(c,vec3(-.039,.052,-.013))/max(.001,peak);
        float hue=theme.x+.8*pigment+.103*(smoothstep(.1,.76,peak)-.47)
            +.015*accents.x+.01*waves.z;
        hue+=.073*smoothstep(.62,.84,peak);
        vec3 wheel=clamp(abs(fract(hue+vec3(0.0,.666667,.333333))*6.0-3.0)-1.0,0.0,1.0);
        float saturation=saturate(.42+.59*chroma-.21*peak);
        vec3 dye=mix(vec3(1.0,1.0,1.0),wheel,saturation);
        c=mix(c,peak*dye,theme.y*(.96-.12*chroma));
    }
    c+=vec3(.009,.015,.038);
    c*=view.y;
    if (ui.w>0.0) {
        vec2 p=abs((uv-vec2(1.0,0.0))*ui.xy+vec2(34.0,-34.0));
        float circle=1.0-smoothstep(18.3,19.4,length(p));
        c=mix(c,vec3(.025,.04,.065),(.56+.28*ui.z)*circle);
        float outer=max(p.x,p.y);
        float inner=min(p.x,p.y);
        float corner=max(abs(outer-6.8)-.98,2.1-inner);
        c=mix(c,vec3(.98,.97,.95),(.89+.11*ui.z)*(1.0-smoothstep(-.5,.5,corner)));
    }
    return vec4(c,1.0);
}

// One evolving orbit per pixel. w is a point on an edge of the simplex
// (inversion, polygon fold, quadratic). FXC specializes each edge so the absent
// transform, distance metrics and unused iterations are eliminated at build time.
vec2 stepOrbit(vec2 z, vec3 w, vec2 k) {
    float r2=dot(z,z);
    vec2 inversion=rotate(sqrt(z*z+.0025)/(r2+.115),flow.xy)
                      -vec2(.79+.14*waves.y,.65+.14*waves.z);
    vec2 q=abs(z);
    q=vec2(max(q.x,q.y),min(q.x,q.y));
    vec2 folded=rotate(q,flow.xy)*(1.57+.067*waves.x)
                  -vec2(1.17+.12*waves.w,.43+.12*waves.z);
    // Limit an escaped quadratic orbit before combining maps. The limiter
    // is exactly one inside the escape radius, including all visible branches.
    vec2 square=vec2(z.x*z.x-z.y*z.y,2.0*z.x*z.y)*min(1.0,16.0/max(.0001,r2))+k;
    return inversion*w.x + folded*w.y + square*w.z;
}
vec3 field(vec2 uv,vec3 w) {
    vec2 p=plane(uv);
    float scale=dot(w,vec3(.83+.085*waves.x,.72+.09*waves.y,.56+.135*waves.x));
    vec2 z=rotate(p*scale,camera.xy)+mix(camera.zw,rotate(camera.zw,camera.xy),w.y);
    vec2 k=vec2(-.791+.009*waves.y,.156+.016*waves.z);
    vec3 c=vec3(0.0,0.0,0.0);
    float body=0.0,glow=0.0,weight=1.0;
    float halo=0.0,filigree=0.0,fog=0.0,deriv=.0015,edge=0.0,falloff=1.0;
    float live=1.0;
    for(int n=0;n<8;n++) {
        // When approaching Julia's map, propagate the local magnification.
        // Limit it outside the visible orbit, even when the other map folds back in.
        deriv=min(1.0e9,deriv*mix(1.0,4.0*dot(z,z),w.z));
        z=stepOrbit(z,w,k);
        float r2=dot(z,z);
        vec2 q=abs(z);
        float ring=length(z)-(.59+.09*waves.w);
        float hex=max(q.x*.866+q.y*.5,q.y)-.43;
        float d=mix(ring,hex,w.y);
        float grad=max(.0002,fwidth(d));
        float v=abs(d);
        float haze=.028/(.028+v*v);
        float filament=.012/(.012+v+grad);
        float glint=.003/(.003+abs(v-.045)+grad);
        float side=saturate(.5+1.46*z.x+.52*z.y);
        vec3 dye=mix(lagoon(),iris(),side);
        dye=mix(dye,honey(),saturate((z.y-.18)*1.8+tint.w*.28));
        float detail=(1.0/(1.0+grad*4.0));
        float silk=detail*(1.26*filament+.09*haze+.31*glint);
        body+=weight*haze*detail;
        float line1=.009/(v+max(.001,grad)+.009);
        float line2=.004/(abs(d+.059)+max(.001,grad)+.004);
        float facet=saturate(.5-d*5.0)*saturate(.58+.8*z.y+.3*z.x);
        vec3 rim=mix(lagoon(),iris(),saturate(.42+1.32*z.y+.21*accents.z));
        rim+=vec3(.025,.075,.045);
        rim=mix(rim,honey(),saturate((z.x-.24)*5.0+.2*waves.x));
        float prism=(float(n)<6.0?.95:0.0)*(2.45*line1+.93*line2+.32*facet);
        if(float(n)<6.0) glow+=.95*weight*facet;
        c+=weight*mix(dye,rim,w.y)*(w.x*silk+w.y*prism);
        // Some intermediate maps converge. Shorten their luminous tail so the
        // same contour cannot build up into a large bright plateau.
        weight*=mix(.87,.86,w.y)*(1.0-.82*w.x*w.y);

        live*=1.0-smoothstep(9.0,16.0,r2);
        float attenuation=live*falloff/(1.0+deriv*.015);
        halo+=attenuation*.022/(.022+abs(r2-(.75+.22*waves.w)));
        filigree+=attenuation*.014/(.014+abs(dot(z,flow.zw)-.36));
        edge+=falloff*live-attenuation;
        fog+=falloff*live/(1.0+r2);
        falloff*=.934;
    }
    c*=mix(.39+.38*body,.86+.19*glow,w.y);

    // Grow the deeper branches only once the orbit is mostly quadratic.
    // The first eight steps above provide their seed, including during morphs.
    if(w.z>0.0) {
        falloff*=live*smoothstep(.60,1.0,w.z);
        for(int j=8;j<38;j++) {
            if(falloff<.0001) break;
            deriv=min(1.0e9,deriv*4.0*dot(z,z));
            z=vec2(z.x*z.x-z.y*z.y,2.0*z.x*z.y)+k;
            float r2=dot(z,z);
            if(r2>16.0) break;
            falloff*=1.0-smoothstep(9.0,16.0,r2);
            float attenuation=falloff/(1.0+deriv*.015);
            halo+=attenuation*.022/(.022+abs(r2-(.75+.22*waves.w)));
            filigree+=attenuation*.014/(.014+abs(dot(z,flow.zw)-.36));
            edge+=falloff-attenuation;
            fog+=falloff/(1.0+r2);
            falloff*=.934;
        }
        vec3 depth=lagoon()*halo*.53 + iris()*filigree*.54 + vec3(.011,.023,.054)*fog;
        depth*=1.0-.66*smoothstep(4.0,9.0,fog);
        depth+=mix(lagoon(),honey(),saturate(.34+waves.x*.42+halo*.28))*.56*edge;
        c+=w.z*depth;
    }
    return c;
}

// Newton iteration for z^4.0 = a. Trace each approach to the four roots.
vec3 bloom(vec2 p) {
    vec2 z=rotate(p*(1.24+.24*waves.w),camera.xy)+camera.zw;
    vec3 c=vec3(0.0,0.0,0.0);
    float weight=1.0;
    for(int n=0;n<15;n++) {
        vec2 z2=vec2(z.x*z.x-z.y*z.y,2.0*z.x*z.y);
        vec2 z3=vec2(dot(z2,vec2(z.x,-z.y)),dot(z2,z.yx));
        vec2 inv=rotate(vec2(z3.x,-z3.y),flow.zw)/max(.001,dot(z3,z3));
        z=z*.75+inv*.25;
        float d=length(z)-(.86+.09*waves.x);
        float a=abs(z.x*z.y+.19*waves.z);
        float petal=.016/(.016+abs(d)+fwidth(d));
        float vein=.006/(.006+abs(a-.33)+fwidth(a));
        vec3 dye=mix(vec3(.35,.11,.95),vec3(1.0,.28,.48),saturate(.5+z.y*.6));
        c+=weight*(dye*(petal*1.5+.06/(1.0+60.0*d*d))+honey()*vein*.84);
        weight*=.83;
    }
    return c;
}
// The Burning Ship filaments end at k.y = 0. Fit the rotated viewport
// inside the negative half-plane, preserving the same scale on both axes.
vec2 emberCamera(vec2 p) {
    float reach=dot(plane(vec2(1.0,1.0)),abs(flow.yx));
    float span=.021+.004*waves.z;
    vec2 center=vec2(-1.760+.011*waves.x,-.030+.003*waves.w);
    return center+rotate(p,flow.xy)*(span/reach);
}
vec3 ember(vec2 p) {
    vec2 k=emberCamera(p);
    vec2 z=vec2(0.0,0.0);
    vec3 c=vec3(0.0,0.0,0.0);
    float fuel=1.0;
    for(int n=0;n<48;n++) {
        z=abs(z);
        z=vec2(z.x*z.x-z.y*z.y,2.0*z.x*z.y)+k;
        float r=dot(z,z);
        if(r>16.0) break;
        float d=abs(z.y+.04+.018*waves.y);
        float v=abs(r-.8-.12*waves.z);
        vec3 dye=mix(vec3(.22,.037,.085),vec3(1.0,.33,.035),saturate(d*5.0));
        if(float(n)>3.0) c+=fuel*(dye*(.005/(.005+d)+.09/(1.0+v*10.0))
            +vec3(1.0,.62,.13)*(.00072/(.00072+abs(d-.028))));
        fuel*=.93;
    }
    return c*.67;
}
// Phoenix recurrence. A delayed copy of z bends the Julia branches back inward.
vec3 echo(vec2 p) {
    vec2 z=rotate(p*(.83+.12*waves.z),camera.xy)+camera.zw;
    vec2 last=vec2(0.0,0.0);
    vec3 c=vec3(0.0,0.0,0.0);
    float energy=1.0;
    for(int n=0;n<44;n++) {
        vec2 next=vec2(z.x*z.x-z.y*z.y,2.0*z.x*z.y)
            +vec2(.566+.018*waves.x,.014*waves.w)-last*(.484+.035*waves.y);
        last=z;
        z=next;
        float r=dot(z,z);
        if(r>9.0) break;
        float arc=abs(length(z-vec2(.28,.1*waves.w))-.54);
        float d=abs(dot(z,flow.zw)-.18);
        vec3 dye=mix(vec3(.02,.48,.57),vec3(.56,.98,.62),saturate(.45+z.y));
        c+=energy*(dye*(.010/(.010+arc))+.48*iris()*(.008/(.008+d)));
        energy*=.897;
    }
    return c;
}
vec4 compose(vec2 uv,vec3 base,vec3 more) {
    vec2 p=plane(uv);
    float amount=base.x+base.y+base.z;
    vec3 c=vec3(0.0,0.0,0.0);
    if(amount>0.0) c=field(uv,base/max(.000001,amount))*amount;
    if(more.x>0.0) c+=bloom(p)*more.x;
    if(more.y>0.0) c+=ember(p)*more.y;
    if(more.z>0.0) c+=echo(p)*more.z;
    return presentArt(uv,c);
}
void main(){ frag=compose(vec2(coord.x,1.-coord.y),morph.xyz,extra.xyz); }
