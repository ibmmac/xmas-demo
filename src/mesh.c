// Procedural geometry: every shape in the demo is generated here.
#include <stdlib.h>
#include <string.h>
#include "demo.h"

static int vcap, icap;
static int vtx(MeshData *d, vec3 p, vec3 n, float u, float v) {
    if (d->nv == vcap) d->v = realloc(d->v, sizeof(Vertex) * (vcap = vcap ? vcap * 2 : 256));
    d->v[d->nv] = (Vertex){{p.x, p.y, p.z}, {n.x, n.y, n.z}, {u, v}};
    return d->nv++;
}
static void tri(MeshData *d, int a, int b, int c) {
    if (d->ni + 3 > icap) d->i = realloc(d->i, sizeof(unsigned) * (icap = icap ? icap * 2 : 768));
    d->i[d->ni++] = a; d->i[d->ni++] = b; d->i[d->ni++] = c;
}
// Flat polygon (3 or 4 points); the winding defines the normal.
static void face(MeshData *d, const vec3 *p, int n) {
    vec3 nn = norm(cross(sub(p[1], p[0]), sub(p[2], p[0])));
    static const float uv[4][2] = {{0,0},{1,0},{1,1},{0,1}};
    int b = d->nv;
    for (int i = 0; i < n; i++) vtx(d, p[i], nn, uv[i][0], uv[i][1]);
    tri(d, b, b + 1, b + 2);
    if (n == 4) tri(d, b, b + 2, b + 3);
}
// Surface of revolution around Y; profile runs bottom to top as (radius, y).
static void lathe(MeshData *d, const float (*pr)[2], int n, int seg, bool flat) {
    for (int k = 0; k + 1 < n; k++) {
        int b = d->nv;
        for (int e = 0; e < 2; e++) {
            int j = k + e;
            float dx, dy;
            if (flat) { dx = pr[k+1][0]-pr[k][0]; dy = pr[k+1][1]-pr[k][1]; }
            else {
                int j0 = j > 0 ? j-1 : j, j1 = j+1 < n ? j+1 : j;
                dx = pr[j1][0]-pr[j0][0]; dy = pr[j1][1]-pr[j0][1];
            }
            for (int s = 0; s <= seg; s++) {
                float a = TAU * s / seg, c = cosf(a), z = sinf(a);
                vtx(d, v3(pr[j][0]*c, pr[j][1], pr[j][0]*z), norm(v3(dy*c, -dx, dy*z)), pr[j][1], (float)s/seg);
            }
        }
        for (int s = 0; s < seg; s++) {
            int a = b + s, c = a + seg + 1;
            if (pr[k][0] > 0) tri(d, a, c, a + 1);          // skip slivers at the poles
            if (pr[k+1][0] > 0) tri(d, a + 1, c, c + 1);
        }
    }
}
static void sphere(MeshData *d, int seg, int rings) {
    float p[40][2];
    for (int i = 0; i <= rings; i++) {
        float a = PIf * i / rings - PIf / 2;
        p[i][0] = i == 0 || i == rings ? 0 : cosf(a); p[i][1] = sinf(a);
    }
    lathe(d, (const float(*)[2])p, rings + 1, seg, false);
}
// Tube along a planar path (XY plane); u = arc length, v = angle, used by the candy stripes.
static void tube(MeshData *d, const vec3 *p, int n, float r, int seg, bool closed) {
    float L = 0; int b = d->nv;
    for (int i = 0; i < n; i++) {
        vec3 a = p[i > 0 ? i-1 : closed ? n-2 : 0], c = p[i < n-1 ? i+1 : closed ? 1 : n-1];
        vec3 t = norm(sub(c, a)), side = v3(t.y, -t.x, 0), up = v3(0, 0, 1);
        if (i) L += len(sub(p[i], p[i-1]));
        for (int s = 0; s <= seg; s++) {
            float q = TAU * s / seg;
            vec3 nn = add(mulf(side, cosf(q)), mulf(up, sinf(q)));
            vtx(d, add(p[i], mulf(nn, r)), nn, L, (float)s/seg);
        }
    }
    for (int i = 0; i + 1 < n; i++) for (int s = 0; s < seg; s++) {
        int a = b + i*(seg+1) + s, c = a + seg + 1;
        tri(d, a, a + 1, c); tri(d, a + 1, c + 1, c);
    }
}
static void ring(MeshData *d, float r, int n, int seg) {
    vec3 p[80];
    for (int i = 0; i <= n; i++) p[i] = v3(cosf(TAU*(i%n)/n), sinf(TAU*(i%n)/n), 0);
    tube(d, p, n + 1, r, seg, true);
}
// Flat village green in the middle, rolling hills outside.
float terrain(float x, float z) {
    float r = sqrtf(x*x + z*z), s = sstep(17, 60, r);
    return s * (4 + 3*sinf(x*.11f + 1)*cosf(z*.09f) + 2*sinf(x*.21f + z*.17f))
         + .06f*sinf(x*1.1f)*cosf(z*.9f) + .04f*sinf(x*.6f + z*1.7f);
}
// Clusters of small static pieces are baked into one mesh: some drivers are slow with thousands of tiny instances.
// uv.x encodes the colour: 0..1 = shade of green, 2 = snow, 3 = bark, 4..5 = shade of straw, 6..7 = shade of wool.
static void append(MeshData *d, const MeshData *s, mat4 M, float code) {
    vec3 c[3]; float q[3]; int b = d->nv;
    for (int k = 0; k < 3; k++) { c[k] = v3(M.m[k*4], M.m[k*4+1], M.m[k*4+2]); q[k] = dot(c[k], c[k]); }
    for (int i = 0; i < s->nv; i++) {
        const Vertex *v = &s->v[i];
        vec3 n = add(add(mulf(c[0], v->n[0]/q[0]), mulf(c[1], v->n[1]/q[1])), mulf(c[2], v->n[2]/q[2]));
        vtx(d, xform(M, v3(v->p[0], v->p[1], v->p[2])), norm(n), code, 0);
    }
    for (int i = 0; i < s->ni; i += 3) tri(d, b + s->i[i], b + s->i[i+1], b + s->i[i+2]);
}
static void bake_fir(MeshData *d, const MeshData *needle) {        // unit height; bulbs in scenes.c use the same outline
    const int n = 1800; const float R = .36f;
    for (int i = 0; i < n; i++) {                                   // branches on a golden-angle spiral
        float k = (i + .5f) / n, y = .09f + .89f * (1 - sqrtf(1 - k)), q = 1 - (y - .09f) / .91f;
        float tier = fractf(q * 7.5f), r = R * q * (.72f + .34f * tier) + .005f, a = i * 2.39996f + .3f * hash1(i);
        float cx = cosf(a), cz = sinf(a), s = (.017f + .021f * q) * (.8f + .5f * hash1(i*3));
        vec3 tip = v3(cx*r, y - .13f*r - .005f, cz*r), root = v3(cx*r*.3f, y + .1f*r + .011f, cz*r*.3f);
        append(d, needle, seg(root, tip, s), hash1(i*7) * .99f);
        if (hash1(i*11) < .17f) {                                   // a little snow on the ends
            vec3 b = mix3(root, tip, .55f), e = tip; b.y += s*.55f; e.y += s*.35f;
            append(d, needle, seg(b, e, s*.75f), 2);
        }
    }
}
static void bake_straw(MeshData *d, const MeshData *needle, vec3 ext, int n, int seed, float len) {
    for (int i = 0; i < n; i++) {
        float a = hash1(seed+i*5)*TAU, e = (hash1(seed+i*7)-.4f)*.5f;
        vec3 p = v3((hash1(seed+i*2)-.5f)*ext.x, hash1(seed+i*3)*ext.y, (hash1(seed+i*11)-.5f)*ext.z), v = v3(cosf(a)*len*.5f, e*len*.5f, sinf(a)*len*.5f);
        append(d, needle, seg(sub(p, v), add(p, v), .011f), 4 + .99f*hash1(seed+i*13));
    }
}
MeshData mesh_build(Mesh m) {
    MeshData needle = {0}, cone = {0}, dot = {0};
    if (m >= M_FIR && m <= M_FLEECE) { needle = mesh_build(M_NEEDLE); cone = mesh_build(M_CONE); dot = mesh_build(M_BALL); }
    MeshData d; memset(&d, 0, sizeof d); vcap = icap = 0;
    switch (m) {
    case M_CUBE:
        for (int ax = 0; ax < 3; ax++) for (int s = -1; s <= 1; s += 2) {
            static const float q[4][2] = {{-.5f,-.5f},{.5f,-.5f},{.5f,.5f},{-.5f,.5f}};
            vec3 p[4];
            for (int i = 0; i < 4; i++) {
                float c[3];
                c[ax] = s * .5f; c[(ax+1)%3] = q[i][0]*s; c[(ax+2)%3] = q[i][1];
                p[i] = v3(c[0], c[1], c[2]);
            }
            face(&d, p, 4);
        }
        break;
    case M_SPHERE: sphere(&d, 32, 18); break;
    case M_BALL: sphere(&d, 12, 8); break;
    case M_DOT: sphere(&d, 7, 4); break;
    case M_CYL: { const float p[][2] = {{0,0},{1,0},{1,1},{0,1}}; lathe(&d, p, 4, 12, true); break; }
    case M_CONE: { const float p[][2] = {{0,0},{1,0},{0,1}}; lathe(&d, p, 3, 14, true); break; }
    case M_NEEDLE: { const float p[][2] = {{1,0},{0,1}}; lathe(&d, p, 2, 6, true); break; }
    case M_PRISM: {
        vec3 a = v3(-.5f,0,.5f), b = v3(.5f,0,.5f), c = v3(0,1,.5f), e = v3(-.5f,0,-.5f), f = v3(.5f,0,-.5f), g = v3(0,1,-.5f);
        face(&d, (vec3[]){a,b,c}, 3); face(&d, (vec3[]){f,e,g}, 3);
        face(&d, (vec3[]){b,f,g,c}, 4); face(&d, (vec3[]){e,a,c,g}, 4); face(&d, (vec3[]){e,f,b,a}, 4);
        break; }
    case M_TORUS: ring(&d, .09f, 56, 8); break;
    case M_BOW: ring(&d, .11f, 14, 5); break;
    case M_HALO: ring(&d, .035f, 30, 5); break;
    case M_STAR: {
        vec3 o[10];
        for (int i = 0; i < 10; i++) {
            float a = PIf/2 + i*PIf/5, r = i & 1 ? .42f : 1;
            o[i] = v3(cosf(a)*r, sinf(a)*r, 0);
        }
        for (int i = 0; i < 10; i++) {
            face(&d, (vec3[]){v3(0,0,.3f), o[i], o[(i+1)%10]}, 3);
            face(&d, (vec3[]){v3(0,0,-.3f), o[(i+1)%10], o[i]}, 3);
        }
        break; }
    case M_ROBE: {
        const float p[][2] = {{0,0},{.5f,0},{.47f,.12f},{.36f,.5f},{.29f,.85f},{.28f,1.02f},{.23f,1.14f},{.1f,1.22f},{0,1.24f}};
        lathe(&d, p, 9, 20, false); break; }
    case M_CANE: {
        vec3 p[32]; int n = 0;
        for (int i = 0; i <= 10; i++) p[n++] = v3(0, i*.2f, 0);
        for (int i = 1; i <= 14; i++) { float a = PIf - i*PIf*1.1f/14; p[n++] = v3(.45f + .45f*cosf(a), 2 + .45f*sinf(a), 0); }
        tube(&d, p, n, .13f, 12, false); break; }
    case M_FIR: bake_fir(&d, &needle); break;
    case M_PINE:
        append(&d, &needle, S(.05f, .5f, .05f), 3);
        for (int i = 0; i < 4; i++) {
            float b = .14f + .2f*i, r = .27f - .055f*i, h = .34f;
            append(&d, &cone, mul(T(0,b,0), S(r,h,r)), .15f);
            append(&d, &cone, mul(T(0,b+h*.36f,0), S(r*.69f,h*.68f,r*.69f)), 2);
        }
        break;
    case M_STRAWBED: bake_straw(&d, &needle, v3(6.4f,.05f,4.4f), 420, 100, .42f); break;
    case M_CRIBSTRAW: bake_straw(&d, &needle, v3(.52f,.12f,1.05f), 110, 900, .32f); break;
    case M_FLEECE:
        for (int i = 0; i < 16; i++) {
            float a = i*2.39996f, y = 1 - 2*(i+.5f)/16, r = sqrtf(1 - y*y);
            append(&d, &dot, mul(T(cosf(a)*r*.17f, .44f + y*.13f, sinf(a)*r*.31f), S(.15f,.14f,.15f)), 6 + .99f*hash1(i));
        }
        break;
    case M_TERRAIN: {
        const int N = 90; const float R = 100;
        for (int j = 0; j <= N; j++) for (int i = 0; i <= N; i++) {
            float u = 2.f*i/N - 1, v = 2.f*j/N - 1;       // denser towards the middle
            float x = R*u*(.35f + .65f*fabsf(u)), z = R*v*(.35f + .65f*fabsf(v)), e = .1f;
            vec3 nn = norm(v3(terrain(x-e,z)-terrain(x+e,z), 2*e, terrain(x,z-e)-terrain(x,z+e)));
            vtx(&d, v3(x, terrain(x,z), z), nn, x, z);
        }
        for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
            int a = j*(N+1) + i, c = a + N + 1;
            tri(&d, a, c, a+1); tri(&d, a+1, c, c+1);
        }
        break; }
    default: break;
    }
    free(needle.v); free(needle.i); free(cone.v); free(cone.i); free(dot.v); free(dot.i);
    return d;
}
