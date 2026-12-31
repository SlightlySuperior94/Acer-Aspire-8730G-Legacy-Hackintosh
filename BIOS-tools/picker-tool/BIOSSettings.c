/* BIOSSettings-8730G.efi - BIOS settings of the Aspire 8730G (BIOS V1.13) from the OpenCore picker, 24 Dec 2026.
 * Changes only settings that the BIOS keeps in its battery-backed settings memory (CMOS), exactly as its own Setup does, with both of the
 * BIOS's checksums. No flash write, no EC access. Nothing is written before a key is pressed.
 *  - It stops at once unless this is an Aspire 8730 with V1.13 and both checksums, worked out here, are the ones the BIOS stored.
 *  - Only the bytes in "may" can be written. Every change is read back and checked; if anything differs, the old bytes go back.
 *  - The settings from before are saved in \BIOS-SETTINGS\before.txt before the first change, and never overwritten. If that fails, no change.
 *  - Way back without this tool: F2, Main, Network Boot and D2D Recovery = Enabled. Not Load Setup Defaults: that also puts the internal disk
 *    first in the boot order and turns the F12 menu off. */
typedef unsigned long long u64; typedef unsigned int u32; typedef unsigned short u16; typedef unsigned char u8; typedef __SIZE_TYPE__ UN;
#define EFIAPI __attribute__((ms_abi))
typedef UN ST_; typedef void *H; typedef struct { u32 a; u16 b, c; u8 d[8]; } GUID;
typedef struct { u64 sig; u32 rev, size, crc, res; } HDR;
typedef struct TXT { void *Reset; ST_ (EFIAPI *Out)(struct TXT *, const u16 *); void *Test, *Query, *SetMode, *Attr; ST_ (EFIAPI *Clear)(struct TXT *); } TXT;
typedef struct { u16 scan, uni; } KEY;
typedef struct TIN { void *Reset; ST_ (EFIAPI *Key)(struct TIN *, KEY *); } TIN;
typedef struct { HDR h; void *f[44]; } BS;
typedef struct { HDR h; void *vendor; u32 rev; H cih; TIN *in; H coh; TXT *out; H eh; void *e, *rt; BS *bs; } ST;
typedef struct { u32 rev; H parent; ST *st; H dev; } LI;
typedef struct FP { u64 rev; ST_ (EFIAPI *Open)(struct FP *, struct FP **, const u16 *, u64, u64); ST_ (EFIAPI *Close)(struct FP *); void *Delete;
    ST_ (EFIAPI *Read)(struct FP *, UN *, void *); ST_ (EFIAPI *Write)(struct FP *, UN *, const void *); } FP;
typedef struct FS { u64 rev; ST_ (EFIAPI *Open)(struct FS *, FP **); } FS;
static const GUID gLi = {0x5B1B31A1,0x9562,0x11d2,{0x8E,0x3F,0,0xA0,0xC9,0x69,0x72,0x3B}}, gFs = {0x964e5b22,0x6459,0x11d2,{0x8e,0x39,0,0xa0,0xc9,0x69,0x72,0x3b}};
static ST *st; static FP *root;
#include "tokens.h"

typedef struct { const char *name, *key, *v[2]; u8 idx, bit, best; } ITEM;
static const ITEM it[] = {                      /* the first one is the tab switch */
    {"Intel tab in the BIOS",   "intel-tab",    {"hidden", "shown"}, 0x20, 3, 1},
    {"F12 boot menu",           "f12-menu",     {"off", "on"},       0xE1, 5, 1},
    {"Network boot",            "network-boot", {"off", "on"},       0xE1, 7, 0},
    {"D2D recovery (Alt+F10)",  "d2d-recovery", {"off", "on"},       0xE1, 1, 0},
    {"HPET timer",              "hpet",         {"off", "on"},       0xB8, 1, 1},
    {"Virtualization (VT-x)",   "vt-x",         {"off", "on"},       0x37, 0, 1},
};
#define NI (sizeof it / sizeof it[0])
static const u8 may[] = {0x20, 0x37, 0xB8, 0xE1, 0x2E, 0x2F, 0x3A, 0x3B};
/* only read here, and named so that you can set them by hand: kept in the BIOS chip, or (var 0, CMOS 35h) under a third checksum */
static const struct { const char *var; u8 shift, w, best; const char *where, *want; } hand[] = {
    {0,          0, 1, 0,  "Intel > CPU Control > No Execute Mode Mem Protection", "Enabled"},
    {"SetupPPM", 5, 2, 3,  "Intel > CPU Control > Thermal Control Circuit", "TM1 and TM2"},
    {"SetupPPM", 0, 1, 1,  "Intel > CPU Control > Intel(R) SpeedStep(tm)", "Enabled"},
    {"SetupPPM", 1, 1, 1,  "Intel > CPU Control > CX States", "Enabled"},
    {"SetupPPM", 3, 1, 1,  "Intel > CPU Control > Enhanced C-states", "Enabled"},
    {"SetupVTD", 0, 1, 0,  "Intel > CPU Control > Penryn CPU Control > VTD Feature", "Disabled"},
    {"SetupICH", 11, 2, 1, "Main > SATA Mode", "AHCI"},
    {"SetupICH", 5, 1, 1,  "Intel > ICH Control > Integrated Device Control > ICH USB Control > Legacy USB Support", "Enabled"},
    {"LegacyBoot", 0, 1, 1, "Intel > Legacy OS Boot", "Enabled"},
};

static void outb(u16 p, u8 v) { __asm__ volatile("outb %0,%1" : : "a"(v), "Nd"(p)); }
static u8 inb(u16 p) { u8 v; __asm__ volatile("inb %1,%0" : "=a"(v) : "Nd"(p)); return v; }
static void say(const char *s) { u16 t[2] = {0, 0}; for (; *s; s++) { if (*s == '\n') { t[0] = '\r'; st->out->Out(st->out, t); } t[0] = (u8)*s; st->out->Out(st->out, t); } }
static void pad(const char *s, int n) { say(s); while (*s++) n--; while (n-- > 0) say(" "); }
static int has(const u8 *p, UN n, const char *s, int step) {    /* where the text is, step 2 = 16-bit letters; -1 = not there */
    UN l = 0; while (s[l]) l++;
    for (UN i = 0; i + l * step <= n; i++) { UN k = 0; while (k < l && p[i + k * step] == (u8)s[k] && (step == 1 || !p[i + k * step + 1])) k++; if (k == l) return (int)i; }
    return -1;
}

#ifndef TEST
static u8 rd(u8 i) { u16 p = i & 0x80 ? 0x72 : 0x70; outb(p, i); return inb(p + 1); }
static void wr(u8 i, u8 v) { u16 p = i & 0x80 ? 0x72 : 0x70; outb(p, i); outb(p + 1, v); }
static const volatile u32 *store = (const volatile u32 *)0xFFF80000ull;     /* the saved settings in the BIOS chip, read only */
static int right_pc(void) {                     /* the firmware's own SMBIOS table */
    for (UN a = 0xF0000; a < 0xFFFE0; a += 16) { const u8 *p = (const u8 *)a;
        if (has(p, 4, "_SM_", 1) || has(p + 16, 5, "_DMI_", 1)) continue;
        const u8 *t = (const u8 *)(UN)*(const u32 *)(p + 0x18); UN n = *(const u16 *)(p + 0x16);
        return has(t, n, "Aspire 8730", 1) >= 0 && has(t, n, "V1.13", 1) >= 0;
    }
    return 0;
}
#else
#include "test.h"
#endif

static UN lock(void) { UN f; __asm__ volatile("pushfq; popq %0; cli" : "=r"(f)); return f; }
static void unlock(UN f) { if (f & 0x200) __asm__ volatile("sti"); }
static void take(u8 *c) { UN f = lock(); for (u32 i = 0x0E; i < 256; i++) c[i] = rd((u8)i); unlock(f); }
static u32 sum1(const u8 *c) { u32 s = 0; for (u32 i = 0x10; i < 0x2E; i++) s += c[i]; return s & 0xFFFF; }
static u32 crc8(u32 r, u32 v) { r ^= v & 0xFF; for (int i = 0; i < 8; i++) r = r & 1 ? (r >> 1) ^ 0x2001 : r >> 1; return r; }
static u32 sum2(const u8 *c) {                  /* the BIOS's own bit sum (ror 1, xor A001h = shift, xor 2001h) over every covered setting, each as a 16-bit value */
    u32 r = 0x064C;
    for (u32 k = 0; k < sizeof tok / 2; k++) {
        u32 b = (tok[k] & 0x3FF) + (tok[k] & 0x8000 ? 0x400 : 0), w = ((tok[k] >> 11) & 15) + 1;
        if (tok[k] & 0x400) { for (u32 i = 0; i < w; i++) r = crc8(r, c[b / 8 + i]); continue; }
        u32 v = 0; for (u32 i = 0; i < w; i++) v |= (u32)((c[(b + i) / 8] >> ((b + i) & 7)) & 1) << i;
        r = crc8(crc8(r, v), v >> 8);
    }
    return r;
}
static int good(const u8 *c) { return sum1(c) == (u32)(c[0x2E] << 8 | c[0x2F]) && sum2(c) == (u32)(c[0x3B] << 8 | c[0x3A]); }
static u8 val(const u8 *c, u32 k) { return (c[it[k].idx] >> it[k].bit) & 1; }

/* 0 = done and checked, 1 = the old settings are back, 2 = not even that */
static int put(const u8 *old, const u8 *want) {
    static u8 n[256], now[256]; u32 i; int r = 0;
    for (i = 0; i < 256; i++) n[i] = old[i];
    for (i = 0; i < NI; i++) n[it[i].idx] = (u8)((n[it[i].idx] & ~(1 << it[i].bit)) | want[i] << it[i].bit);
    u32 s = sum1(n); n[0x2E] = (u8)(s >> 8); n[0x2F] = (u8)s;
    s = sum2(n); n[0x3A] = (u8)s; n[0x3B] = (u8)(s >> 8);
    for (;;) {
        const u8 *g = r ? old : n; UN f = lock();
        for (i = 0; i < sizeof may; i++) if (rd(may[i]) != g[may[i]]) wr(may[i], g[may[i]]);
        unlock(f); take(now); s = good(now);
        for (i = 0; i < sizeof may; i++) if (now[may[i]] != g[may[i]]) s = 0;
        if (s || r == 1) return s ? r : 2;
        r = 1;
    }
}

static FP *file(const u16 *n, u64 mode, u64 attr) { FP *f = 0; return root && !root->Open(root, &f, n, mode, attr) ? f : 0; }
static int load(u8 *v) {                        /* the saved settings; 0 if there is no whole set */
    static u8 b[1024]; UN n = sizeof b; FP *f = file(L"BIOS-SETTINGS\\before.txt", 1, 0); int ok = 1;
    if (!f) return 0;
    if (f->Read(f, &n, b)) n = 0;
    f->Close(f);
    for (u32 i = 0; i < NI; i++) {
        int p = has(b, n, it[i].key, 1); u32 l = 0; while (it[i].key[l]) l++;
        if (p < 0 || p + l + 1 >= n || b[p + l] != '=' || (b[p + l + 1] & 0xFE) != '0') ok = 0; else v[i] = b[p + l + 1] & 1;
    }
    return ok;
}
static int save(const u8 *c) {                  /* written, then read back */
    static char b[1024]; UN n = 0, w; u8 v[NI]; FP *f = file(L"BIOS-SETTINGS", 0x8000000000000003ull, 0x10); const char *p;
    if (f) f->Close(f);
    for (p = "Aspire 8730G BIOS settings from before the change\r\n"; *p;) b[n++] = *p++;
    for (u32 i = 0; i < NI; i++) { for (p = it[i].key; *p;) b[n++] = *p++; b[n++] = '='; b[n++] = (char)('0' + val(c, i)); b[n++] = '\r'; b[n++] = '\n'; }
    w = n;
    if (!(f = file(L"BIOS-SETTINGS\\before.txt", 0x8000000000000003ull, 0))) return 0;
    if (f->Write(f, &w, b)) w = 0;
    f->Close(f);
    if (w != n || !load(v)) return 0;
    for (u32 i = 0; i < NI; i++) if (v[i] != val(c, i)) return 0;
    return 1;
}

/* the modded BIOS shows the tab whatever the switch says: Acer's Setup record is in its place in the chip, but its packed code differs. Anything else = stock */
static int always;
static int modded(void) {
    static const u32 hd[] = {0xB38600F8, 0x02003D29, 0x3030545F, 0x00000000, 0x000000FF, 0x00000000, 0x01003D11, 0x00003D05, 0x000098F4};
    const volatile u32 *r = (const volatile u32 *)0xFFED0EF4ull;
    for (u32 i = 0; i < 9; i++) if (r[i] != hd[i]) return 0;
    return r[9] != 0xBD8C202B;
}
static void nap(void) { ((ST_ (EFIAPI *)(UN))st->bs->f[28])(20000); }
static u16 key(void) {                          /* only a key pressed after half a quiet second counts: not a double or held one from the picker */
    KEY k; for (int n = 0; n < 25; n++, nap()) if (!st->in->Key(st->in, &k)) n = -1;
    for (;; nap()) if (!st->in->Key(st->in, &k)) return k.scan == 0x17 ? 'q' : k.uni;
}
static void byhand(const u8 *c) {
    static u32 s[0x1000]; const u8 *b = (const u8 *)s; int n = 0;
    for (u32 i = 0; i < 0x1000; i++) s[i] = store[i];
    for (u32 i = 0; i < sizeof hand / sizeof hand[0]; i++) {
        u32 v = c[0x35];
        if (hand[i].var) {
            int p = has(b, 0x4000, hand[i].var, 2);                 /* exactly one copy, or it is not known which counts */
            if (p < 10 || p > 0x3F00 || has(b + p + 2, 0x3FFE - p, hand[i].var, 2) >= 0 || b[p - 7] > 64) {
                say("\nThe settings kept in the BIOS chip could not be read, so they are not listed.\n"); return;
            }
            v = *(const u16 *)(b + p - 10 + b[p - 7]);
        }
        if (((v >> hand[i].shift) & ((1u << hand[i].w) - 1)) == hand[i].best) continue;
        if (!n++) say(always || val(c, 0) ? "\nBest set by hand with F2 at the Acer logo, this tool can't reach it:\n" :
                                  "\nBest set by hand with F2 at the Acer logo, once the Intel tab is shown:\n");
        say("  "); say(hand[i].where); say(" = "); say(hand[i].want); say("\n");
    }
    if (!n) say("\nThe settings this tool can't reach are already right.\n");
}
/* the volume OpenCore was started from: this image's own, or OpenCore's (it starts tools from memory, without a volume),
 * or else the first one with OpenCore on it */
static FP *vol(H dev) {
    ST_ (EFIAPI *proto)(H, const GUID *, void **) = (void *)st->bs->f[16]; FS *fs = 0; FP *r = 0, *t = 0;
    if (!dev || proto(dev, &gFs, (void **)&fs) || fs->Open(fs, &r)) return 0;
    if (r->Open(r, &t, L"EFI\\OC\\OpenCore.efi", 1, 0)) { r->Close(r); return 0; }
    t->Close(t); return r;
}
static void find(H image) {
    ST_ (EFIAPI *proto)(H, const GUID *, void **) = (void *)st->bs->f[16]; LI *li; UN n = 0; H *h = 0;
    for (int up = 0; up < 2 && image && !proto(image, &gLi, (void **)&li) && li; up++, image = li->parent) if ((root = vol(li->dev))) return;
    if (((ST_ (EFIAPI *)(int, const GUID *, void *, UN *, H **))st->bs->f[36])(2, &gFs, 0, &n, &h)) return;
    for (UN i = 0; i < n && !root; i++) root = vol(h[i]);
}
ST_ EFIAPI efi_main(H image, ST *s) {
    static u8 c[256], want[NI], old[NI]; u16 k = 0; u32 i;
    st = s; st->out->Clear(st->out); say("BIOS settings, Aspire 8730G\n\n");
    if (!right_pc()) { say("This is not an Aspire 8730G with BIOS V1.13. Nothing was changed. Press a key.\n"); key(); return 0; }
    find(image); always = modded();
    for (;;) {
        int have = load(old), diff = 0, other = 0;
        take(c);
        if (!good(c)) { say("The checksums of the settings memory are not the expected ones.\nNothing was changed. Press a key.\n"); key(); return 0; }
        pad("", 30); pad("Now", 10); pad("Best for macOS", 16); say(have ? "Before\n" : "\n");
        for (i = 0; i < NI; i++) {
            u8 v = !i && always ? 1 : val(c, i); int d = v != it[i].best; if (i) other += d;
            say("  "); pad(it[i].name, 28); pad(it[i].v[v], 10); pad(it[i].v[it[i].best], 8); pad(d ? "<" : "", 8); say(have ? it[i].v[!i && always ? 1 : old[i]] : ""); say("\n");
        }
        byhand(c);
        say("\n  1    Use the best settings for macOS\n");
        if (!always) { say("  2    "); say(val(c, 0) ? "Hide" : "Show"); say(" the Intel tab, change nothing else\n"); }
        if (have) say("  3    Put back all the settings in the Before column\n");
        else if (!other) say("       (no settings from before are saved on this drive)\n");
        say("  Esc  Back to the picker\n\n");
        do k = key(); while (k != '1' && !(k == '2' && !always) && !(k == '3' && have) && k != 'q');
        if (k == 'q') return 0;
        take(c); if (!good(c)) continue;            /* the BIOS may have stored something while the menu was open */
        for (i = 0; i < NI; i++) want[i] = k == '1' ? it[i].best : k == '3' ? old[i] : val(c, i);
        if (k == '2') want[0] ^= 1;
        if (always) want[0] = val(c, 0);
        diff = 0; for (i = 0; i < NI; i++) diff += want[i] != val(c, i);
        if (!diff) say("Everything is set like that already. Nothing was changed.\n");
        else if (k == '1' && other && !have && !save(c)) say("The settings from before could not be saved on this drive.\nNothing was changed.\n");
        else switch (put(c, want)) {
            case 0: say("Done, read back and checked. It counts from the next start: restart, and\npress F2 at the Acer logo to look.\n");
                    if (k == '1') say("To undo it without this tool: F2, Main, set Network Boot and D2D Recovery to\nEnabled. A visible Intel tab does no harm.\n");
                    break;
            case 1: say("The settings memory did not take the change. The old settings are back.\n"); break;
            default: say("The settings memory did not take the change. The BIOS may load\nits own defaults at the next start. The laptop still starts, but from the internal\n"
                         "disk first and without the F12 menu: set both again with F2. Press a key.\n"); key(); return 0;
        }
        say("Press a key.\n"); key(); st->out->Clear(st->out); say("BIOS settings, Aspire 8730G\n\n");
    }
}
