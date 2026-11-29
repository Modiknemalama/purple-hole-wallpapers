
varying vec2 vUv;
uniform vec2 uRes;
uniform float uPhase;
uniform vec3 uCamPos;
uniform vec2 uOffset;
uniform float uRoll;
uniform float uDiskOut;
uniform float uDust;
uniform float uMeteors;
uniform float uLens;
uniform float uColorMix;
uniform float uNebula;
uniform float uSeed;
uniform float uSteps;
uniform float uDir;
uniform float uThick;
uniform float uGlitch;
uniform float uJets;
uniform float uHolo;
uniform float uArcs;
uniform float uPulseAmp;
uniform float uFg;
uniform float uAtmo;
uniform float uEmbers;

#define PI 3.14159265359
#define TAU 6.28318530718
#define RIN 2.9

const vec3 CL1 = vec3(0.626, 0.222, -0.747);
const vec3 CL2 = vec3(-0.724, 0.357, 0.591);
const vec3 CL3 = vec3(0.182, -0.424, 0.887);
const vec3 CORE = vec3(0.914, -0.193, 0.356);
const vec3 NEB1 = vec3(0.05, 0.12, -0.991);
const vec3 NEB2 = vec3(-0.832, -0.05, 0.552);
const vec3 GAX = vec3(0.2126, 0.9664, 0.145);
const vec3 H1N = vec3(0.0, 0.985, 0.174);
const vec3 H1T = vec3(1.0, 0.0, 0.0);
const vec3 H1B = vec3(0.0, 0.174, -0.985);
const vec3 H2N = vec3(0.242, 0.970, 0.0);
const vec3 H2T = vec3(0.0, 0.0, 1.0);
const vec3 H2B = vec3(0.970, -0.242, 0.0);
const vec3 HGN = vec3(0.0, 0.996, 0.087);
const vec3 HGT = vec3(1.0, 0.0, 0.0);
const vec3 HGB = vec3(0.0, 0.087, -0.996);

float ghash(float n){ return fract(sin(n*127.1)*43758.5453123); }
float hash11(float n){ return fract(sin(n*127.1 + uSeed*0.173)*43758.5453123); }
float hash13(vec3 p){
  p += uSeed*0.317;
  p = fract(p*0.1031);
  p += dot(p, p.yzx + 33.33);
  return fract((p.x + p.y)*p.z);
}
float lat(vec3 ip, float pz){ ip.z = mod(ip.z, pz); return hash13(ip); }
float pnoise(vec3 p, float pz){
  vec3 i = floor(p); vec3 f = fract(p);
  f = f*f*(3.0 - 2.0*f);
  float n000 = lat(i, pz);
  float n100 = lat(i + vec3(1.0,0.0,0.0), pz);
  float n010 = lat(i + vec3(0.0,1.0,0.0), pz);
  float n110 = lat(i + vec3(1.0,1.0,0.0), pz);
  float n001 = lat(i + vec3(0.0,0.0,1.0), pz);
  float n101 = lat(i + vec3(1.0,0.0,1.0), pz);
  float n011 = lat(i + vec3(0.0,1.0,1.0), pz);
  float n111 = lat(i + vec3(1.0,1.0,1.0), pz);
  return mix(mix(mix(n000,n100,f.x), mix(n010,n110,f.x), f.y),
             mix(mix(n001,n101,f.x), mix(n011,n111,f.x), f.y), f.z);
}
float pfbm(vec3 p, float pz){
  float s = 0.0; float a = 0.5;
  for(int k = 0; k < 4; k++){ s += a*pnoise(p, pz); p *= 2.0; pz *= 2.0; a *= 0.5; }
  return s;
}
vec2 rot2(vec2 v, float a){ float c = cos(a); float s = sin(a); return mat2(c, s, -s, c)*v; }

float clusterBoost(vec3 d){
  float cl = exp(-dot(d-CL1,d-CL1)*22.0) + exp(-dot(d-CL2,d-CL2)*30.0)*0.8 + exp(-dot(d-CL3,d-CL3)*16.0)*0.65;
  cl += exp(-dot(d-CORE,d-CORE)*7.0)*1.2;
  return cl;
}
vec3 starfield(vec3 d){
  float cl = clusterBoost(d);
  vec3 c = vec3(0.0);
  for(int L = 0; L < 4; L++){
    if(L == 3 && cl < 0.04) continue;
    float sc = 26.0 + float(L)*46.0;
    vec3 p = d*sc;
    vec3 ip = floor(p); vec3 fp = fract(p);
    float h = hash13(ip + float(L)*17.0);
    float thr = 0.82 - clamp(cl, 0.0, 1.0)*0.10 - (L == 3 ? 0.05 : 0.0);
    if(h > thr){
      vec3 sp = vec3(hash13(ip+1.7), hash13(ip+3.1), hash13(ip+5.3))*0.6 + 0.2;
      vec2 dv2 = fp.xy - sp.xy;
      float dst = length(fp - sp);
      float b = (h - thr)/(1.0 - thr);
      float tw = 0.85 + 0.15*sin(TAU*(uPhase*(1.0 + floor(h*7.0)) + h*9.0));
      float st = exp(-dst*dst*(150.0 + 280.0*b))*b*b*2.4*tw*(1.0 + cl*1.5);
      float th = hash13(ip+11.3);
      vec3 tint = mix(vec3(0.62,0.72,1.0), vec3(1.0,0.92,0.80), smoothstep(0.2, 0.8, th));
      if(th > 0.93) tint = vec3(1.0,0.55,0.38);
      c += st*tint;
      if(b > 0.78 && L < 2){
        float spike = (exp(-abs(dv2.x)*58.0) + exp(-abs(dv2.y)*58.0))*exp(-dst*7.0);
        c += tint*spike*b*0.28*tw;
      }
    }
  }
  return c;
}
vec3 nebula(vec3 d){
  float bd = dot(d, GAX);
  float band = exp(-bd*bd*7.0);
  float n1 = pfbm(d*2.3 + vec3(3.1, 1.7, 0.0), 4096.0);
  float n2 = pfbm(d*4.8 + vec3(7.7, 4.2, 0.0), 4096.0);
  float n3 = pfbm(d*9.5 + vec3(1.3, 8.8, 0.0), 4096.0);
  float dust = pfbm(d*3.6 + vec3(5.5, 2.2, 0.0), 4096.0);
  float lane = smoothstep(0.42, 0.62, dust)*band;
  float emis = band*(0.55*n1 + 0.45*n2)*(1.0 - lane*0.85);
  vec3 c = vec3(0.34,0.12,0.62)*emis*1.5
         + vec3(0.85,0.18,0.75)*pow(n2,2.4)*band*1.1
         + vec3(0.10,0.62,0.80)*pow(n3,2.6)*band*0.9
         + vec3(0.02,0.02,0.05)*lane;
  float neb1 = exp(-dot(d-NEB1,d-NEB1)*10.0);
  c += (vec3(0.9,0.2,0.8)*pow(n2,1.8) + vec3(0.2,0.5,1.0)*pow(n3,2.0))*neb1*1.3;
  float neb2 = exp(-dot(d-NEB2,d-NEB2)*14.0);
  c += (vec3(0.15,0.75,0.9)*pow(n3,1.7) + vec3(0.5,0.2,1.0)*n1)*neb2*1.1;
  float core = exp(-dot(d-CORE,d-CORE)*7.0);
  c += vec3(1.0,0.75,0.55)*core*core*0.55*(0.6 + 0.4*n1) + vec3(0.8,0.5,1.0)*core*0.35;
  return c*uNebula*0.5;
}

float diskHeat(float r){ return (pow(RIN/r, 2.2)*3.2 + 0.15)*sqrt(max(0.05, 1.0 - 1.0/r)); }
float beamF(float toward){ return pow(clamp(1.0 + 0.6*toward, 0.25, 2.2), 3.0); }
vec3 diskTint(float r, float toward){
  float t = clamp((r - RIN)/(uDiskOut - RIN), 0.0, 1.0);
  vec3 hot   = mix(vec3(0.45,0.75,1.45), vec3(0.25,1.15,1.50), uColorMix);
  vec3 mid   = mix(vec3(0.60,0.20,1.25), vec3(0.15,0.70,1.15), uColorMix*0.7);
  vec3 outer = mix(vec3(0.26,0.08,0.55), vec3(0.06,0.28,0.55), uColorMix*0.6);
  vec3 base = mix(hot, mid, smoothstep(0.0, 0.35, t));
  base = mix(base, outer, smoothstep(0.35, 1.0, t));
  base += vec3(-0.16, 0.04, 0.20)*toward;
  return base;
}
float arcGlow(float r, float ang, float zt){
  float zone = 1.0 - smoothstep(RIN + 0.15, RIN + 1.3, r);
  if(zone <= 0.001) return 0.0;
  float n = pnoise(vec3(cos(ang)*r*2.0, sin(ang)*r*2.0, zt*2.0), 8.0);
  float ridge = pow(max(0.0, 1.0 - abs(n - 0.5)*5.0), 6.0);
  float flick = 0.45 + 0.55*ghash(floor(uPhase*16.0) + floor(ang*3.0)*7.0);
  return zone*ridge*flick;
}

vec4 diskSample(vec3 hp, vec3 ro, float genv, float gseg){
  float r = length(hp.xz);
  if(r < RIN || r > uDiskOut) return vec4(0.0);
  float ang = atan(hp.z, hp.x);
  float edge = smoothstep(RIN, RIN + 0.45, r)*(1.0 - smoothstep(uDiskOut*0.62, uDiskOut, r));
  float w = 3.5*pow(RIN/r, 1.5) + 0.999;
  float n0 = floor(w);
  float f = smoothstep(0.0, 1.0, fract(w));
  float zt = uPhase*4.0;
  float sector = floor((ang/TAU + 0.5)*26.0);
  float sh = ghash(sector*3.17 + gseg*11.7);
  float shear = 0.0;
  if(genv > 0.003 && sh > 0.45 && sh < 0.62) shear = (sh - 0.535)*3.0*genv;
  float a0 = TAU*uPhase*n0*uDir + shear;
  float a1 = TAU*uPhase*(n0 + 1.0)*uDir + shear;
  vec2 q0 = rot2(hp.xz, -a0);
  vec2 q1 = rot2(hp.xz, -a1);
  float d0 = pfbm(vec3(q0*1.35, zt), 4.0);
  float d1 = pfbm(vec3(q1*1.35, zt), 4.0);
  float swirl = mix(d0, d1, f);
  float grooves = pnoise(vec3(r*9.0, 0.37, zt), 4.0);
  float density = edge*(0.35 + 1.3*pow(swirl, 1.6))*(0.55 + 0.45*grooves);
  if(genv > 0.003){
    if(sh > 0.80) density *= 0.12;
    else if(sh > 0.62) density *= 2.2;
    float dband = step(0.55, fract(r*16.0 - gseg*2.0));
    density *= 1.0 - 0.45*genv*dband;
  }
  float heat = diskHeat(r);
  vec3 tang = normalize(vec3(-hp.z, 0.0, hp.x))*uDir;
  float toward = dot(tang, normalize(ro - hp));
  float beam = beamF(toward);
  vec3 col = diskTint(r, toward)*density*heat*beam*0.85;
  col += vec3(0.4,1.05,1.3)*pow(swirl, 5.0)*2.0*heat*edge*beam*0.4;
  float arc = arcGlow(r, ang, zt);
  col += mix(vec3(0.3,1.0,1.3), vec3(1.0,0.3,0.95), 0.5 + 0.5*sin(ang*3.0))*arc*uArcs*2.2*(1.0 + uPulseAmp*2.0);
  float sweepAng = TAU*uPhase*uDir;
  float dAng = mod(ang - sweepAng, TAU);
  col += vec3(0.2,0.9,1.1)*(exp(-dAng*6.0)*0.3 + exp(-dAng*60.0)*1.1)*edge*uHolo*0.5;
  if(genv > 0.003){
    float chA = pnoise(vec3((r + 0.10)*9.0, 0.37, zt), 4.0);
    float chB = pnoise(vec3((r - 0.10)*9.0, 0.37, zt), 4.0);
    float chroma = chA - chB;
    col += (vec3(1.0,0.12,0.7)*max(chroma,0.0) + vec3(0.1,0.85,1.0)*max(-chroma,0.0))*density*heat*genv*1.6;
  }
  float alpha = clamp(density*2.2, 0.0, 0.95);
  for(int i = 0; i < 48; i++){
    if(float(i) >= uMeteors) break;
    float fi = float(i);
    float h1 = hash11(fi*3.7 + 1.0);
    float h2 = hash11(fi*9.3 + 2.0);
    float h3 = hash11(fi*5.1 + 3.0);
    float mr = mix(RIN + 0.7, uDiskOut*0.93, h1);
    float revs = (1.0 + floor(h2*3.0))*uDir;
    float ma = h3*TAU + TAU*uPhase*revs;
    vec2 mp = mr*vec2(cos(ma), sin(ma));
    vec2 dv = hp.xz - mp;
    float core = exp(-dot(dv,dv)*2600.0);
    float trailAng = mod((ma - ang)*uDir, TAU);
    float dr = (r - mr)*22.0;
    float trail = exp(-trailAng*10.0)*exp(-dr*dr);
    col += (vec3(0.9,1.0,1.1)*core*1.6 + vec3(0.25,0.75,0.9)*trail*0.22)*(0.35 + 0.65*h2)*edge*0.85;
  }
  return vec4(col, alpha);
}

vec3 holoRings(vec3 p, float dt, float genv, float gseg, float trans){
  vec3 c = vec3(0.0);
  float th = max(0.045, dt*0.55);
  float eCons = 0.045/th;
  float gJump = genv*ghash(gseg*3.3)*3.0;
  float d1 = dot(p, H1N);
  if(abs(d1) < th){
    vec2 pa = vec2(dot(p, H1T), dot(p, H1B));
    float ra = length(pa);
    float rb = (ra - 4.7)*9.0;
    float band = exp(-rb*rb);
    float aa = atan(pa.y, pa.x);
    float dash = step(0.35, fract(aa/TAU*36.0 - uPhase*uDir + gJump));
    float tick = step(0.92, fract(aa/TAU*9.0 + uPhase*uDir));
    float shimmer = 0.7 + 0.3*sin(TAU*uPhase*2.0 + ra*3.0);
    c += vec3(0.2,0.95,1.1)*band*(dash*0.5 + tick*0.9)*shimmer*eCons;
  }
  float d2 = dot(p, H2N);
  if(abs(d2) < th){
    vec2 pb = vec2(dot(p, H2T), dot(p, H2B));
    float rbb = length(pb);
    float rb2 = (rbb - 6.6)*8.0;
    float band2 = exp(-rb2*rb2);
    float ab = atan(pb.y, pb.x);
    float dash2 = step(0.45, fract(ab/TAU*24.0 + uPhase*2.0*uDir + gJump));
    float tick2 = step(0.94, fract(ab/TAU*6.0 - uPhase*uDir));
    c += vec3(0.7,0.3,1.3)*band2*(dash2*0.45 + tick2*0.8)*eCons;
  }
  float dg = dot(p, HGN);
  if(abs(dg) < th){
    vec2 pg = vec2(dot(p, HGT), dot(p, HGB));
    float rg = length(pg);
    float rb3 = (rg - 5.5)*11.0;
    float band3 = exp(-rb3*rb3);
    float ag = atan(pg.y, pg.x);
    float cell = mod(floor(ag/TAU*48.0 + uPhase*uDir), 48.0);
    float hg = ghash(cell*7.31);
    float glyph = step(0.52, hg)*step(fract(ag/TAU*48.0 + uPhase*uDir), 0.25 + 0.55*hg);
    c += mix(vec3(0.2,0.9,1.1), vec3(0.95,0.3,1.0), hg)*band3*glyph*0.8*eCons;
  }
  return c*uHolo*trans*(1.0 + uPulseAmp*1.5);
}

void main(){
  float aspect = uRes.x/uRes.y;
  vec2 scr = (vUv - 0.5)*2.0*vec2(aspect, 1.0);
  vec2 uv = rot2(scr, uRoll) + uOffset;
  vec3 ro = uCamPos;
  vec3 fwd = normalize(-ro);
  vec3 right = normalize(cross(fwd, vec3(0.0,1.0,0.0)));
  vec3 up = cross(right, fwd);
  vec3 rd = normalize(fwd*1.6 + right*uv.x + up*uv.y);

  vec3 p = ro;
  vec3 v = rd;
  vec3 hv = cross(p, v);
  float h2 = dot(hv, hv)*uLens;
  float trans = 1.0;
  vec3 col = vec3(0.0);
  float minR = 1000.0;
  bool captured = false;
  vec3 prev = p;
  float zt = uPhase*4.0;
  float gseg = floor(uPhase*28.0);
  float gsf = fract(uPhase*28.0);
  float genv = step(0.86, ghash(gseg + 0.5))*uGlitch*smoothstep(0.0, 0.12, gsf)*(1.0 - smoothstep(0.45, 0.95, gsf));
  float fgMask = smoothstep(0.15, 0.75, (-scr.x/aspect)*0.5 + (-scr.y)*0.62 + 0.18);
  fgMask = max(fgMask, smoothstep(0.55, 0.95, (scr.x/aspect)*0.6 + scr.y*0.5 + 0.05)*0.5);
  vec2 fgDrift = vec2(0.35*sin(TAU*uPhase + 1.0), 0.22*sin(TAU*uPhase*2.0 + 2.1));

  for(int i = 0; i < 160; i++){
    if(float(i) >= uSteps) break;
    float r2 = dot(p, p);
    float r = sqrt(r2);
    minR = min(minR, r);
    if(r < 1.0){ captured = true; break; }
    if(r2 > 1400.0 && dot(p, v) > 0.0) break;
    float rrT = length(p.xz);
    float HT = (0.10 + rrT*0.035)*uThick;
    float dt = clamp(r*0.13, 0.025, 0.9)*(0.25 + 0.75*smoothstep(1.0, 3.5, r));
    if(uThick > 0.01 && rrT > RIN && rrT < uDiskOut && abs(p.y) < HT*2.6 + 0.15) dt *= 0.55;
    prev = p;
    vec3 acc = -1.5*h2*p/(r2*r2*r);
    v += acc*dt;
    p += v*dt;

    float rr = length(p.xz);
    float depthCam = dot(p - ro, fwd);
    if(uFg > 0.01 && fgMask > 0.01 && depthCam > 1.2 && depthCam < 7.0){
      float cn = 0.65*pnoise(vec3(p.xz*0.30 + fgDrift, zt*0.5), 2.0) + 0.35*pnoise(vec3(p.xz*0.62 + fgDrift*1.7 + 4.0, zt), 4.0);
      float dfall = smoothstep(1.2, 2.4, depthCam)*(1.0 - smoothstep(4.5, 7.0, depthCam));
      float cd = fgMask*smoothstep(0.42, 0.72, cn)*uFg*dfall;
      float ca = 1.0 - exp(-cd*dt*2.6);
      vec3 rim = mix(vec3(0.16,0.07,0.30), vec3(0.10,0.45,0.60), pow(cn,3.0)*uColorMix);
      col = col*(1.0 - ca*0.92) + rim*ca*0.35*(0.4 + 0.6*cn*cn);
      trans *= 1.0 - ca*0.85;
    }
    if(uThick > 0.01 && rr > RIN && rr < uDiskOut){
      float H = (0.10 + rr*0.035)*uThick;
      if(abs(p.y) < H*2.6){
        float vf = exp(-p.y*p.y/(H*H)*1.4);
        float wv = 3.5*pow(RIN/rr, 1.5) + 0.999;
        float av = TAU*uPhase*floor(wv)*uDir;
        vec2 qv = rot2(p.xz, -av);
        float nv = 0.65*pnoise(vec3(qv*1.35, zt), 4.0) + 0.35*pnoise(vec3(qv*2.7, zt*2.0), 8.0);
        float vedge = smoothstep(RIN, RIN + 0.45, rr)*(1.0 - smoothstep(uDiskOut*0.62, uDiskOut, rr));
        float vdens = vedge*vf*(0.3 + 1.1*nv)*0.5;
        if(genv > 0.003) vdens *= 1.0 - 0.35*genv*step(0.6, fract(rr*14.0 - gseg));
        vec3 tangV = normalize(vec3(-p.z, 0.0, p.x))*uDir;
        float towardV = dot(tangV, normalize(ro - p));
        vec3 em = diskTint(rr, towardV)*diskHeat(rr)*beamF(towardV)*vdens;
        em *= mix(vec3(1.0), vec3(0.8,0.6,1.15), (1.0 - vf)*0.55);
        em *= 1.0 + 0.35*(1.0 - vf);
        float sheen = pow(abs(dot(normalize(ro - p), vec3(0.0,1.0,0.0))), 3.0)*0.25;
        em *= 1.0 + sheen;
        em += vec3(0.5,1.1,1.3)*pow(nv, 5.0)*2.0*vf*vdens;
        float angV = atan(p.z, p.x);
        em += mix(vec3(0.3,1.0,1.3), vec3(1.0,0.3,0.95), 0.5 + 0.5*sin(angV*3.0))*arcGlow(rr, angV, zt)*uArcs*1.6*vf*(1.0 + uPulseAmp*2.0);
        col += em*dt*trans*1.5;
        trans *= exp(-vdens*dt*2.0);
      }
    }
    if(abs(p.y) < 1.35 && rr < uDiskOut*1.75 && rr > 1.2){
      float dn = 0.6*pnoise(vec3(p.xz*0.5, zt), 4.0) + 0.4*pnoise(vec3(p.xz*1.3 + 7.0, zt*2.0), 8.0);
      float fy = exp(-p.y*p.y*2.2);
      float fr = (1.0 - smoothstep(uDiskOut*0.9, uDiskOut*1.75, rr))*smoothstep(1.2, 2.2, rr);
      float dens = uDust*0.16*dn*dn*fy*fr;
      vec3 dustCol = mix(vec3(0.30,0.12,0.55), vec3(0.10,0.50,0.65), dn*uColorMix);
      col += dustCol*dens*dt*trans*2.2;
      trans *= exp(-dens*dt*1.5);
    }
    if(uEmbers > 0.01 && rr > uDiskOut*0.55 && rr < uDiskOut*1.5 && abs(p.y) < 1.1){
      vec3 ep = p*2.6 + vec3(0.3*sin(TAU*uPhase), 0.2*sin(TAU*uPhase*2.0 + 1.0), 0.0);
      vec3 ei = floor(ep);
      float eh = hash13(ei + 31.7);
      if(eh > 0.986){
        vec3 ef = fract(ep) - 0.5;
        float flick = 0.5 + 0.5*sin(TAU*(uPhase*(2.0 + floor(eh*4.0)) + eh*7.0));
        float emb = exp(-dot(ef,ef)*90.0)*flick;
        col += vec3(1.0,0.62,0.28)*emb*uEmbers*dt*trans*3.0;
      }
    }
    if(uJets > 0.01 && rr < 2.6 && abs(p.y) > 1.3 && abs(p.y) < 18.0){
      float jCore = exp(-rr*rr*22.0);
      float jSheath = exp(-rr*rr*5.0);
      float jLen = exp(-abs(p.y)*0.16);
      float jAng = atan(p.z, p.x);
      float helix = 0.5 + 0.5*sin(jAng*2.0 + p.y*2.2*uDir - TAU*uPhase*2.0);
      float pulseW = 0.6 + 0.4*sin(TAU*uPhase*3.0 - abs(p.y)*1.8);
      float jAmp = uJets*jLen*pulseW*(1.0 + uPulseAmp*2.5);
      col += (vec3(0.2,0.9,1.2)*jCore*1.6 + vec3(0.55,0.25,1.3)*jSheath*helix*0.55)*jAmp*dt*trans*0.9;
      trans *= exp(-(jCore*1.2 + jSheath*0.25)*jAmp*dt*0.5);
    }
    if(uHolo > 0.01){
      col += holoRings(p, dt, genv, gseg, trans)*dt*2.2;
    }
    if(p.y*prev.y < 0.0){
      float tc = prev.y/(prev.y - p.y);
      vec3 hp = mix(prev, p, tc);
      vec4 ds = diskSample(hp, ro, genv, gseg);
      col += ds.rgb*trans;
      trans *= 1.0 - ds.a;
      if(trans < 0.02) break;
    }
  }

  if(!captured){
    vec3 vd = normalize(v);
    vec3 bg = (starfield(vd) + nebula(vd))*0.82 + vec3(0.045,0.03,0.09)*uAtmo*0.35;
    col += bg*trans;
    float rg = (minR - 1.45)*3.4;
    float ring = exp(-rg*rg);
    vec3 ringCol = mix(vec3(0.55,0.25,1.60), vec3(0.15,1.00,1.50), uColorMix);
    col += ringCol*ring*(0.55 + 0.45*trans)*1.2;
    float rg2 = (minR - 1.28)*6.0;
    col += ringCol*exp(-rg2*rg2)*0.45*(0.5 + 0.5*trans);
  }
  gl_FragColor = vec4(col, 1.0);
}
