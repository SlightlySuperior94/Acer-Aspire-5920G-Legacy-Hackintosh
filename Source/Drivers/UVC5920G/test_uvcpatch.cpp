#include <cstdio>
#include <cstring>
#include <cstdint>
#include <vector>
typedef uint8_t UInt8; typedef uint32_t UInt32;
#include "uvcpatch.h"
static std::vector<UInt8> D;
static void put(std::initializer_list<int> b) { for (int x : b) D.push_back((UInt8)x); }
static void p16(unsigned v) { D.push_back(v & 255); D.push_back(v >> 8); }
static void p32(unsigned v) { for (int i = 0; i < 4; i++) D.push_back((v >> (8 * i)) & 255); }
static const unsigned IV[] = {333333, 400000, 500000, 666666, 1000000, 2000000, 10000000};
static void frame(int idx, int w, int h) {
    put({26 + 4 * 7, 0x24, 5, idx, 0}); p16(w); p16(h); p32(w * h * 16 * 1); p32(w * h * 16 * 30); p32(w * h * 2); p32(333333); put({7});
    for (unsigned v : IV) p32(v);
}
static std::vector<UInt8> build(unsigned *vshdr) {
    D.clear();
    put({9, 2, 0, 0, 2, 1, 0, 0x80, 250});                          // config (wTotalLength patched later)
    put({8, 0x0B, 0, 2, 0x0E, 3, 0, 2});                            // IAD
    put({9, 4, 0, 0, 1, 0x0E, 1, 0, 2});                            // VC interface
    put({13, 0x24, 1, 0x00, 0x01, 0x4D, 0, 0x00, 0x6C, 0xDC, 0x02, 1, 1}); // VC header (wTotalLength 0x4D)
    put({18, 0x24, 2, 1, 1, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0x0A, 0}); // camera terminal
    put({11, 0x24, 5, 2, 1, 0, 0, 2, 0x7F, 0x15, 0});               // processing unit
    put({9, 0x24, 3, 3, 1, 1, 0, 2, 0});                            // output terminal
    put({7, 5, 0x83, 3, 16, 0, 6}); put({5, 0x25, 3, 16, 0});        // interrupt EP
    put({9, 4, 1, 0, 0, 0x0E, 2, 0, 0});                            // VS interface alt 0
    *vshdr = D.size();
    put({14, 0x24, 1, 1, 0, 0, 0x81, 0, 3, 2, 1, 0, 1, 0});         // VS input header (wTotalLength patched later)
    put({27, 0x24, 4, 1, 5, 'Y', 'U', 'Y', '2', 0, 0, 0x10, 0, 0x80, 0, 0, 0xAA, 0, 0x38, 0x9B, 0x71, 16, 1, 0, 0, 0, 0});
    frame(1, 640, 480); frame(2, 352, 288); frame(3, 320, 240); frame(4, 176, 144); frame(5, 160, 120);
    put({6, 0x24, 0x0D, 1, 1, 4});                                  // color matching
    unsigned vstot = D.size() - *vshdr;
    D[*vshdr + 4] = vstot & 255; D[*vshdr + 5] = vstot >> 8;
    const unsigned mp[] = {128, 256, 800, 1600, 0x0800 | 800, 0x1000 | 1000};
    for (int a = 1; a <= 6; a++) { put({9, 4, 1, a, 1, 0x0E, 2, 0, 0}); put({7, 5, 0x81, 5}); p16(mp[a - 1]); put({1}); }
    D[2] = D.size() & 255; D[3] = D.size() >> 8;
    return D;
}
static int ok = 0, bad = 0;
static void expect(bool c, const char *t) { if (c) ok++; else { bad++; printf("FAIL %s\n", t); } }
static void check_struct(std::vector<UInt8> &cd, unsigned hdrpos, int wantframes, int wantdef, int wantmax_w) {
    unsigned total = rd16(&cd[2]), i = 0, n = 0, alts = 0, eps = 0, maxw = 0, sum = 0; int def = -1, nf = -1;
    int vs = 0;
    while (i + 2 <= total) { unsigned bl = cd[i]; if (bl < 2 || i + bl > total) { expect(false, "walk"); return; }
        if (cd[i + 1] == 4) vs = cd[i + 5] == 0x0E && cd[i + 6] == 2;
        if (vs && cd[i + 1] == 0x24 && cd[i + 2] == 4 && bl == 27) { nf = cd[i + 4]; def = cd[i + 22]; }
        if (vs && cd[i + 1] == 0x24 && cd[i + 2] == 5) { n++; expect(cd[i + 3] == n, "frame indices 1..n"); unsigned w = rd16(&cd[i + 5]); if (w > maxw) maxw = w; }
        if (cd[i + 1] == 4 && cd[i + 2] == 1 && cd[i + 3] > 0) alts++;
        if (cd[i + 1] == 5) eps++;
        i += bl; sum = i; }
    expect(sum == total, "lengths add up to wTotalLength");
    expect((int)n == wantframes && nf == wantframes, "frame count = bNumFrameDescriptors");
    expect(def == wantdef, "bDefaultFrameIndex");
    expect((int)maxw == wantmax_w, "largest width");
    expect(alts == 6 && eps == 7, "alt settings 1-6 and endpoints intact after the shift");
    // VS header wTotalLength = header .. end of class-specific VS descriptors (up to the first alt-1 interface)
    unsigned j = hdrpos, end = hdrpos; while (j < total && !(cd[j + 1] == 4)) { j += cd[j]; end = j; }
    expect(rd16(&cd[hdrpos + 4]) == end - hdrpos, "VS header wTotalLength");
}
static void xlate_tests(const UvcMap &M) {
    UInt8 p[26] = {1, 0, 1, 2, 0x15, 0x16, 0x05, 0};               /* SET_CUR PROBE: host frame 2 (320x240) */
    expect(uvc_req_kind(&M, 0x21, 0x01, 0x0100, 0x0001, 26) == UVC_OUT, "SET_CUR PROBE is out");
    expect(uvc_req_kind(&M, 0x21, 0x01, 0x0200, 0x0001, 26) == UVC_OUT, "SET_CUR COMMIT is out");
    expect(uvc_req_kind(&M, 0xA1, 0x81, 0x0100, 0x0001, 26) == UVC_IN, "GET_CUR PROBE is in");
    expect(uvc_req_kind(&M, 0xA1, 0x87, 0x0200, 0x0001, 34) == UVC_IN, "GET_DEF COMMIT is in");
    expect(uvc_req_kind(&M, 0xA1, 0x86, 0x0100, 0x0001, 1) == UVC_NONE, "GET_INFO passes");
    expect(uvc_req_kind(&M, 0xA1, 0x85, 0x0100, 0x0001, 2) == UVC_NONE, "GET_LEN passes");
    expect(uvc_req_kind(&M, 0x21, 0x01, 0x0300, 0x0001, 11) == UVC_NONE, "still probe passes");
    expect(uvc_req_kind(&M, 0x21, 0x01, 0x0100, 0x0000, 26) == UVC_NONE, "VC interface passes");
    expect(uvc_req_kind(&M, 0x21, 0x01, 0x0200, 0x0201, 26) == UVC_NONE, "entity id in wIndex high byte (VC unit) passes");
    expect(uvc_req_kind(&M, 0x00, 0x09, 0x0001, 0x0000, 0) == UVC_NONE, "SET_CONFIGURATION passes");
    expect(uvc_xlate_out(&M, p, 26) == 1 && p[3] == 3 && p[4] == 0x15, "out: host 2 -> camera 3, interval kept");
    UInt8 q[26] = {0, 0, 1, 3};
    expect(uvc_xlate_in(&M, 0x81, q, 26) == 1 && q[3] == 2, "in GET_CUR: camera 3 -> host 2");
    UInt8 r[26] = {0, 0, 1, 1};
    uvc_xlate_in(&M, 0x81, r, 26); expect(r[3] == M.hostDefault, "in GET_CUR: hidden 640x480 -> host default");
    UInt8 s1[26] = {0, 0, 1, 1}; uvc_xlate_in(&M, 0x82, s1, 26); expect(s1[3] == 1, "GET_MIN hidden -> 1");
    UInt8 s0[26] = {0, 0, 1, 1}; uvc_xlate_in(&M, 0x87, s0, 26); expect(s0[3] == M.hostDefault, "GET_DEF hidden -> host default");
    UInt8 s2[26] = {0, 0, 1, 5}; expect(uvc_xlate_in(&M, 0x83, s2, 26) == 1 && s2[3] == 4, "GET_MAX camera 5 -> host 4");
    UInt8 s3[26] = {0, 0, 1, 1}; expect(uvc_xlate_in(&M, 0x84, s3, 26) == 0 && s3[3] == 1, "GET_RES untouched");
    UInt8 s4[26] = {0, 0, 2, 3}; expect(uvc_xlate_out(&M, s4, 26) == 0 && s4[3] == 3, "other format untouched");
    UInt8 s5[3] = {0, 0, 1}; expect(uvc_xlate_out(&M, s5, 3) == 0, "short buffer untouched");
    UInt8 s6[26] = {0, 0, 1, 9}; expect(uvc_xlate_out(&M, s6, 26) == 0 && s6[3] == 9, "out of range host index untouched");
    for (unsigned hh = 1; hh <= M.n; hh++) {                         /* round trip */
        UInt8 t[26] = {0, 0, 1, (UInt8)hh}; uvc_xlate_out(&M, t, 26); uvc_xlate_in(&M, 0x81, t, 26);
        expect(t[3] == hh, "round trip host -> camera -> host");
    }
}
int main() {
    unsigned h; char what[96]; unsigned b, a; UvcMap M;
    std::vector<UInt8> cd = build(&h); unsigned orig = cd.size();
    int n = uvc_patch(cd.data(), "cif", what, sizeof what, &b, &a, &M);
    printf("cif: %d frames, %s, %u -> %u\n", n, what, b, a);
    expect(n == 4 && a == orig - 54, "cif drops one 54-byte frame"); check_struct(cd, h, 4, 1, 352);
    expect(M.renumbered && M.n == 4 && M.h2c[1] == 2 && M.h2c[4] == 5 && M.c2h[1] == 0 && M.c2h[2] == 1 && M.vsIf == 1 && M.fmt == 1 && M.hostDefault == 1, "cif map");
    xlate_tests(M);
    n = uvc_patch(cd.data(), "cif", what, sizeof what, &b, &a, &M); expect(n == 4 && a == b, "cif twice: no change");
    cd = build(&h); n = uvc_patch(cd.data(), "qvga", what, sizeof what, &b, &a, &M);
    printf("qvga: %d frames, %s, %u -> %u\n", n, what, b, a);
    expect(n == 3 && a == orig - 108, "qvga drops two"); check_struct(cd, h, 3, 1, 320);
    expect(M.renumbered && M.n == 3 && M.h2c[1] == 3 && M.h2c[3] == 5 && M.c2h[2] == 0, "qvga map");
    cd = build(&h); n = uvc_patch(cd.data(), "vga15", what, sizeof what, &b, &a, &M);
    printf("vga15: %d frames, %s, %u -> %u\n", n, what, b, a);
    expect(n == 5 && a == orig - 12, "vga15 cuts the 3 faster intervals"); check_struct(cd, h, 5, 1, 640);
    expect(!M.renumbered && M.n == 5, "vga15: no translation");
    { UInt8 pr[26] = {1, 0, 1, 1}; expect(uvc_req_kind(&M, 0x21, 1, 0x0100, 1, 26) == UVC_NONE, "vga15: requests pass"); (void)pr; }
    unsigned f1 = h + 14 + 27; unsigned minv = ~0u; for (int j = 0; j < 4; j++) { unsigned v = rd32(&cd[f1 + 26 + 4 * j]); if (v < minv) minv = v; }
    expect(minv == 666666 && rd32(&cd[f1 + 21]) == 666666, "vga15 intervals >= 666666");
    expect(cd[f1] == 26 + 16 && cd[f1 + 25] == 4 && rd32(&cd[f1 + 26]) == 666666 && rd32(&cd[f1 + 30]) == 1000000 &&
           rd32(&cd[f1 + 38]) == 10000000, "vga15: 15, 10, 5, 1 fps, no rate twice");
    n = uvc_patch(cd.data(), "vga15", what, sizeof what, &b, &a, &M); expect(n == 5 && a == b, "vga15 twice: no change");
    // garbage: no VS descriptors
    std::vector<UInt8> g = {9, 2, 9, 0, 1, 1, 0, 0x80, 50};
    n = uvc_patch(g.data(), "cif", what, sizeof what, &b, &a, &M); expect(n == -1, "no VS: -1");
    // truncated / corrupt lengths
    cd = build(&h); cd[h + 14] = 0; n = uvc_patch(cd.data(), "cif", what, sizeof what, &b, &a, &M); expect(n == -1, "bLength 0: untouched");
    printf("%d ok, %d failed\n", ok, bad);
    return bad != 0;
}
