#version 300 es
// Browser port of src/art.hlsl. All styles share a single changing orbit.
precision highp float;
uniform vec4 view, camera, waves, flow, tint, accents;
uniform vec3 weights;
in vec2 uv;
out vec4 frag;
float sat(float v){ return clamp(v,0.,1.); }
vec2 rotate(vec2 p, vec2 cs) {
    return p*cs.x + vec2(-p.y,p.x)*cs.y;
}
vec2 plane(vec2 uv) {
    return (2.0*uv-1.0)*vec2(max(1.0,view.x),max(1.0,1.0/view.x));
}
vec3 lagoon() { return mix(vec3(.014,.81,.78),vec3(.09,.48,1.0),tint.x); }
vec3 iris() { return mix(vec3(.37,.16,.94),vec3(.9,.14,.46),tint.y); }
vec3 honey() { return mix(vec3(1.0,.52,.25),vec3(1.0,.80,.52),tint.z); }
// Combine inversion, polygon fold and quadratic maps within a single orbit.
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
void main() {
    vec3 w=weights;
    vec2 p=plane(vec2(uv.x,1.0-uv.y));
    float scale=dot(w,vec3(.83+.085*waves.x,.72+.09*waves.y,.56+.135*waves.x));
    vec2 z=rotate(p*scale,camera.xy)+mix(camera.zw,rotate(camera.zw,camera.xy),w.y);
    vec2 k=vec2(-.791+.009*waves.y,.156+.016*waves.z);
    vec3 c=vec3(0.0);
    float body=0.0,glow=0.0,weight=1.0;
    float halo=0.0,filigree=0.0,fog=0.0,deriv=.0015,edge=0.0,falloff=1.0;
    float live=1.0;
    for(int n=0;n<8;n++) {
        // When approaching Julia's map, propagate the local magnification.
        // Limit it outside the visible orbit, even when the other map folds back in.
        deriv=min(1e9,deriv*mix(1.0,4.0*dot(z,z),w.z));
        z=stepOrbit(z,w,k);
        float r2=dot(z,z);
        vec2 q=abs(z);
        float ring=length(z)-(.59+.09*waves.w);
        float hex=max(q.x*.866+q.y*.5,q.y)-.43;
        float d=mix(ring,hex,w.y);
        float grad=max(.0002,fwidth(d));
        float v=abs(d);
        float haze=.028/(.028+v*v);
        float thread=.012/(.012+v+grad);
        float glint=.003/(.003+abs(v-.045)+grad);
        float side=sat(.5+1.46*z.x+.52*z.y);
        vec3 dye=mix(lagoon(),iris(),side);
        dye=mix(dye,honey(),sat((z.y-.18)*1.8+tint.w*.28));
        float detail=1.0/(1.0+grad*4.0);
        float silk=detail*(1.26*thread+.09*haze+.31*glint);
        body+=weight*haze*detail;
        float line1=.009/(v+max(.001,grad)+.009);
        float line2=.004/(abs(d+.059)+max(.001,grad)+.004);
        float facet=sat(.5-d*5.0)*sat(.58+.8*z.y+.3*z.x);
        vec3 rim=mix(lagoon(),iris(),sat(.42+1.32*z.y+.21*accents.z));
        rim+=vec3(.025,.075,.045);
        rim=mix(rim,honey(),sat((z.x-.24)*5.0+.2*waves.x));
        float prism=(n<6?.95:0.0)*(2.45*line1+.93*line2+.32*facet);
        if(n<6) glow+=.95*weight*facet;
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
            deriv=min(1e9,deriv*4.0*dot(z,z));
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
        depth+=mix(lagoon(),honey(),sat(.34+waves.x*.42+halo*.28))*.56*edge;
        c+=w.z*depth;
    }
    frag=vec4((c*c/(.52+c*c)*.83+vec3(.009,.015,.038))*view.y,1.);
}
