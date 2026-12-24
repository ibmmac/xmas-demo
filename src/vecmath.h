// Small vector/matrix library. Matrices are column-major, as OpenGL expects.
#pragma once
#include <math.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define PIf 3.14159265f
#define TAU 6.28318531f
typedef struct { float x, y, z; } vec3;
typedef struct { float m[16]; } mat4;

static inline vec3 v3(float x, float y, float z) { return (vec3){x, y, z}; }
static inline vec3 add(vec3 a, vec3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline vec3 sub(vec3 a, vec3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline vec3 mulf(vec3 a, float s) { return v3(a.x * s, a.y * s, a.z * s); }
static inline float dot(vec3 a, vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline vec3 cross(vec3 a, vec3 b) {
    return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static inline float len(vec3 a) { return sqrtf(dot(a, a)); }
static inline vec3 norm(vec3 a) { float l = len(a); return l > 1e-9f ? mulf(a, 1 / l) : v3(0, 1, 0); }
static inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float mixf(float a, float b, float t) { return a + (b - a) * t; }
static inline vec3 mix3(vec3 a, vec3 b, float t) { return add(mulf(a, 1 - t), mulf(b, t)); }
static inline float sstep(float a, float b, float x) {
    x = clampf((x - a) / (b - a), 0, 1);
    return x * x * (3 - 2 * x);
}
static inline float fractf(float x) { return x - floorf(x); }
static inline float hash1(int n) { // cheap repeatable 0..1 random
    unsigned x = (unsigned)n * 747796405u + 2891336453u;
    x = ((x >> ((x >> 28) + 4)) ^ x) * 277803737u;
    return (float)((x >> 22 ^ x) & 0xffffff) / 16777216.0f;
}
static inline mat4 ident(void) { return (mat4){{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}}; }
static inline mat4 mul(mat4 a, mat4 b) {
    mat4 r;
    for (int c = 0; c < 4; c++)
        for (int i = 0; i < 4; i++)
            r.m[c*4+i] = a.m[i]*b.m[c*4] + a.m[4+i]*b.m[c*4+1] + a.m[8+i]*b.m[c*4+2] + a.m[12+i]*b.m[c*4+3];
    return r;
}
static inline mat4 mul3(mat4 a, mat4 b, mat4 c) { return mul(mul(a, b), c); }
static inline mat4 mul4(mat4 a, mat4 b, mat4 c, mat4 d) { return mul(mul3(a, b, c), d); }
static inline mat4 T(float x, float y, float z) { mat4 r = ident(); r.m[12]=x; r.m[13]=y; r.m[14]=z; return r; }
static inline mat4 S(float x, float y, float z) { mat4 r = ident(); r.m[0]=x; r.m[5]=y; r.m[10]=z; return r; }
static inline mat4 RX(float a) { mat4 r = ident(); r.m[5]=r.m[10]=cosf(a); r.m[6]=sinf(a); r.m[9]=-r.m[6]; return r; }
static inline mat4 RY(float a) { mat4 r = ident(); r.m[0]=r.m[10]=cosf(a); r.m[8]=sinf(a); r.m[2]=-r.m[8]; return r; }
static inline mat4 RZ(float a) { mat4 r = ident(); r.m[0]=r.m[5]=cosf(a); r.m[1]=sinf(a); r.m[4]=-r.m[1]; return r; }
static inline vec3 xform(mat4 a, vec3 p) {
    return v3(a.m[0]*p.x + a.m[4]*p.y + a.m[8]*p.z + a.m[12],
              a.m[1]*p.x + a.m[5]*p.y + a.m[9]*p.z + a.m[13],
              a.m[2]*p.x + a.m[6]*p.y + a.m[10]*p.z + a.m[14]);
}
// Unit +Y segment mapped onto a->b, with thickness r.
static inline mat4 seg(vec3 a, vec3 b, float r) {
    vec3 d = sub(b, a), y = norm(d);
    vec3 x = norm(cross(fabsf(y.y) > .95f ? v3(1, 0, 0) : v3(0, 1, 0), y)), z = cross(x, y);
    return (mat4){{x.x*r,x.y*r,x.z*r,0, d.x,d.y,d.z,0, z.x*r,z.y*r,z.z*r,0, a.x,a.y,a.z,1}};
}
static inline mat4 persp(float fovy, float asp, float n, float f) {
    float t = 1 / tanf(fovy / 2);
    return (mat4){{t/asp,0,0,0, 0,t,0,0, 0,0,(f+n)/(n-f),-1, 0,0,2*f*n/(n-f),0}};
}
static inline mat4 ortho(float r, float t, float n, float f) {
    return (mat4){{1/r,0,0,0, 0,1/t,0,0, 0,0,-2/(f-n),0, 0,0,-(f+n)/(f-n),1}};
}
static inline mat4 lookat(vec3 e, vec3 c, vec3 up) {
    vec3 f = norm(sub(c, e)), s = norm(cross(f, up)), u = cross(s, f);
    return (mat4){{s.x,u.x,-f.x,0, s.y,u.y,-f.y,0, s.z,u.z,-f.z,0, -dot(s,e),-dot(u,e),dot(f,e),1}};
}
