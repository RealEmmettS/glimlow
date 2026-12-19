// Each pixel is a pure function of its location and ten small per-frame vectors.
cbuffer Scene : register(b0) {
    float4 view;     // physical aspect ratio, brightness, slow oscillators
    float4 camera;   // rotation and offset
    float4 waves;
    float4 flow;     // two more rotations
    float4 tint;
    float4 accents;
    float4 ui;       // window size in DIPs, hover and visibility
    float4 morph;
    float4 extra;
    float4 theme;    // preferred hue in turns, strength (zero preserves original colors)
};
struct Pixel { float4 pos: SV_Position; float2 uv: TEXCOORD0; };
Pixel Vertex(uint id: SV_VertexID) {
    Pixel o;
    o.uv=float2((id<<1)&2, id&2);
    o.pos=float4(o.uv*float2(2,-2)+float2(-1,1),0,1);
    return o;
}
float2 rotate(float2 p, float2 cs) {
    return p*cs.x + float2(-p.y,p.x)*cs.y;
}
float2 plane(float2 uv) {
    return (2*uv-1)*float2(max(1,view.x),max(1,1/view.x));
}
float3 lagoon() { return lerp(float3(.014,.81,.78),float3(.09,.48,1),tint.x); }
float3 iris() { return lerp(float3(.37,.16,.94),float3(.9,.14,.46),tint.y); }
float3 honey() { return lerp(float3(1,.52,.25),float3(1,.80,.52),tint.z); }
float4 presentArt(Pixel i,float3 c) {
    // Soft shoulder prevents hot regions from clipping to white.
    c=max(c,0);
    c=c*c/(.52+c*c) * .83;
    [branch] if(theme.y>0) {
        // Preserve the intensity contours. Original pigments steer nearby
        // hues, with cooler shadows, warmer glints and a slow tidal drift.
        float peak=max(max(c.x,c.y),c.z);
        float floorColor=min(min(c.x,c.y),c.z);
        float chroma=(peak-floorColor)/max(.001,peak);
        float pigment=dot(c,float3(-.039,.052,-.013))/max(.001,peak);
        float hue=theme.x+.8*pigment+.103*(smoothstep(.1,.76,peak)-.47)
            +.015*accents.x+.01*waves.z;
        hue+=.073*smoothstep(.62,.84,peak);
        float3 wheel=clamp(abs(frac(hue+float3(0,.666667,.333333))*6-3)-1,0,1);
        float saturation=saturate(.42+.59*chroma-.21*peak);
        float3 dye=lerp(float3(1,1,1),wheel,saturation);
        c=lerp(c,peak*dye,theme.y*(.96-.12*chroma));
    }
    c+=float3(.009,.015,.038);
    c*=view.y;
    [branch] if (ui.w>0) {
        float2 p=abs((i.uv-float2(1,0))*ui.xy+float2(34,-34));
        float circle=1-smoothstep(18.3,19.4,length(p));
        c=lerp(c,float3(.025,.04,.065),(.56+.28*ui.z)*circle);
        float outer=max(p.x,p.y);
        float inner=min(p.x,p.y);
        float corner=max(abs(outer-6.8)-.98,2.1-inner);
        c=lerp(c,float3(.98,.97,.95),(.89+.11*ui.z)*(1-smoothstep(-.5,.5,corner)));
    }
    return float4(c,1);
}

// One evolving orbit per pixel. w is a point on an edge of the simplex
// (inversion, polygon fold, quadratic). FXC specializes each edge so the absent
// transform, distance metrics and unused iterations are eliminated at build time.
float2 stepOrbit(float2 z, float3 w, float2 k) {
    float r2=dot(z,z);
    float2 inversion=rotate(sqrt(z*z+.0025)/(r2+.115),flow.xy)
                      -float2(.79+.14*waves.y,.65+.14*waves.z);
    float2 q=abs(z);
    q=float2(max(q.x,q.y),min(q.x,q.y));
    float2 folded=rotate(q,flow.xy)*(1.57+.067*waves.x)
                  -float2(1.17+.12*waves.w,.43+.12*waves.z);
    // Limit an escaped quadratic orbit before combining maps. The limiter
    // is exactly one inside the escape radius, including all visible branches.
    float2 square=float2(z.x*z.x-z.y*z.y,2*z.x*z.y)*min(1,16/max(.0001,r2))+k;
    return inversion*w.x + folded*w.y + square*w.z;
}
float3 field(Pixel i,float3 w) {
    float2 p=plane(i.uv);
    float scale=dot(w,float3(.83+.085*waves.x,.72+.09*waves.y,.56+.135*waves.x));
    float2 z=rotate(p*scale,camera.xy)+lerp(camera.zw,rotate(camera.zw,camera.xy),w.y);
    float2 k=float2(-.791+.009*waves.y,.156+.016*waves.z);
    float3 c=float3(0,0,0);
    float body=0,glow=0,weight=1;
    float halo=0,filigree=0,fog=0,deriv=.0015,edge=0,falloff=1;
    float live=1;
    [unroll] for(int n=0;n<8;n++) {
        // When approaching Julia's map, propagate the local magnification.
        // Limit it outside the visible orbit, even when the other map folds back in.
        deriv=min(1e9,deriv*lerp(1,4*dot(z,z),w.z));
        z=stepOrbit(z,w,k);
        float r2=dot(z,z);
        float2 q=abs(z);
        float ring=length(z)-(.59+.09*waves.w);
        float hex=max(q.x*.866+q.y*.5,q.y)-.43;
        float d=lerp(ring,hex,w.y);
        float grad=max(.0002,fwidth(d));
        float v=abs(d);
        float haze=.028/(.028+v*v);
        float filament=.012/(.012+v+grad);
        float glint=.003/(.003+abs(v-.045)+grad);
        float side=saturate(.5+1.46*z.x+.52*z.y);
        float3 dye=lerp(lagoon(),iris(),side);
        dye=lerp(dye,honey(),saturate((z.y-.18)*1.8+tint.w*.28));
        float detail=rcp(1+grad*4);
        float silk=detail*(1.26*filament+.09*haze+.31*glint);
        body+=weight*haze*detail;
        float line1=.009/(v+max(.001,grad)+.009);
        float line2=.004/(abs(d+.059)+max(.001,grad)+.004);
        float facet=saturate(.5-d*5)*saturate(.58+.8*z.y+.3*z.x);
        float3 rim=lerp(lagoon(),iris(),saturate(.42+1.32*z.y+.21*accents.z));
        rim+=float3(.025,.075,.045);
        rim=lerp(rim,honey(),saturate((z.x-.24)*5+.2*waves.x));
        float prism=(n<6?.95:0)*(2.45*line1+.93*line2+.32*facet);
        if(n<6) glow+=.95*weight*facet;
        c+=weight*lerp(dye,rim,w.y)*(w.x*silk+w.y*prism);
        // Some intermediate maps converge. Shorten their luminous tail so the
        // same contour cannot build up into a large bright plateau.
        weight*=lerp(.87,.86,w.y)*(1-.82*w.x*w.y);

        live*=1-smoothstep(9,16,r2);
        float attenuation=live*falloff/(1+deriv*.015);
        halo+=attenuation*.022/(.022+abs(r2-(.75+.22*waves.w)));
        filigree+=attenuation*.014/(.014+abs(dot(z,flow.zw)-.36));
        edge+=falloff*live-attenuation;
        fog+=falloff*live/(1+r2);
        falloff*=.934;
    }
    c*=lerp(.39+.38*body,.86+.19*glow,w.y);

    // Grow the deeper branches only once the orbit is mostly quadratic.
    // The first eight steps above provide their seed, including during morphs.
    if(w.z>0) {
        falloff*=live*smoothstep(.60,1,w.z);
        [loop] for(int j=8;j<38;j++) {
            if(falloff<.0001) break;
            deriv=min(1e9,deriv*4*dot(z,z));
            z=float2(z.x*z.x-z.y*z.y,2*z.x*z.y)+k;
            float r2=dot(z,z);
            if(r2>16) break;
            falloff*=1-smoothstep(9,16,r2);
            float attenuation=falloff/(1+deriv*.015);
            halo+=attenuation*.022/(.022+abs(r2-(.75+.22*waves.w)));
            filigree+=attenuation*.014/(.014+abs(dot(z,flow.zw)-.36));
            edge+=falloff-attenuation;
            fog+=falloff/(1+r2);
            falloff*=.934;
        }
        float3 depth=lagoon()*halo*.53 + iris()*filigree*.54 + float3(.011,.023,.054)*fog;
        depth*=1-.66*smoothstep(4,9,fog);
        depth+=lerp(lagoon(),honey(),saturate(.34+waves.x*.42+halo*.28))*.56*edge;
        c+=w.z*depth;
    }
    return c;
}

// Newton iteration for z^4 = a. Trace each approach to the four roots.
float3 bloom(float2 p) {
    float2 z=rotate(p*(1.24+.24*waves.w),camera.xy)+camera.zw;
    float3 c=float3(0,0,0);
    float weight=1;
    [unroll] for(int n=0;n<15;n++) {
        float2 z2=float2(z.x*z.x-z.y*z.y,2*z.x*z.y);
        float2 z3=float2(dot(z2,float2(z.x,-z.y)),dot(z2,z.yx));
        float2 inv=rotate(float2(z3.x,-z3.y),flow.zw)/max(.001,dot(z3,z3));
        z=z*.75+inv*.25;
        float d=length(z)-(.86+.09*waves.x);
        float a=abs(z.x*z.y+.19*waves.z);
        float petal=.016/(.016+abs(d)+fwidth(d));
        float vein=.006/(.006+abs(a-.33)+fwidth(a));
        float3 dye=lerp(float3(.35,.11,.95),float3(1,.28,.48),saturate(.5+z.y*.6));
        c+=weight*(dye*(petal*1.5+.06/(1+60*d*d))+honey()*vein*.84);
        weight*=.83;
    }
    return c;
}
// The Burning Ship filaments end at k.y = 0. Fit the rotated viewport
// inside the negative half-plane, preserving the same scale on both axes.
float2 emberCamera(float2 p) {
    float reach=dot(plane(float2(1,1)),abs(flow.yx));
    float span=.021+.004*waves.z;
    float2 center=float2(-1.760+.011*waves.x,-.030+.003*waves.w);
    return center+rotate(p,flow.xy)*(span/reach);
}
float3 ember(float2 p) {
    float2 k=emberCamera(p);
    float2 z=float2(0,0);
    float3 c=float3(0,0,0);
    float fuel=1;
    [loop] for(int n=0;n<48;n++) {
        z=abs(z);
        z=float2(z.x*z.x-z.y*z.y,2*z.x*z.y)+k;
        float r=dot(z,z);
        if(r>16) break;
        float d=abs(z.y+.04+.018*waves.y);
        float v=abs(r-.8-.12*waves.z);
        float3 dye=lerp(float3(.22,.037,.085),float3(1,.33,.035),saturate(d*5));
        if(n>3) c+=fuel*(dye*(.005/(.005+d)+.09/(1+v*10))
            +float3(1,.62,.13)*(.00072/(.00072+abs(d-.028))));
        fuel*=.93;
    }
    return c*.67;
}
// Phoenix recurrence. A delayed copy of z bends the Julia branches back inward.
float3 echo(float2 p) {
    float2 z=rotate(p*(.83+.12*waves.z),camera.xy)+camera.zw;
    float2 last=float2(0,0);
    float3 c=float3(0,0,0);
    float energy=1;
    [loop] for(int n=0;n<44;n++) {
        float2 next=float2(z.x*z.x-z.y*z.y,2*z.x*z.y)
            +float2(.566+.018*waves.x,.014*waves.w)-last*(.484+.035*waves.y);
        last=z;
        z=next;
        float r=dot(z,z);
        if(r>9) break;
        float arc=abs(length(z-float2(.28,.1*waves.w))-.54);
        float d=abs(dot(z,flow.zw)-.18);
        float3 dye=lerp(float3(.02,.48,.57),float3(.56,.98,.62),saturate(.45+z.y));
        c+=energy*(dye*(.010/(.010+arc))+.48*iris()*(.008/(.008+d)));
        energy*=.897;
    }
    return c;
}
float4 compose(Pixel i,float3 base,float3 more) {
    float2 p=plane(i.uv);
    float amount=base.x+base.y+base.z;
    float3 c=float3(0,0,0);
    if(amount>0) c=field(i,base/max(.000001,amount))*amount;
    if(more.x>0) c+=bloom(p)*more.x;
    if(more.y>0) c+=ember(p)*more.y;
    if(more.z>0) c+=echo(p)*more.z;
    return presentArt(i,c);
}
// Native entry points
float4 Silk(Pixel i): SV_Target {return presentArt(i,field(i,float3(1,0,0)));}
float4 Prism(Pixel i): SV_Target {return presentArt(i,field(i,float3(0,1,0)));}
float4 Abyss(Pixel i): SV_Target {return presentArt(i,field(i,float3(0,0,1)));}
float4 Bloom(Pixel i): SV_Target {return presentArt(i,bloom(plane(i.uv)));}
float4 Ember(Pixel i): SV_Target {return presentArt(i,ember(plane(i.uv)));}
float4 Echo(Pixel i): SV_Target {return presentArt(i,echo(plane(i.uv)));}
float4 Mixed(Pixel i): SV_Target {return compose(i,morph.xyz,extra.xyz);}
