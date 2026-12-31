/* Pure update logic (0.1.0-beta.14 update round): semver compare, GitHub
 * releases feed parsing, release notes excerpt, SHA-256. No LVGL and no
 * network I/O; compiled with the shell and the host unit tests. */
#include "ui_update.h"
#include "ui_pkg.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int is_num(char c) { return c >= '0' && c <= '9'; }
static int is_hex(char c) { return is_num(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }

int ui_version_parse(const char *tag, UiVersion *out) {
    if (out) memset(out, 0, sizeof(*out));
    if (!tag || !out) return 0;
    while (*tag == ' ' || *tag == '\t' || *tag == '\n' || *tag == '\r') tag++;
    if (*tag == 'v' || *tag == 'V') tag++;
    int part[3] = { 0, 0, 0 };
    for (int i = 0; i < 3; i++) {
        if (!is_num(*tag)) return 0;
        long v = 0;
        while (is_num(*tag)) {
            v = v * 10 + (*tag - '0');
            if (v > 1000000) return 0;
            tag++;
        }
        part[i] = (int)v;
        if (i < 2) {
            if (*tag != '.') return 0;
            tag++;
        }
    }
    if (*tag == '-') {
        tag++;
        size_t n = 0;
        while (*tag && *tag != '+' && *tag != ' ' && *tag != '\t' && *tag != '\n' && *tag != '\r') {
            unsigned char c = (unsigned char)*tag++;
            if (c == '.') {
                if (n == 0 || (n && out->pre[n - 1] == '.')) return 0;
                if (n + 1 >= sizeof(out->pre)) return 0;
                out->pre[n++] = '.';
            } else if (is_num(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-') {
                if (n + 1 >= sizeof(out->pre)) return 0;
                out->pre[n++] = (char)c;
            } else {
                return 0;
            }
        }
        if (n == 0 || out->pre[n - 1] == '.') return 0;
        out->pre[n] = 0;
    } else if (*tag == '+') {
        /* Build metadata follows "+": ignored. */
    }
    if (*tag == '+') {
        tag++;
        while (*tag && *tag != ' ' && *tag != '\t' && *tag != '\n' && *tag != '\r') tag++;
    }
    while (*tag == ' ' || *tag == '\t' || *tag == '\n' || *tag == '\r') tag++;
    if (*tag) return 0;
    out->major = part[0];
    out->minor = part[1];
    out->patch = part[2];
    out->valid = 1;
    return 1;
}

static int pre_cmp(const char *a, const char *b) {
    if (!a[0] && !b[0]) return 0;
    if (!a[0]) return 1;   /* no pre-release is newer */
    if (!b[0]) return -1;
    const char *pa = a, *pb = b;
    for (;;) {
        const char *ea = pa, *eb = pb;
        while (*ea && *ea != '.') ea++;
        while (*eb && *eb != '.') eb++;
        size_t la = (size_t)(ea - pa), lb = (size_t)(eb - pb);
        int na = la > 0, nb = lb > 0;
        for (size_t i = 0; i < la && na; i++) if (!is_num(pa[i])) na = 0;
        for (size_t i = 0; i < lb && nb; i++) if (!is_num(pb[i])) nb = 0;
        int c;
        if (na && nb) {
            size_t ia = 0, ib = 0;
            while (ia + 1 < la && pa[ia] == '0') ia++;
            while (ib + 1 < lb && pb[ib] == '0') ib++;
            size_t ra = la - ia, rb = lb - ib;
            if (ra != rb) c = ra < rb ? -1 : 1;
            else c = strncmp(pa + ia, pb + ib, la - ia);
        } else if (na != nb) {
            c = na ? -1 : 1;   /* numeric identifiers sort before text */
        } else {
            size_t m = la < lb ? la : lb;
            c = m ? strncmp(pa, pb, m) : 0;
            if (c == 0 && la != lb) c = la < lb ? -1 : 1;
        }
        if (c != 0) return c;
        if (!*ea && !*eb) return 0;
        if (!*ea) return -1;
        if (!*eb) return 1;
        pa = ea + 1;
        pb = eb + 1;
    }
}

int ui_version_cmp(const UiVersion *a, const UiVersion *b) {
    if (!a || !b || !a->valid || !b->valid) return 0;
    if (a->major != b->major) return a->major < b->major ? -1 : 1;
    if (a->minor != b->minor) return a->minor < b->minor ? -1 : 1;
    if (a->patch != b->patch) return a->patch < b->patch ? -1 : 1;
    return pre_cmp(a->pre, b->pre);
}

int ui_update_channel_allows(int prerelease, int channel) {
    if (channel == UI_UPD_CHANNEL_BETA) return 1;
    return prerelease ? 0 : 1;
}

int ui_update_due(long long last_check, long long now, long long interval) {
    if (interval <= 0) interval = UI_UPD_INTERVAL_SEC;
    if (last_check <= 0 || now < last_check) return 1;
    return now - last_check >= interval;
}

/* ---------- small JSON scanner ---------- */
static const char *j_ws(const char *p) {
    while (p && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++;
    return p;
}

static const char *j_skip_string(const char *p) {
    if (!p || *p != '"') return p;
    p++;
    while (*p) {
        if (*p == '\\' && p[1]) { p += 2; continue; }
        if (*p == '"') return p + 1;
        p++;
    }
    return p;
}

static const char *j_skip_value(const char *p) {
    p = j_ws(p);
    if (!p || !*p) return p;
    if (*p == '"') return j_skip_string(p);
    if (*p == '{' || *p == '[') {
        char open = *p, close = open == '{' ? '}' : ']';
        int depth = 0;
        while (*p) {
            if (*p == '"') { p = j_skip_string(p); continue; }
            if (*p == open) depth++;
            else if (*p == close) {
                depth--;
                if (depth == 0) return p + 1;
            }
            p++;
        }
        return p;
    }
    while (*p && *p != ',' && *p != '}' && *p != ']' && !isspace((unsigned char)*p)) p++;
    return p;
}

static int j_key_eq(const char *s, const char *e, const char *key) {
    size_t n = (size_t)(e - s);
    return n == strlen(key) && !strncmp(s, key, n);
}

/* Member value pointer of a JSON object, or NULL. Only top-level members. */
static const char *j_member(const char *obj, const char *key) {
    const char *p = j_ws(obj);
    if (!p || *p != '{') return NULL;
    p++;
    while (*p) {
        p = j_ws(p);
        if (*p == '}') return NULL;
        if (*p != '"') return NULL;
        const char *ks = p + 1;
        const char *ke = j_skip_string(p);
        if (!ke || !*ke) return NULL;
        p = j_ws(ke);
        if (*p != ':') return NULL;
        p = j_ws(p + 1);
        if (j_key_eq(ks, ke - 1, key)) return p;
        p = j_ws(j_skip_value(p));
        if (*p == ',') { p++; continue; }
        return NULL;
    }
    return NULL;
}

static int j_hex4(const char *p, unsigned *v) {
    unsigned x = 0;
    for (int i = 0; i < 4; i++) {
        char c = p[i];
        x <<= 4;
        if (c >= '0' && c <= '9') x |= (unsigned)(c - '0');
        else if (c >= 'a' && c <= 'f') x |= (unsigned)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') x |= (unsigned)(c - 'A' + 10);
        else return 0;
    }
    *v = x;
    return 1;
}

static size_t j_unescape(const char *s, const char *e, char *out, size_t n) {
    size_t w = 0;
    if (!out || n == 0) return 0;
    while (s < e && *s) {
        unsigned char c = (unsigned char)*s++;
        if (c == '\\' && s < e) {
            char esc = *s++;
            if (esc == 'n') c = '\n';
            else if (esc == 'r') c = '\r';
            else if (esc == 't') c = '\t';
            else if (esc == 'b') c = '\b';
            else if (esc == 'f') c = '\f';
            else if (esc == 'u' && s + 4 <= e) {
                unsigned cp = 0;
                if (j_hex4(s, &cp)) {
                    s += 4;
                    if (cp >= 0xD800 && cp <= 0xDBFF && s + 6 <= e && s[0] == '\\' && s[1] == 'u') {
                        unsigned lo = 0;
                        if (j_hex4(s + 2, &lo) && lo >= 0xDC00 && lo <= 0xDFFF) {
                            s += 6;
                            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        }
                    }
                    if (cp < 0x80) c = (unsigned char)cp;
                    else if (cp < 0x800) {
                        if (w + 2 >= n) break;
                        out[w++] = (char)(0xC0 | (cp >> 6));
                        c = (unsigned char)(0x80 | (cp & 0x3F));
                    } else if (cp < 0x10000) {
                        if (w + 3 >= n) break;
                        out[w++] = (char)(0xE0 | (cp >> 12));
                        out[w++] = (char)(0x80 | ((cp >> 6) & 0x3F));
                        c = (unsigned char)(0x80 | (cp & 0x3F));
                    } else {
                        if (w + 4 >= n) break;
                        out[w++] = (char)(0xF0 | (cp >> 18));
                        out[w++] = (char)(0x80 | ((cp >> 12) & 0x3F));
                        out[w++] = (char)(0x80 | ((cp >> 6) & 0x3F));
                        c = (unsigned char)(0x80 | (cp & 0x3F));
                    }
                    continue;
                }
            } else if (esc == '"' || esc == '\\' || esc == '/') c = (unsigned char)esc;
            else { if (w + 2 >= n) break; out[w++] = '\\'; c = (unsigned char)esc; }
        }
        if (w + 1 >= n) break;
        out[w++] = (char)c;
    }
    out[w] = 0;
    return w;
}

static int j_string(const char *obj, const char *key, char *out, size_t n) {
    const char *v = j_member(obj, key);
    if (!v || *v != '"') return 0;
    const char *e = j_skip_string(v);
    if (!e) return 0;
    j_unescape(v + 1, e - 1, out, n);
    return 1;
}

static int j_bool(const char *obj, const char *key, int dflt) {
    const char *v = j_member(obj, key);
    if (!v) return dflt;
    if (!strncmp(v, "true", 4)) return 1;
    if (!strncmp(v, "false", 5)) return 0;
    return dflt;
}

static long long j_ll(const char *obj, const char *key) {
    const char *v = j_member(obj, key);
    if (!v) return -1;
    char *end = NULL;
    long long x = strtoll(v, &end, 10);
    return end == v ? -1 : x;
}

static int suffix_ci(const char *s, const char *suf) {
    size_t a = strlen(s), b = strlen(suf);
    if (a < b) return 0;
    for (size_t i = 0; i < b; i++)
        if (tolower((unsigned char)s[a - b + i]) != tolower((unsigned char)suf[i])) return 0;
    return 1;
}

/* Choose the payload asset and its optional checksum asset. */
static void pick_assets(const char *obj, UiRelease *r) {
    const char *arr = j_member(obj, "assets");
    if (!arr || *arr != '[') return;
    const char *p = j_ws(arr + 1);
    int best = 0;
    while (*p == '{') {
        const char *next = j_skip_value(p);
        char an[160] = "", au[700] = "";
        long long asz = j_ll(p, "size");
        if (j_string(p, "name", an, sizeof(an)) && j_string(p, "browser_download_url", au, sizeof(au))) {
            if (!suffix_ci(an, ".sha256") && !suffix_ci(an, ".sig") && !suffix_ci(an, ".asc") &&
                !suffix_ci(an, ".vpkg")) {
                int score = 1;
                if (strstr(an, "update") || strstr(an, "Update")) score = 3;
                else if (suffix_ci(an, ".squashfs") || suffix_ci(an, ".sqfs")) score = 3;
                else if (suffix_ci(an, ".tar.gz") || suffix_ci(an, ".tgz") || suffix_ci(an, ".tar")) score = 3;
                else if (suffix_ci(an, ".iso")) score = 2;
                r->has_asset = 1;
                if (score > best) {
                    best = score;
                    snprintf(r->asset_name, sizeof(r->asset_name), "%s", an);
                    snprintf(r->asset_url, sizeof(r->asset_url), "%s", au);
                    r->asset_size = asz > 0 ? asz : 0;
                }
            }
        }
        p = j_ws(next);
        if (*p == ',') p = j_ws(p + 1);
        else break;
    }
    /* Collect update packages (.vpkg) carried by the release. */
    r->npkgs = 0;
    const char *vp = j_ws(arr + 1);
    while (*vp == '{' && r->npkgs < UI_UPD_MAX_PKGS) {
        const char *next = j_skip_value(vp);
        char an[160] = "", au[700] = "", ptype[16] = "";
        long long asz = j_ll(vp, "size");
        if (j_string(vp, "name", an, sizeof(an)) && j_string(vp, "browser_download_url", au, sizeof(au)) &&
            ui_pkg_type_from_asset(an, ptype, sizeof(ptype))) {
            UiPkgAsset *pa = &r->pkgs[r->npkgs++];
            memset(pa, 0, sizeof(*pa));
            snprintf(pa->type, sizeof(pa->type), "%s", ptype);
            snprintf(pa->name, sizeof(pa->name), "%s", an);
            snprintf(pa->url, sizeof(pa->url), "%s", au);
            pa->size = asz > 0 ? asz : 0;
        }
        vp = j_ws(next);
        if (*vp == ',') vp = j_ws(vp + 1);
        else break;
    }
    /* Attach "<package>.sha256" to each package when the release has one. */
    for (int i = 0; i < r->npkgs; i++) {
        char want[180];
        snprintf(want, sizeof(want), "%s.sha256", r->pkgs[i].name);
        const char *q = j_ws(arr + 1);
        while (*q == '{') {
            const char *next = j_skip_value(q);
            char an[160] = "", au[700] = "";
            if (j_string(q, "name", an, sizeof(an)) && j_string(q, "browser_download_url", au, sizeof(au)) &&
                !strcmp(an, want)) {
                snprintf(r->pkgs[i].sha_name, sizeof(r->pkgs[i].sha_name), "%s", an);
                snprintf(r->pkgs[i].sha_url, sizeof(r->pkgs[i].sha_url), "%s", au);
                r->pkgs[i].has_sha = 1;
                break;
            }
            q = j_ws(next);
            if (*q == ',') q = j_ws(q + 1);
            else break;
        }
    }
    if (!r->has_asset) return;
    /* Second pass: look for "<asset>.sha256", else any .sha256 asset. */
    char want[180];
    snprintf(want, sizeof(want), "%s.sha256", r->asset_name);
    const char *q = j_ws(arr + 1);
    int found_exact = 0;
    while (*q == '{') {
        const char *next = j_skip_value(q);
        char an[160] = "", au[700] = "";
        if (j_string(q, "name", an, sizeof(an)) && j_string(q, "browser_download_url", au, sizeof(au))) {
            if (suffix_ci(an, ".sha256") && (!strcmp(an, want) || !found_exact)) {
                snprintf(r->sha_name, sizeof(r->sha_name), "%s", an);
                snprintf(r->sha_url, sizeof(r->sha_url), "%s", au);
                r->has_sha = 1;
                found_exact = !strcmp(an, want);
                if (found_exact) break;
            }
        }
        q = j_ws(next);
        if (*q == ',') q = j_ws(q + 1);
        else break;
    }
}

int ui_update_pick_release(const char *json, const char *current, int channel, UiRelease *out) {
    if (out) memset(out, 0, sizeof(*out));
    if (!json || !out) return -1;
    UiVersion cur;
    if (!ui_version_parse(current, &cur)) return -1;
    const char *p = j_ws(json);
    if (*p != '[') return -1;
    p = j_ws(p + 1);
    UiRelease best;
    memset(&best, 0, sizeof(best));
    UiVersion bestv;
    memset(&bestv, 0, sizeof(bestv));
    int found = 0, saw_obj = 0;
    while (*p == '{') {
        const char *next = j_skip_value(p);
        saw_obj = 1;
        if (!j_bool(p, "draft", 0)) {
            char tag[48] = "";
            if (j_string(p, "tag_name", tag, sizeof(tag))) {
                int pre = j_bool(p, "prerelease", 0) || strchr(tag, '-') != NULL;
                UiVersion v;
                if (ui_update_channel_allows(pre, channel) && ui_version_parse(tag, &v)) {
                    if (!found || ui_version_cmp(&v, &bestv) > 0) {
                        UiRelease r;
                        memset(&r, 0, sizeof(r));
                        snprintf(r.tag, sizeof(r.tag), "%s", tag);
                        snprintf(r.name, sizeof(r.name), "%s", tag);
                        j_string(p, "name", r.name, sizeof(r.name));
                        j_string(p, "published_at", r.published, sizeof(r.published));
                        j_string(p, "html_url", r.url, sizeof(r.url));
                        j_string(p, "body", r.notes, sizeof(r.notes));
                        r.prerelease = pre;
                        pick_assets(p, &r);
                        best = r;
                        bestv = v;
                        found = 1;
                    }
                }
            }
        }
        p = j_ws(next);
        if (*p == ',') { p = j_ws(p + 1); continue; }
        break;
    }
    (void)saw_obj;
    if (!found || ui_version_cmp(&bestv, &cur) <= 0) return 0;
    *out = best;
    return 1;
}

void ui_update_notes_excerpt(const char *text, char *out, size_t n) {
    if (!out || n == 0) return;
    out[0] = 0;
    if (!text) return;
    /* Limit to a safe window first; notes in UiRelease are already <= 1023. */
    size_t cap = n - 1;
    int cut = 0;
    size_t w = 0;
    int blank = 0, last_space = 1;
    for (const char *p = text; *p; p++) {
        char c = *p;
        if (c == '\r') continue;
        if (c == '\n') {
            if (blank) continue;
            if (w == 0) continue;
            if (w + 1 >= cap) { cut = 1; break; }
            out[w++] = '\n';
            blank = 1;
            last_space = 1;
            continue;
        }
        if (blank && c == '\n') continue;
        blank = 0;
        if (c == '\t') c = ' ';
        if (c == ' ' && last_space) continue;
        if (w >= cap) { cut = 1; break; }
        out[w++] = c;
        last_space = (c == ' ' || c == '\n');
    }
    while (w > 0 && (out[w - 1] == ' ' || out[w - 1] == '\n')) w--;
    if (cut) {
        if (cap < 4) w = cap;
        else {
            if (w > cap - 3) w = cap - 3;
            while (w > 0 && ((unsigned char)out[w - 1] & 0xC0) == 0x80) w--;
            if (w > 0 && ((unsigned char)out[w - 1] & 0x80)) w--;
            out[w++] = '.';
            out[w++] = '.';
            out[w++] = '.';
        }
    }
    out[w] = 0;
}

/* ---------- SHA-256 ---------- */
typedef struct {
    uint32_t h[8];
    uint64_t bits;
    unsigned char buf[64];
    size_t n;
} Sha256;

static const uint32_t sha_k[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

static uint32_t ror32(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

static void sha_block(Sha256 *s, const unsigned char *p) {
    uint32_t w[64];
    for (int i = 0; i < 16; i++)
        w[i] = ((uint32_t)p[i * 4] << 24) | ((uint32_t)p[i * 4 + 1] << 16) |
               ((uint32_t)p[i * 4 + 2] << 8) | (uint32_t)p[i * 4 + 3];
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = ror32(w[i - 15], 7) ^ ror32(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = ror32(w[i - 2], 17) ^ ror32(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = s->h[0], b = s->h[1], c = s->h[2], d = s->h[3];
    uint32_t e = s->h[4], f = s->h[5], g = s->h[6], h = s->h[7];
    for (int i = 0; i < 64; i++) {
        uint32_t S1 = ror32(e, 6) ^ ror32(e, 11) ^ ror32(e, 25);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t t1 = h + S1 + ch + sha_k[i] + w[i];
        uint32_t S0 = ror32(a, 2) ^ ror32(a, 13) ^ ror32(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = S0 + maj;
        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    s->h[0] += a; s->h[1] += b; s->h[2] += c; s->h[3] += d;
    s->h[4] += e; s->h[5] += f; s->h[6] += g; s->h[7] += h;
}

static void sha_init(Sha256 *s) {
    static const uint32_t iv[8] = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
    };
    memcpy(s->h, iv, sizeof(iv));
    s->bits = 0;
    s->n = 0;
}

static void sha_update(Sha256 *s, const unsigned char *p, size_t len) {
    s->bits += (uint64_t)len * 8;
    while (len) {
        size_t take = 64 - s->n;
        if (take > len) take = len;
        memcpy(s->buf + s->n, p, take);
        s->n += take;
        p += take;
        len -= take;
        if (s->n == 64) { sha_block(s, s->buf); s->n = 0; }
    }
}

static void sha_final(Sha256 *s, unsigned char out[32]) {
    unsigned char pad[72];
    size_t padn = 0;
    pad[padn++] = 0x80;
    while ((s->n + padn) % 64 != 56) pad[padn++] = 0;
    for (int i = 7; i >= 0; i--) pad[padn++] = (unsigned char)(s->bits >> (i * 8));
    sha_update(s, pad, padn);
    for (int i = 0; i < 8; i++) {
        out[i * 4] = (unsigned char)(s->h[i] >> 24);
        out[i * 4 + 1] = (unsigned char)(s->h[i] >> 16);
        out[i * 4 + 2] = (unsigned char)(s->h[i] >> 8);
        out[i * 4 + 3] = (unsigned char)s->h[i];
    }
}

int ui_sha256_buffer(const void *data, size_t len, char out[65]) {
    if (out) out[0] = 0;
    if (!out || (!data && len)) return -1;
    Sha256 s;
    sha_init(&s);
    if (len) sha_update(&s, (const unsigned char *)data, len);
    unsigned char dig[32];
    sha_final(&s, dig);
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 32; i++) {
        out[i * 2] = hex[dig[i] >> 4];
        out[i * 2 + 1] = hex[dig[i] & 15];
    }
    out[64] = 0;
    return 0;
}

static int upd_local_cmp(const void *a, const void *b) {
    return strcmp((const char *)a, (const char *)b);
}

int ui_update_local_scan(const char *dir, char out[][UI_UPDATE_LOCAL_PATH], int max,
                         int *total, char *err, size_t errn) {
    if (err && errn) err[0] = 0;
    if (total) *total = 0;
    if (!dir || !dir[0]) {
        if (err && errn) snprintf(err, errn, "Bitte einen Ordner angeben.");
        return -1;
    }
    char base[700];
    size_t bl = strlen(dir);
    if (bl >= sizeof(base)) {
        if (err && errn) snprintf(err, errn, "Der Ordnerpfad ist zu lang.");
        return -1;
    }
    memcpy(base, dir, bl + 1);
    while (bl > 1 && base[bl - 1] == '/') base[--bl] = 0;
    DIR *d = opendir(base);
    if (!d) {
        if (err && errn)
            snprintf(err, errn, "Ordner nicht lesbar: %s", errno == ENOENT ? "nicht gefunden" : "Keine Berechtigung");
        return -1;
    }
    char found[UI_UPDATE_LOCAL_MAX][UI_UPDATE_LOCAL_PATH];
    int n = 0, all = 0;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        size_t nl = strlen(de->d_name);
        if (nl < 6 || strcmp(de->d_name + nl - 5, ".vpkg") != 0) continue;
        char full[UI_UPDATE_LOCAL_PATH];
        if (snprintf(full, sizeof(full), "%s/%s", base, de->d_name) >= (int)sizeof(full)) continue;
        struct stat st;
        if (stat(full, &st) != 0 || !S_ISREG(st.st_mode)) continue;
        all++;
        if (n < max) {
            memcpy(found[n], full, sizeof(found[n]));
            n++;
        }
    }
    closedir(d);
    if (n > 1) qsort(found, (size_t)n, sizeof(found[0]), upd_local_cmp);
    for (int i = 0; i < n; i++) {
        if (out && i < max) memcpy(out[i], found[i], sizeof(found[i]));
    }
    if (total) *total = all;
    return 0;
}

int ui_sha256_file(const char *path, char out[65]) {
    if (out) out[0] = 0;
    if (!path || !out) return -1;
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    Sha256 s;
    sha_init(&s);
    unsigned char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) sha_update(&s, buf, n);
    int bad = ferror(f);
    fclose(f);
    if (bad) return -1;
    unsigned char dig[32];
    sha_final(&s, dig);
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 32; i++) {
        out[i * 2] = hex[dig[i] >> 4];
        out[i * 2 + 1] = hex[dig[i] & 15];
    }
    out[64] = 0;
    return 0;
}

int ui_update_parse_sha(const char *text, char out[65]) {
    if (out) out[0] = 0;
    if (!text || !out) return 0;
    for (const char *p = text; *p; p++) {
        if (!is_hex(*p)) continue;
        size_t n = 0;
        while (is_hex(p[n])) n++;
        if (n == 64) {
            for (size_t i = 0; i < 64; i++) out[i] = (char)tolower((unsigned char)p[i]);
            out[64] = 0;
            return 1;
        }
        p += n - 1;
    }
    return 0;
}
