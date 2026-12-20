// Each pixel is a pure function of its location and the shared frame.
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
    float4 groupA;   // Aurora, Tide, Nebula
    float4 groupB;   // Mercury, Atlas, Grove
    float4 groupC;   // Eclipse, Ink, Chime
    float4 motion;   // signed Chaos and three continuous oscillators
    float4 sound;    // bass, midrange, treble, onset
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
float detailLevel() { return max(0,motion.x); }
float2 spinPoint(float2 p,float a) { return rotate(p,float2(cos(a),sin(a))); }
// Rotate the center of a small eddy more than its outskirts.
float2 curl(float2 p,float2 center,float radius,float turn) {
    float2 d=p-center;
    return center+spinPoint(d,turn*exp2(-dot(d,d)/(radius*radius)));
}
float4 presentArt(Pixel i,float3 c) {
    // Soft shoulder prevents hot regions from clipping to white.
    c=max(c,0);
    // Ink uses the extra highlight range for pale paper.
    c=c*c/(.52+c*c) * (.83+.17*groupC.y);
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
        saturation*=1-groupC.y*smoothstep(.72,.94,peak);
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
    float fine=detailLevel();
    float swirl=w.z*(fine+.44*sound.y);
    [branch] if(swirl>0) {
        float2 center=float2(.78+.22*waves.z,.36*motion.y);
        p=curl(p,center,.39,swirl*(2.5+motion.z));
        p=curl(p,-center,.33,swirl*(-2+motion.w));
    }
    float scale=dot(w,float3(.83+.085*waves.x,.72+.09*waves.y,.56+.135*waves.x));
    scale*=1-.10*sound.x;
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
        // Split the orbit traps, leaving the orbit itself intact. The two
        // Silk filaments trade sides. Prism opens along mirrored facets.
        float braid=.083*sin(9*z.x+3*z.y+3*motion.y+motion.w);
        float fan=(.26+.15*motion.z)*(q.x-q.y+.16*motion.y);
        float split=(fine+.62*sound.y)*lerp(braid,fan,w.y);
        d+=split-.065*sound.x;
        float grad=max(.0002,fwidth(d));
        float v=abs(d);
        float haze=.028/(.028+v*v);
        float filament=.012/(.012+v+grad);
        float glint=(.003+.006*fine)/(.003+.006*fine+abs(abs(d-2*split)-.045)+grad);
        float side=saturate(.5+1.46*z.x+.52*z.y);
        float3 dye=lerp(lagoon(),iris(),side);
        dye=lerp(dye,honey(),saturate((z.y-.18)*1.8+tint.w*.28));
        float detail=rcp(1+grad*4);
        float silk=detail*(1.26*filament+.09*haze+.31*glint);
        body+=weight*haze*detail;
        float line1=.009/(v+max(.001,grad)+.009);
        float line2=.004/(abs(d+.059-2*split)+max(.001,grad)+.004);
        float facet=saturate(.5-d*5)*saturate(.58+.8*z.y+.3*z.x);
        float3 rim=lerp(lagoon(),iris(),saturate(.42+1.32*z.y+.21*accents.z));
        rim+=float3(.025,.075,.045);
        rim=lerp(rim,honey(),saturate((z.x-.24)*5+.2*waves.x));
        float folds=.008/(.008+abs(d+.12-3*split)+grad);
        float prism=(n<6?.95:0)*(2.45*line1+.93*line2+.32*facet+fine*folds);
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
    return c*(1+.35*sound.z+.18*sound.w);
}

// Newton iteration for z^4 = a. Trace each approach to the four roots.
float3 bloom(float2 p) {
    p*=1-.12*sound.x;
    float2 z=rotate(p*(1.24+.24*waves.w),camera.xy)+camera.zw;
    float3 c=float3(0,0,0);
    float weight=1;
    [unroll] for(int n=0;n<15;n++) {
        float2 z2=float2(z.x*z.x-z.y*z.y,2*z.x*z.y);
        float2 z3=float2(dot(z2,float2(z.x,-z.y)),dot(z2,z.yx));
        float2 inv=rotate(float2(z3.x,-z3.y),flow.zw)/max(.001,dot(z3,z3));
        float opening=saturate(1.8*length(z-inv));
        z=z*.75+inv*.25;
        float petalWave=opening*sin(5*(abs(z.x)-abs(z.y))+motion.y*3+motion.w);
        float d=length(z)-(.86+.09*waves.x+.11*detailLevel()*petalWave);
        float a=abs(z.x*z.y+.19*waves.z+.11*(detailLevel()+sound.y)*petalWave);
        float petal=.016/(.016+abs(d)+fwidth(d));
        float vein=.006/(.006+abs(a-.33)+fwidth(a));
        vein+=opening*(detailLevel()+sound.z)*.018/(.018+abs(a-.23-.16*motion.z)+fwidth(a));
        float3 dye=lerp(float3(.35,.11,.95),float3(1,.28,.48),saturate(.5+z.y*.6));
        c+=weight*(dye*(petal*1.5+.06/(1+60*d*d))+honey()*vein*.84);
        weight*=.83;
    }
    return c*(1+.21*sound.w);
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
        if(n>3) {
            float phase=z.x*3+.64*float(n)+waves.w*6+motion.z*3;
            float pulse=.5+.5*sin(phase+sound.y*2);
            float ridge=.028+(.011*detailLevel()+.008*sound.x)*sin(phase+motion.w);
            float fire=1+detailLevel()*(3*pulse*pulse-.65)+sound.z+sound.w;
            c+=fuel*(dye*(.005/(.005+d)+.09/(1+v*10))
                +float3(1,.62,.13)*fire*(.00072/(.00072+abs(d-ridge))));
        }
        fuel*=.93;
    }
    return c*.67;
}
// Phoenix recurrence. A delayed copy of z bends the Julia branches back inward.
float3 echo(float2 p) {
    p*=1-.105*sound.x;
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
        float radius=length(z-float2(.28,.1*waves.w))-.54;
        float phase=6*z.y+motion.y*4+motion.w;
        float ripple=.085*(detailLevel()+sound.y);
        float arc=abs(radius-ripple*sin(phase));
        float d=abs(dot(z,flow.zw)-.18);
        float3 dye=lerp(float3(.02,.48,.57),float3(.56,.98,.62),saturate(.45+z.y));
        c+=energy*(dye*(.010/(.010+arc))+.48*iris()*(.008/(.008+d)));
        float second=abs(radius+.052-ripple*sin(phase-.84));
        c+=energy*(detailLevel()+sound.z+.7*sound.w)*honey()*(.005/(.006+second));
        energy*=.897;
    }
    return c;
}

// A normalized canvas keeps the composition on screen as the aspect changes.
// Geometric shapes (disks, droplets) instead use the isotropic plane directly.
float2 canvas(float2 p) {
    return p*float2(min(1,1/view.x),min(1,view.x));
}
// Turn tall compositions gradually through square as a window is resized.
float2 landscape(float2 p) {
    return spinPoint(p,1.5707963*(1-smoothstep(.78,1.22,view.x)));
}
float2 seed(float2 cell) {
    float2 r=cell-251*floor(cell/251);
    r=float2(dot(r,float2(17,63)),dot(r,float2(71,37)));
    r-=251*floor(r/251);
    r=r*(r+float2(13,29));
    return frac(r/251);
}
float glowAt(float d,float width) {
    float u=d/width;
    return 1/(1+u*u);
}

// Aurora. The luminous foot of each curtain casts light upward through
// irregular vertical flutes. The folds open in opposite directions.
float3 aurora(float2 p) {
    float2 q=canvas(p);
    float pixel=max(.004,.51*(fwidth(q.x)+fwidth(q.y)));
    float fine=detailLevel();
    float3 c=float3(0,0,0);
    float sway=.48*waves.x+.28*motion.y;
    float height=.54+.1*waves.y+.12*sound.x;
    [loop] for(int n=0;n<6;n++) {
        float layer=float(n)*.2;
        float phase=float(n)*2.4;
        float pleat=sin(6*q.x+motion.z*2+phase);
        float x=q.x+.12*q.y*(waves.z+.9*layer)+.067*sin(6*q.y+phase)*layer;
        float spread=layer*(.02+.53*fine+.23*sound.y);
        float foot=height*sin(x*2.48+sway)+.11*waves.w;
        foot+=spread*(.73*pleat+sin(phase+3*x+motion.y)+.23*sin(16*x+phase+motion.w));
        float h=q.y+foot;
        float fibre=x*39+phase+2*motion.y+1.8*sin(11*x+motion.z)+h*(3+2*pleat);
        float beam=sin(fibre)+.66*sin(1.81*fibre)+.36*cos(fibre*3.07);
        float striation=.68+.26*beam+.61*glowAt(beam-1.25,.27);
        float light=.36+.57*glowAt(h,.017)+.33*glowAt(h,.085);
        float curtain=exp2(-abs(h)*(h<0?2.6:14))*striation;
        float edge=glowAt(h,pixel)*(.87+.36*sound.z);
        float3 dye=lerp(float3(.10,.83,.67),float3(.47,1,.53),.5+.5*sin(3*x+phase+waves.z));
        dye+=float3(.8,.25,.02)*glowAt(x+.44-.38*motion.y,.32)*glowAt(h,.17);
        float strength=n<1?1:.085+.42*fine;
        c+=strength*(dye*(light*curtain+edge)+float3(.02,.12,.11)*glowAt(h,.31));
    }
    return c*(.79+.27*sound.w);
}

// Refraction at the seams between drifting pools. Retain a third distance
// for the caustic pinpoints where three seams meet.
float3 pools(float2 p,float phase) {
    float2 cell=floor(p);
    // A seed outside the nine neighbors is at least 1.16 cells away.
    float a=1.34,b=1.34,c=1.34;
    [unroll] for(int n=0;n<9;n++) {
        float row=floor(float(n)/3);
        float2 offset=float2(float(n)-row*3,row)-1;
        float2 key=seed(cell+offset);
        float2 drift=.34*sin(6.28*key+motion.yz+phase+waves.xw);
        float2 d=offset+.5+drift-frac(p);
        float d2=dot(d,d);
        c=min(c,max(b,d2));
        b=min(b,max(a,d2));
        a=min(a,d2);
    }
    return float3(a,b-a,c-a);
}
float3 tide(float2 p) {
    float fine=detailLevel();
    float2 q=p*float2(.94,1.28)*(1-.1*sound.x);
    q+=.17*sin(q.yx*3.1+waves.zy+motion.yz);
    q+=(.04+.075*fine+.04*sound.y)*sin(q.yx*6.8+motion.wy+waves.xw);
    q+=camera.zw;
    float3 d=pools(q,0);
    float3 e=pools(1.82*rotate(q,flow.xy)+.37*motion.yz,3);
    float pixel=max(.013,.42*length(fwidth(q)));
    float3 sea=float3(.025,.14,.215);
    float3 ice=float3(.07,.67,.83);
    float3 gold=float3(1,.84,.32);
    float refraction=glowAt(d.y-.067,.078);
    float corner=glowAt(d.z,.108);
    float focus=.36+.67*glowAt(d.x-.23,.19);
    float ripple=glowAt(d.y,.32)*(.5+.5*sin(68*d.y+motion.w*3));
    float3 c=sea*(.6+1.5*d.x)+ice*(.1+.33*refraction+.098*ripple*fine);
    c+=focus*(gold*(1.2*glowAt(d.y,pixel)+corner)+ice*glowAt(d.y,.029)*.23);
    c+=fine*(ice*.39*glowAt(e.y,.054)+gold*(.57*glowAt(e.y,1.35*pixel)+glowAt(e.z,.082)));
    c+=gold*(.8+sound.z)*glowAt(d.z,.09);
    return c*(.92+.26*sound.w);
}

// Soft points with bounded jitter. Integrate a larger footprint on smaller
// previews so that a moving speck does not wink out between pixels.
float grains(float2 p,float radius,float pixel) {
    float2 key=seed(floor(p));
    float2 cell=frac(p)-.5;
    float2 d=cell-.75*(key-.5);
    float size=radius*(.61+.76*key.y);
    float area=size*size+.37*pixel*pixel;
    float fade=saturate(12*(.5-max(abs(cell.x),abs(cell.y))));
    return exp2(-dot(d,d)/area)*size*size/area*(.13+1.8*key.x*key.x)*fade;
}
float wisps(float2 p) {
    float strength=.54,total=0;
    [loop] for(int n=0;n<5;n++) {
        total+=strength*sin(p.x)*cos(p.y);
        p=rotate(p,float2(1.62,1.19))+.53*waves.zw;
        strength*=.58;
    }
    return total;
}
float3 nebula(float2 p) {
    float fine=detailLevel();
    float2 q=landscape(canvas(p))*float2(1.45,1);
    float2 axis=float2(.67+.09*waves.y,-.39+.13*waves.x);
    float2 center=q-.19*camera.zw;
    float2 a=center+axis,b=center-axis;
    float nearA=exp2(-dot(a,a)*4.8);
    float nearB=exp2(-dot(b,b)*5.7);
    float2 dust=curl(center,-axis,.42,(.6+3.2*fine+.56*sound.y)*(1+.35*motion.y));
    dust=curl(dust,axis,.38,(-.9-3.7*fine-.64*sound.y)*(1+.38*motion.z));
    dust+=.075*sin(dust.yx*4+motion.zy);
    float clouds=wisps(5*dust+waves.xy);
    float lane=dust.y+.39*sin(dust.x*2.2+waves.y*.57)+.14*clouds;
    float band=glowAt(lane,.164);
    float cluster=.84*(nearA+nearB)+.24*band;
    float veil=(.15+cluster)*(.55+.72*clouds+.48*wisps(dust*13+motion.zy));
    float pixel=max(.0001,fwidth(q.y));
    float farStars=grains(q*58+camera.zw,.112,pixel*58);
    float2 eddy=curl(center,-axis,.46,(.24+fine)*(.87+.24*motion.y));
    eddy=curl(eddy,axis,.44,(-.3-fine)*(.81+.36*motion.z));
    float sparks=grains(rotate(eddy+.04*motion.yz,flow.xy)*18,.064,pixel*18);
    float knots=grains((eddy+.08*waves.xy)*39,.113,pixel*39);
    float3 dye=lerp(float3(1,.42,.24),float3(.67,.31,.82),smoothstep(-.52,.92,q.x));
    float haze=veil*(.26+.41*cluster)+.11*band;
    float stars=(.14+cluster)*(1.9*farStars+5.8*sparks);
    stars+=max(0,veil)*knots*(1.9+2.2*fine+sound.z);
    float cores=exp2(-dot(a,a)*64)+exp2(-dot(b,b)*64);
    return dye*(haze+.56*cores)+lerp(dye,float3(1,.92,.79),.36)*stars*(1+.52*sound.w)
        +float3(1,.67,.48)*cores*(.42+.37*sound.x);
}


// Liquid metal from a smooth implicit surface. Accumulate the density
// and its analytic slope together for reflections even at a narrow neck.
float3 bead(float2 q,float radius) {
    float2 v=q/radius;
    float density=exp2(-1.65*dot(v,v));
    return float3(v,1)*density;
}
float3 mercury(float2 p) {
    float fine=detailLevel();
    float2 q=landscape(p)*(1-.06*sound.x);
    q+=.05*camera.zw;
    float2 left=float2(-.75+.26*motion.y,-.12+.24*waves.z);
    float2 right=float2(.53+.28*waves.x,.25+.2*motion.z);
    float2 top=float2(1.12+.31*motion.z,-.57+.16*motion.y);
    float3 fieldSum=bead(q-left,.68)+bead(q-right,.51)+bead(q-top,.26);
    fieldSum+=bead(q-float2(.11*motion.w,.19*motion.y),.43+.09*waves.y);
    [loop] for(int n=0;n<7;n++) {
        float a=float(n)*2.39+.23*motion.y;
        float2 pos=float2(1.32*cos(a),.78*sin(a));
        pos+=.09*sin(a*3+motion.zw);
        float radius=.014+.027*(.5+.5*cos(a*4+motion.w));
        fieldSum+=fine*(1-smoothstep(.16,.30,fieldSum.z))*bead(q-pos,radius+.015*sound.z);
    }
    float level=fieldSum.z-.33;
    float pixel=max(.0001,.67*fwidth(level));
    float cover=smoothstep(-pixel,pixel,level);
    float3 bg=float3(.083,.028,.132)*(.77+.38*glowAt(level,.078));
    float2 slope=fieldSum.xy;
    slope+=fine*.094*fieldSum.z*sin(11*q.yx+2*motion.zy+sin(q*6));
    float3 normal=normalize(float3(slope,sqrt(max(.0001,level))*.48));
    float3 reflection=2*normal.z*normal-float3(0,0,1);
    float h=reflection.y+.21*sin(reflection.x*3+motion.y+sound.y)+.13*waves.z;
    float stripe=glowAt(h+.52,.037)+.42*glowAt(h-.74,.023);
    float sheen=glowAt(h-.45,.18);
    float edge=glowAt(level,.016);
    float3 silver=float3(.101,.07,.151)+float3(.33,.22,.56)*sheen;
    silver+=float3(1,.94,1)*(2.4*stripe+.18*glowAt(h+.52,.29)+edge);
    silver+=float3(.13,.89,1.36)*glowAt(reflection.x+.82,.066);
    silver+=float3(1.5,.82,.53)*glowAt(h-.27,.046)*glowAt(reflection.x-.4,.36);
    silver+=float3(.32,.12,.59)*glowAt(normal.z-.36,.08);
    return lerp(bg,silver*(1+.34*sound.w),cover);
}

// Contour spacing tightens on the shoulders of the hills. Limit the
// contrast above the pixel sampling frequency to avoid vibrating lines.
float3 atlas(float2 p) {
    float fine=detailLevel();
    float2 q=landscape(canvas(p))*float2(1.48,1);
    q+=.16*sin(q.yx*3+waves.xy+.6*motion.yz);
    q+=fine*.12*sin(q.yx*7+motion.zy+waves.zw);
    float2 a=q+float2(.48,.03)+.17*motion.yz;
    float2 b=q-float2(.89,-.54)-.14*motion.zw;
    float hill=exp2(-1.46*dot(a,a))+.82*exp2(-3.5*dot(b,b));
    hill+=.054*sin(3*q.x+motion.w)*cos(4*q.y+waves.x);
    hill+=fine*(.13*sin(q.x*6+motion.y)*cos(q.y*5+motion.z)+.056*sin(q.x*9+q.y*7+motion.w));
    float ridge=glowAt(hill-.49-.084*motion.y-.055*sound.y,.095);
    float height=12*hill+2.5*atan((hill-.49-.084*motion.y-.055*sound.y)*9)+motion.y+sound.x;
    float grad=max(.002,fwidth(height));
    float width=.009+.25*grad;
    float d=abs(frac(height+.5)-.5);
    float contour=lerp(glowAt(d,width),.31,smoothstep(.36,1,grad));
    float intensity=contour*(1.21+.85*ridge)+.32*ridge;
    float glint=glowAt(hill-.63-.13*motion.z,.036);
    float3 gold=lerp(float3(1,.49,.17),float3(1,.84,.43),glint);
    float3 c=float3(.046,.144,.152)*(1+.34*hill)+gold*intensity;
    return c*(.92+.19*sound.z+.22*sound.w);
}

// Follow a branch to its fork, then fold into its two daughter branches.
// Each iteration doubles the number of growing tips without enumerating them.
float3 grove(float2 p) {
    float fine=detailLevel();
    float2 q=canvas(p)*float2(1.6,1.55);
    q+=.077*sin(q.yx*3.4+motion.zy+waves.xw)+.042*sin(q.yx*6.1+waves.zy);
    q=spinPoint(q+float2(1.68,-1.64),.75+.038*waves.y);
    float span=.91-.065*fine;
    float glow=0,tip=0,stem=0;
    float pixel=max(.0001,fwidth(q.y));
    float age=5.67+3.03*fine+.54*motion.y+.46*sound.y;
    float spread=.46+.062*motion.z+.04*sound.x;
    float side=1;
    [loop] for(int n=0;n<9;n++) {
        float k=float(n);
        float grow=saturate(age-k);
        float t=clamp(q.x/span,0,1);
        float bend=.27*spread*side*sin(2*k+motion.z+2*waves.x);
        float y=q.y-bend*span*sin(t*3.14159);
        float2 atTip=float2(q.x-span*grow,y);
        float d=length(float2(q.x-clamp(q.x,0,span*grow),y));
        float radius=.001+.002*span+.29*pixel;
        float pearl=glowAt(length(atTip),.003+.017*span+.27*pixel);
        float spark=glowAt(t-.5-.45*sin(k*.93+2*motion.z+motion.w),.11);
        float unfurl=span*spread*.36*sin(t*3.14159);
        stem+=grow*glowAt(d,radius)*(1.13+1.02*spark);
        stem+=grow*(.31+.34*fine)*glowAt(d-unfurl,radius);
        glow+=grow*glowAt(d,.061*span)*(.35+.56*spark);
        tip+=grow*pearl*(2.3+.54*sound.z);
        q.x-=span;
        side=q.y<0?-1:1;
        q.y=abs(q.y);
        q=spinPoint(q,-spread);
        spread*=.657;
        span*=.78+.031*side+.016*motion.w;
    }
    return (float3(.23,.91,.48)*stem+float3(.02,.74,.39)*glow
        +float3(.91,1,.14)*tip)*(1+.35*sound.w);
}


// A moving bead of light catches the rim. Magnetic loops recur an integer
// number of times around it, so even the drifting angular seam is continuous.
float3 eclipse(float2 p) {
    float fine=detailLevel();
    float2 q=p-.48*camera.zw;
    float radius=length(q);
    float d=radius-(.814+.045*waves.y+.063*sound.x);
    float pixel=max(.0001,.52*fwidth(radius));
    float cover=smoothstep(-pixel,pixel,d);
    if(d<-.044) return float3(0,0,0);
    float2 unit=q/max(radius,.001);
    float angle=atan2(unit.y,unit.x);
    float2 ray=spinPoint(flow.zw,.56*motion.y);
    float bright=glowAt(length(unit-ray),.084);
    float side=.56+.39*dot(unit,ray);
    float3 gold=float3(1,.57,.22);
    float rim=glowAt(d,pixel+.0033);
    float3 c=gold*(1.59*rim+.29*glowAt(d,.026)*side);
    c+=float3(1,.82,.53)*bright*(rim*2+.83*glowAt(d,.029));
    float corona=0;
    [loop] for(int n=0;n<5;n++) {
        float k=float(n);
        float phase=angle*(6+4*k)+2.2*motion.y+k*2+motion.z;
        float strength=.58+.26*sin(angle*(3+k)+k+motion.w)+.15*sin(phase);
        float altitude=(.075+.68*fine+.19*sound.y)*strength*(1-.18*k);
        float h=d/altitude;
        float drift=phase+h*(1.56*motion.z+1.66*side+.61*sin(3*angle+motion.w));
        float x=frac(drift/6.283185+.5)-.5;
        float arc=length(float2(x*2.36,h+.15))-.94;
        float flame=glowAt(arc,.017)+.29*glowAt(arc,.18);
        flame+=fine*.21*glowAt(arc-.13*sin(4*angle+motion.y),.018);
        corona+=flame*strength*glowAt(h,.84);
    }
    c+=cover*gold*(.14+.28*side)*glowAt(d,.119);
    c+=cover*float3(1,.39,.11)*corona*side*(.18+1.41*fine+sound.z);
    return c*(1+.35*sound.w);
}

// Backtrace a tapered plume through successively smaller eddies. Optical
// depth absorbs red and green first, then darkens the indigo core.
float3 ink(float2 p) {
    float2 q=landscape(canvas(p))*float2(1.62,1);
    float fine=detailLevel();
    float2 head=float2(.58+.23*motion.y,-.24+.16*waves.x);
    q=curl(q,head,.41,3.95+.59*motion.z+.37*sound.y);
    q=curl(q,float2(-.42-.18*motion.y,.55),.39,-1.9-.52*waves.z);
    q=curl(q,float2(.06,-.61),.25,-fine*(3.8+.84*motion.z));
    q=curl(q,float2(.44,.49+.11*motion.y),.36,fine*(4.8+motion.w));
    q=curl(q,float2(-.88,-.12),.34,-fine*(3.7+motion.y));
    float2 flowPoint=q;
    [loop] for(int n=0;n<4;n++) {
        flowPoint+=(.067+.087*fine)*sin(4.6*flowPoint.yx+waves.zy+float(n)*1.2+.42*motion.zw);
    }
    float height=flowPoint.y+.46*sin(2*flowPoint.x+.42*motion.y)+.14*waves.w;
    float width=.134+.34*saturate(.41-.65*flowPoint.x)+.07*sound.x;
    float smoke=wisps(4.2*flowPoint+motion.yz);
    float layer=wisps(11*flowPoint+waves.zw);
    float u=(height+.066*smoke+.033*layer)/width;
    float dye=glowAt(u,.67)*1.04+.31*glowAt(u-.66,.43)+.15*glowAt(u+1.18,.74);
    dye+=.33*glowAt(u+.64*layer,.089)+.23*glowAt(u+1.45,.11);
    dye*=max(.15,1+.42*smoke+.31*layer+.31*sound.z);
    dye*=1-smoothstep(.28,.97,flowPoint.x);
    dye+=1.16*(1-smoothstep(-1.69,-.69,flowPoint.x));
    dye+=fine*.28*glowAt(height-.52+.23*smoke,.072)*(1-smoothstep(.29,1.14,flowPoint.x));
    return float3(3.1,2.81,2.23)*exp2(-float3(3.64,2.83,1.41)*dye*(1+.21*sound.w));
}

// Chladni patterns. Grains gather near the nodes of two standing waves,
// then scatter as their harmonics shift into the next pattern.
float3 chime(float2 p) {
    float fine=detailLevel();
    float2 q=landscape(p);
    float2 wave=q*(3.98+.31*waves.x+.23*sound.x);
    float2 harmonic=cos(wave);
    float2 overtone=cos(wave*2.26);
    float base=harmonic.x-harmonic.y;
    float beat=.11*motion.y+.064*waves.w;
    float node=base+beat*(overtone.x+overtone.y);
    node+=(.84*fine+.2*sound.y)*(harmonic.x*overtone.y-overtone.x*harmonic.y);
    float fringe=(overtone.x-overtone.y)+.32*base+.21*motion.z;
    float2 drift=sin(wave.yx+motion.yz);
    float pixel=max(.0001,fwidth(q.y));
    float density=glowAt(node,.18+.06*sound.z);
    float trace=glowAt(node,.048);
    float scatter=grains(q*42+drift*.41,.15,pixel*42);
    float specks=grains(rotate(q,flow.xy)*66+.59*drift,.116,pixel*66);
    float3 dye=lerp(float3(.61,.47,.95),float3(1,.88,1),trace);
    float extraLine=fine*glowAt(fringe,.15);
    float grainsLight=(scatter*2.92+specks*2.06)*(.046+density+.85*extraLine);
    return dye*(.16*density+.40*trace+.31*extraLine+grainsLight)*(1+.43*sound.w);
}

float4 compose(Pixel i,float3 base,float3 more) {
    float2 p=plane(i.uv);
    float amount=base.x+base.y+base.z;
    float3 c=float3(0,0,0);
    if(amount>0) c=field(i,base/max(.000001,amount))*amount;
    if(more.x>0) c+=bloom(p)*more.x;
    if(more.y>0) c+=ember(p)*more.y;
    if(more.z>0) c+=echo(p)*more.z;
    if(groupA.x>0) c+=aurora(p)*groupA.x;
    if(groupA.y>0) c+=tide(p)*groupA.y;
    if(groupA.z>0) c+=nebula(p)*groupA.z;
    if(groupB.x>0) c+=mercury(p)*groupB.x;
    if(groupB.y>0) c+=atlas(p)*groupB.y;
    if(groupB.z>0) c+=grove(p)*groupB.z;
    if(groupC.x>0) c+=eclipse(p)*groupC.x;
    if(groupC.y>0) c+=ink(p)*groupC.y;
    if(groupC.z>0) c+=chime(p)*groupC.z;
    return presentArt(i,c);
}
// Native entry points
float4 Silk(Pixel i): SV_Target {return presentArt(i,field(i,float3(1,0,0)));}
float4 Prism(Pixel i): SV_Target {return presentArt(i,field(i,float3(0,1,0)));}
float4 Abyss(Pixel i): SV_Target {return presentArt(i,field(i,float3(0,0,1)));}
float4 Bloom(Pixel i): SV_Target {return presentArt(i,bloom(plane(i.uv)));}
float4 Ember(Pixel i): SV_Target {return presentArt(i,ember(plane(i.uv)));}
float4 Echo(Pixel i): SV_Target {return presentArt(i,echo(plane(i.uv)));}
float4 Aurora(Pixel i): SV_Target {return presentArt(i,aurora(plane(i.uv)));}
float4 Tide(Pixel i): SV_Target {return presentArt(i,tide(plane(i.uv)));}
float4 Nebula(Pixel i): SV_Target {return presentArt(i,nebula(plane(i.uv)));}
float4 Mercury(Pixel i): SV_Target {return presentArt(i,mercury(plane(i.uv)));}
float4 Atlas(Pixel i): SV_Target {return presentArt(i,atlas(plane(i.uv)));}
float4 Grove(Pixel i): SV_Target {return presentArt(i,grove(plane(i.uv)));}
float4 Eclipse(Pixel i): SV_Target {return presentArt(i,eclipse(plane(i.uv)));}
float4 Ink(Pixel i): SV_Target {return presentArt(i,ink(plane(i.uv)));}
float4 Chime(Pixel i): SV_Target {return presentArt(i,chime(plane(i.uv)));}
float4 Mixed(Pixel i): SV_Target {return compose(i,morph.xyz,extra.xyz);}
