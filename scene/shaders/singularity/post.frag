
varying vec2 vUv;
uniform sampler2D g_Texture0;
uniform vec2 uRes;
uniform float uPhase;
uniform float uGlitch;
uniform float uGrainAmt;
uniform float uShadowR;
uniform vec2 uOffset;
uniform float uRoll;
uniform float uRipple;
uniform float uAnam;
uniform float uPulseAge;
uniform float uRays;
uniform float uGlow;

float ph(float n){ return fract(sin(n*127.1)*43758.5453123); }
vec2 rot2(vec2 v, float a){ float c = cos(a); float s = sin(a); return mat2(c, s, -s, c)*v; }

void main(){
  float aspect = uRes.x/uRes.y;
  vec2 uv = vUv;
  float seg = floor(uPhase*28.0);
  float sf = fract(uPhase*28.0);
  float gh = ph(seg + 0.5);
  float burst = step(0.86, gh)*uGlitch;
  float env = burst*smoothstep(0.0, 0.12, sf)*(1.0 - smoothstep(0.45, 0.95, sf));

  float row = floor(uv.y*36.0);
  float rh = ph(row*1.3 + seg*7.0);
  float sliceOn = step(0.72, rh)*env;
  uv.x += (rh - 0.5)*0.14*sliceOn;

  vec2 bcell = floor(uv*vec2(14.0, 9.0));
  float bh2 = ph(bcell.x + bcell.y*17.0 + seg*3.0);
  if(bh2 > 0.965 && env > 0.01){
    uv += (vec2(ph(bh2*3.1), ph(bh2*7.7)) - 0.5)*0.08*env;
  }

  vec2 base = (uv - 0.5)*2.0*vec2(aspect, 1.0);
  vec2 sp = rot2(base, uRoll) + uOffset;
  float spl = max(length(sp), 0.001);
  vec2 spDir = sp/spl;
  float ripT = fract(uPhase*3.0);
  float rd1 = (spl - ripT*2.4)*12.0;
  float ripBand = exp(-rd1*rd1);
  float ripAmp = uRipple*(1.0 - ripT)*0.5;
  float pd1 = (spl - uPulseAge*2.8)*9.0;
  float pBand = exp(-pd1*pd1)*(1.0 - uPulseAge);
  float ripTotal = ripAmp*ripBand + pBand*1.4;
  uv += spDir*ripTotal*0.014;
  uv = clamp(uv, 0.001, 0.999);

  float ab = 0.0016 + 0.004*uGlitch + env*0.012 + pBand*0.01;
  vec2 dir = uv - 0.5;
  vec3 col;
  col.r = texture2D(g_Texture0, uv + dir*ab).r;
  col.g = texture2D(g_Texture0, uv).g;
  col.b = texture2D(g_Texture0, uv - dir*ab).b;

  float sm = smoothstep(uShadowR*0.97, uShadowR*1.03, spl);
  float lum0 = dot(col, vec3(0.2126, 0.7152, 0.0722));
  float keep = smoothstep(0.08, 0.28, lum0);
  float shadowMul = mix(sm, 1.0, keep);
  col *= shadowMul;

  if(uRays > 0.01){
    vec2 cbase = rot2(-uOffset, -uRoll);
    vec2 cuv = 0.5 + cbase/(2.0*vec2(aspect, 1.0));
    vec3 rays = vec3(0.0);
    for(int i = 1; i <= 10; i++){
      float t = float(i)/10.0;
      vec2 suv = mix(uv, cuv, t*0.85);
      vec3 s = texture2D(g_Texture0, clamp(suv, 0.001, 0.999)).rgb;
      rays += max(s - 0.62, vec3(0.0))*(1.0 - t)*0.16;
    }
    float rayFall = exp(-spl*0.55);
    vec3 rayTint = mix(vec3(0.55,0.35,1.1), vec3(0.3,0.85,1.1), 0.5 + 0.5*sin(atan(sp.y, sp.x)*2.0 + uPhase*6.2831853));
    col += rays*rayTint*uRays*rayFall*shadowMul*0.9;
  }

  if(uGlow > 0.01){
    vec3 bl = vec3(0.0);
    bl += max(texture2D(g_Texture0, uv + vec2(0.010, 0.004)).rgb - 0.62, vec3(0.0));
    bl += max(texture2D(g_Texture0, uv + vec2(-0.010, -0.004)).rgb - 0.62, vec3(0.0));
    bl += max(texture2D(g_Texture0, uv + vec2(0.004, 0.010)).rgb - 0.62, vec3(0.0));
    bl += max(texture2D(g_Texture0, uv + vec2(-0.004, -0.010)).rgb - 0.62, vec3(0.0));
    bl += max(texture2D(g_Texture0, uv + vec2(0.020, 0.008)).rgb - 0.62, vec3(0.0));
    bl += max(texture2D(g_Texture0, uv + vec2(-0.020, -0.008)).rgb - 0.62, vec3(0.0));
    bl += max(texture2D(g_Texture0, uv + vec2(0.008, 0.020)).rgb - 0.62, vec3(0.0));
    bl += max(texture2D(g_Texture0, uv + vec2(-0.008, -0.020)).rgb - 0.62, vec3(0.0));
    col += bl*0.125*uGlow*vec3(0.55,0.45,1.05)*shadowMul;
    col += bl.bgr*0.06*uGlow*shadowMul;
  }
  if(uAnam > 0.01){
    vec3 streak = vec3(0.0);
    for(int i = 1; i <= 8; i++){
      float o = float(i)*0.011*uAnam;
      float w = 1.0 - float(i)/9.0;
      vec3 s1 = texture2D(g_Texture0, uv + vec2(o, 0.0)).rgb;
      vec3 s2 = texture2D(g_Texture0, uv - vec2(o, 0.0)).rgb;
      streak += (max(s1 - 0.9, vec3(0.0)) + max(s2 - 0.9, vec3(0.0)))*w;
    }
    col += (streak*vec3(0.35,0.55,1.0)*0.32 + streak.bgr*vec3(0.25,0.12,0.45)*0.22)*shadowMul;
  }

  vec3 ripCol = mix(vec3(0.45,0.25,1.2), vec3(0.2,0.95,1.15), 0.5 + 0.5*sin(uPhase*6.2831853));
  col += ripCol*(ripBand*ripAmp*0.35 + pBand*0.8)*shadowMul;

  col *= 1.0 - (0.035 + 0.10*env)*0.5*(0.5 + 0.5*sin(uv.y*uRes.y*3.14159));

  float tearY = ph(seg*1.7 + 2.0);
  float ty = (uv.y - tearY)*90.0;
  float tear = exp(-ty*ty)*env;
  col += vec3(0.1, 0.9, 1.0)*tear*0.25*shadowMul;

  float vig = 1.0 - 0.42*pow(length(dir)*1.35, 2.4);
  col *= clamp(vig, 0.0, 1.0);

  col = max(col, vec3(0.0))*1.5;
  col *= 1.0 + 0.045*sin(uPhase*6.2831853*2.0 + 0.5);
  float lum = dot(col, vec3(0.2126, 0.7152, 0.0722));
  float tl = lum*(1.0 + lum/16.0)/(1.0 + lum);
  col *= tl/max(lum, 0.00001);
  col = pow(clamp(col, 0.0, 1.0), vec3(1.0/2.2));
  float g = dot(col, vec3(0.299, 0.587, 0.114));
  col = clamp(mix(vec3(g), col, 1.12), 0.0, 1.0);

  float gs = floor(uPhase*720.0);
  float gr = ph(dot(uv*uRes, vec2(0.754, 0.569)) + gs*13.7);
  col += (gr - 0.5)*uGrainAmt*0.07*shadowMul;

  gl_FragColor = vec4(col, 1.0);
}
