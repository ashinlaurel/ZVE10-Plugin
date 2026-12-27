#define _GNU_SOURCE
#include "zvp_runtime.h"
#include "zvp_share_web.h"
#include "zvp_share_ra.h"
#if ZVP_FEAT_LUT
#include "zvp_look_remote.h"
#include "zvp_share_cube.h"
#include "zvp_share_looks.h"
#endif
#include <arpa/inet.h>
#include <ctype.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

__asm__(".symver dlsym, dlsym@GLIBC_2.4");

#define ZVP_HTTP_WORKERS       4
#define ZVP_HTTP_CHUNK_SZ      (256u * 1024u)
#define ZVP_HTTP_CHUNK_FB_SZ   (128u * 1024u)
#define ZVP_HTTP_LARGE_CHK_SZ  (512u * 1024u)
#define ZVP_HTTP_RA_MIN_SZ     (512u * 1024u)
#define ZVP_HTTP_HDR_READ      (64u * 1024u)
#define ZVP_HTTP_STACK_SZ      (192u * 1024u)
#define ZVP_HTTP_SNDBUF_SZ     (1024 * 1024)
#define ZVP_HTTP_KA_MAX_REQS   64
#define ZVP_HTTP_KA_IDLE_MS   10000
#define ZVP_THUMB_GRID_MAX    (192u * 1024u)
#define ZVP_THUMB_PREV_MAX    (2u * 1024u * 1024u)

typedef int (*fn_pt_create_t)(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *);
typedef int (*fn_pt_join_t)(pthread_t, void **);
typedef int (*fn_pt_detach_t)(pthread_t);
typedef int (*fn_pt_attr_init_t)(pthread_attr_t *);
typedef int (*fn_pt_attr_setstack_t)(pthread_attr_t *, size_t);
typedef int (*fn_pt_attr_destroy_t)(pthread_attr_t *);
typedef int (*fn_setsockopt_t)(int, int, int, const void *, socklen_t);
typedef int (*fn_fcntl_t)(int, int, ...);

static pthread_mutex_t s_http_ctl_lock   = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t s_thumb_fsys_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t s_media_lock      = PTHREAD_MUTEX_INITIALIZER;
static uint64_t        s_last_http_scan_ms = 0u;
static fn_setsockopt_t s_fn_sso = NULL;
static fn_fcntl_t s_fn_fc = NULL;
static zvp_share_ra_pt_ops_t s_ra_pt;

static int s_listen_fd = -1;
static volatile bool s_http_stop = false;
static int s_worker_started = 0;
static pthread_t s_worker_tids[ZVP_HTTP_WORKERS];
static zvp_share_ctx_t *s_http_ctx = NULL;

static int wait_fd(int fd, short events, int timeout_ms)
{
    struct pollfd pfd;
    pfd.fd = fd;
    pfd.events = events;
    pfd.revents = 0;
    return poll(&pfd, 1u, timeout_ms);
}

/* idle_max: how many 250 ms waits in a row without the client taking a byte. */
static int send_wait(int fd, const void *buf, size_t len, int idle_max)
{
    const uint8_t *p = (const uint8_t *)buf;
    size_t sent = 0u;
    int idle_waits = 0;
    while (sent < len && !s_http_stop) {
        ssize_t n = send(fd, p + sent, len - sent, MSG_NOSIGNAL);
        if (n > 0) {
            sent += (size_t)n;
            idle_waits = 0;
            continue;
        }
        if (n < 0 && errno == EINTR) continue;
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            int pr = wait_fd(fd, POLLOUT, 250);
            if (pr < 0 && errno != EINTR) return -1;
            if (pr == 0 && ++idle_waits > idle_max) {
                errno = ETIMEDOUT;
                return -1;
            }
            continue;
        }
        return -1;
    }
    return (sent == len) ? 0 : -1;
}

static int send_all(int fd, const void *buf, size_t len)
{
    return send_wait(fd, buf, len, 24); /* ~6s */
}

/* A phone stops reading a download for a while: a question on its screen, a full write
 * cache, the screen going off. A connection that is really gone fails by itself. */
static int send_download(int fd, const void *buf, size_t len)
{
    return send_wait(fd, buf, len, 360); /* 90s */
}

/* Looked up at run time: newer toolchains link ioctl to a name the camera does not have. */
static int (*s_fn_ioctl)(int, unsigned long, ...);

/* Bytes the other side has not confirmed yet, or -1. */
static int unconfirmed(int fd)
{
    int q = -1;
#if defined(__linux__)
    if (!s_fn_ioctl || s_fn_ioctl(fd, 0x5411ul /* SIOCOUTQ */, &q) != 0) return -1;
#elif defined(SO_NWRITE)
    socklen_t l = sizeof(q);
    if (getsockopt(fd, SOL_SOCKET, SO_NWRITE, &q, &l) != 0) return -1;
#else
    (void)fd;
#endif
    return q;
}

/* The end of a download: up to 1 MB is still in the socket. Stay until the phone has it
 * all. Returns what it never confirmed (0 = everything arrived). */
static int wait_confirmed(int fd)
{
    (void)shutdown(fd, SHUT_WR);
    int left = unconfirmed(fd), before = left;
    for (int idle = 0; left > 0 && idle < 1500 && !s_http_stop; ++idle) { /* 30s without a change */
        char junk[256];
        const ssize_t n = recv(fd, junk, sizeof(junk), MSG_DONTWAIT);
        if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) break;
        usleep(20000);
        left = unconfirmed(fd);
        if (left != before) idle = 0;
        before = left;
    }
    return left;
}

static bool send_simple_resp(int fd, int code, const char *status,
                             const char *ctype, const void *body, size_t body_len,
                             const char *extra_hdr, bool keep_alive, bool head_only)
{
    char hdr[640];
    int hn = snprintf(
        hdr, sizeof(hdr),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "X-Content-Type-Options: nosniff\r\n"
        "%s"
        "%s\r\n\r\n",
        code, status, ctype, body_len,
        extra_hdr ? extra_hdr : "",
        keep_alive ? "Connection: keep-alive\r\nKeep-Alive: timeout=10, max=64"
                   : "Connection: close");
    if (hn <= 0 || (size_t)hn >= sizeof(hdr)) return false;
    if (send_all(fd, hdr, (size_t)hn) != 0) return false;
    if (!head_only && body && body_len > 0u) {
        if (send_all(fd, body, body_len) != 0) return false;
    }
    return true;
}

static bool extract_query_param(const char *query, const char *key, char *out, size_t cap);

static bool is_safe_fs_path(const char *path)
{
    if (!path) return false;
    size_t len = strlen(path);
    if (len < 3u || len >= 120u) return false;
    if (path[0] < 'A' || path[0] > 'Z' || path[1] != ':' || path[2] != '/') return false;
    if (strstr(path, "..") != NULL) return false;
    for (size_t i = 3u; i < len; ++i) {
        unsigned char c = (unsigned char)path[i];
        if (c < 0x20u || c == '\\' || c == ':') return false;
    }
    return true;
}

static size_t json_append_escaped(char *dst, size_t cap, size_t pos, const char *s)
{
    if (!dst || pos + 1u >= cap) return pos;
    if (!s) return pos;
    while (*s && pos + 2u < cap) {
        unsigned char c = (unsigned char)*s++;
        if (c == '"' || c == '\\') {
            if (pos + 3u >= cap) break;
            dst[pos++] = '\\';
            dst[pos++] = (char)c;
        } else if (c < 0x20u) {
            if (pos + 7u >= cap) break;
            pos += (size_t)snprintf(dst + pos, cap - pos, "\\u%04x", (unsigned)c);
        } else {
            dst[pos++] = (char)c;
        }
    }
    dst[pos] = '\0';
    return pos;
}

static bool handle_fs_req(int fd, zvp_share_ctx_t *ctx, const char *query,
                          uint8_t *io_buf, size_t io_cap,
                          bool keep_alive, bool head_only)
{
    static const char k_no_store[] =
        "Cache-Control: no-store, no-cache, must-revalidate, max-age=0\r\nPragma: no-cache\r\n";
    if (!ctx || !ctx->ops.list_dir) {
        static const char k_err[] = "{\"ok\":false,\"err\":\"no list_dir\"}";
        return send_simple_resp(fd, 503, "Service Unavailable", "application/json",
                                k_err, sizeof(k_err) - 1u,
                                k_no_store, keep_alive, head_only);
    }

    char path[128] = { 0 };
    (void)extract_query_param(query, "path", path, sizeof(path));

    /* 获取已挂载盘符列表 */
    zvp_share_fs_entry_t drives[8];
    uint32_t drv_cnt = 0u;
    (void)ctx->ops.list_dir("/", drives, 8u, &drv_cnt);

    /* 未传路径时默认进入第一个可用盘符（优先 A:/） */
    if (!path[0] || strcmp(path, "/") == 0) {
        if (drv_cnt > 0u) {
            snprintf(path, sizeof(path), "%s", drives[0].path);
        } else {
            snprintf(path, sizeof(path), "A:/");
        }
    }
    if (!is_safe_fs_path(path)) {
        static const char k_err[] = "{\"ok\":false,\"err\":\"bad path\"}";
        return send_simple_resp(fd, 400, "Bad Request", "application/json",
                                k_err, sizeof(k_err) - 1u,
                                k_no_store, keep_alive, head_only);
    }

    /* 计算上级目录路径（盘符根目录上级为空） */
    char parent[128] = { 0 };
    size_t plen = strlen(path);
    while (plen > 3u && path[plen - 1u] == '/') {
        path[--plen] = '\0';
    }
    if (plen > 3u) {
        snprintf(parent, sizeof(parent), "%s", path);
        char *sl = strrchr(parent, '/');
        if (sl) {
            if ((size_t)(sl - parent) <= 2u) {
                sl[1] = '\0'; /* 保留 "A:/" */
            } else {
                *sl = '\0';
            }
        }
    }

    const uint32_t max_entries = 2048u;
    zvp_share_fs_entry_t *entries = (zvp_share_fs_entry_t *)calloc(max_entries, sizeof(*entries));
    if (!entries) {
        static const char k_err[] = "{\"ok\":false,\"err\":\"oom\"}";
        return send_simple_resp(fd, 500, "Internal Error", "application/json",
                                k_err, sizeof(k_err) - 1u,
                                k_no_store, keep_alive, head_only);
    }
    uint32_t cnt = 0u;
    int rc = ctx->ops.list_dir(path, entries, max_entries, &cnt);
    char *out = (char *)io_buf;
    size_t pos = 0u;
    if (rc != 0) {
        free(entries);
        pos += (size_t)snprintf(out, io_cap, "{\"ok\":false,\"err\":\"list failed (%d)\",\"path\":\"", rc);
        pos = json_append_escaped(out, io_cap, pos, path);
        pos += (size_t)snprintf(out + pos, io_cap - pos, "\"}");
        return send_simple_resp(fd, 404, "Not Found", "application/json; charset=utf-8",
                                out, pos, k_no_store, keep_alive, head_only);
    }

    pos += (size_t)snprintf(out, io_cap, "{\"ok\":true,\"path\":\"");
    pos = json_append_escaped(out, io_cap, pos, path);
    pos += (size_t)snprintf(out + pos, io_cap - pos, "\",\"parent\":\"");
    pos = json_append_escaped(out, io_cap, pos, parent);
    pos += (size_t)snprintf(out + pos, io_cap - pos, "\",\"drives\":[");
    for (uint32_t i = 0u; i < drv_cnt && pos + 32u < io_cap; ++i) {
        if (i > 0u) out[pos++] = ',';
        out[pos++] = '"';
        pos = json_append_escaped(out, io_cap, pos, drives[i].path);
        out[pos++] = '"';
    }
    pos += (size_t)snprintf(out + pos, io_cap - pos, "],\"items\":[");
    for (uint32_t i = 0u; i < cnt && pos + 256u < io_cap; ++i) {
        const zvp_share_fs_entry_t *it = &entries[i];
        const char *kstr = it->is_dir ? "dir"
                         : (it->kind == ZVP_MEDIA_JPG ? "jpg"
                         : (it->kind == ZVP_MEDIA_ARW ? "arw"
                         : (it->kind == ZVP_MEDIA_MP4 ? "mp4" : "file")));
        if (i > 0u) out[pos++] = ',';
        pos += (size_t)snprintf(out + pos, io_cap - pos, "{\"name\":\"");
        pos = json_append_escaped(out, io_cap, pos, it->name);
        pos += (size_t)snprintf(out + pos, io_cap - pos, "\",\"path\":\"");
        pos = json_append_escaped(out, io_cap, pos, it->path);
        pos += (size_t)snprintf(out + pos, io_cap - pos,
                                "\",\"is_dir\":%u,\"size\":%llu,\"kind\":\"%s\"}",
                                (unsigned)it->is_dir, (unsigned long long)it->size_bytes, kstr);
    }
    pos += (size_t)snprintf(out + pos, io_cap - pos, "]}");
    free(entries);
    return send_simple_resp(fd, 200, "OK", "application/json; charset=utf-8",
                            out, pos, k_no_store, keep_alive, head_only);
}

static void sanitize_filename(const char *in_name, char *out, size_t cap)
{
    if (!out || cap == 0u) return;
    size_t j = 0u;
    if (in_name) {
        for (size_t i = 0u; in_name[i] && j + 1u < cap; ++i) {
            unsigned char c = (unsigned char)in_name[i];
            if (c < 0x20u || c == '"' || c == '\\' || c == ';') continue;
            out[j++] = (char)c;
        }
    }
    if (j == 0u && cap > 8u) {
        memcpy(out, "file.bin", 9u);
    } else {
        out[j] = '\0';
    }
}

static bool extract_query_param(const char *query, const char *key, char *out, size_t cap)
{
    if (!query || !key || !out || cap == 0u) return false;
    size_t klen = strlen(key);
    const char *p = query;
    while (*p) {
        if (strncmp(p, key, klen) == 0 && p[klen] == '=') {
            const char *v = p + klen + 1u;
            const char *amp = strchr(v, '&');
            size_t vlen = amp ? (size_t)(amp - v) : strlen(v);
            (void)zvp_share_url_decode(v, vlen, out, cap);
            return true;
        }
        const char *nxt = strchr(p, '&');
        if (!nxt) break;
        p = nxt + 1u;
    }
    return false;
}

static const char *find_header_ci(const char *hdrs, const char *name)
{
    size_t nlen = strlen(name);
    const char *p = hdrs;
    while (p && *p) {
        const char *eol = strstr(p, "\r\n");
        size_t line_len = eol ? (size_t)(eol - p) : strlen(p);
        if (line_len > nlen + 1u && p[nlen] == ':') {
            bool match = true;
            for (size_t i = 0u; i < nlen; ++i) {
                if (tolower((unsigned char)p[i]) != tolower((unsigned char)name[i])) {
                    match = false;
                    break;
                }
            }
            if (match) {
                const char *val = p + nlen + 1u;
                while (*val == ' ' || *val == '\t') val++;
                return val;
            }
        }
        if (!eol) break;
        p = eol + 2;
    }
    return NULL;
}

static bool header_value_contains_ci(const char *hdrs, const char *name, const char *needle)
{
    const char *v = find_header_ci(hdrs, name);
    if (!v || !needle || !needle[0]) return false;
    const char *eol = strstr(v, "\r\n");
    size_t vlen = eol ? (size_t)(eol - v) : strlen(v);
    size_t nlen = strlen(needle);
    if (nlen > vlen) return false;
    for (size_t i = 0u; i + nlen <= vlen; ++i) {
        bool ok = true;
        for (size_t j = 0u; j < nlen; ++j) {
            if (tolower((unsigned char)v[i + j]) != tolower((unsigned char)needle[j])) {
                ok = false;
                break;
            }
        }
        if (ok) return true;
    }
    return false;
}

static bool etag_matches_header(const char *req_hdrs, const char *etag)
{
    if (!req_hdrs || !etag || !etag[0]) return false;
    const char *inm = find_header_ci(req_hdrs, "If-None-Match");
    if (!inm) return false;
    const char *eol = strstr(inm, "\r\n");
    size_t len = eol ? (size_t)(eol - inm) : strlen(inm);
    if (len == 1u && inm[0] == '*') return true;
    size_t elen = strlen(etag);
    for (size_t i = 0u; i + elen <= len; ++i) {
        if (memcmp(inm + i, etag, elen) == 0) return true;
    }
    return false;
}

static uint64_t lookup_cached_size(const zvp_share_ctx_t *ctx, const char *path)
{
    if (!ctx || !path) return 0u;
    uint64_t found = 0u;
    pthread_mutex_lock(&s_media_lock);
    if (ctx->media_items) {
        uint32_t cnt = (ctx->media_count <= ctx->media_capacity) ? ctx->media_count : ctx->media_capacity;
        for (uint32_t i = 0u; i < cnt; ++i) {
            if (strcmp(ctx->media_items[i].path, path) == 0) {
                found = ctx->media_items[i].size_bytes;
                break;
            }
        }
    }
    pthread_mutex_unlock(&s_media_lock);
    return found;
}

static const char *mime_for_kind(zvp_share_media_kind_t k)
{
    switch (k) {
        case ZVP_MEDIA_JPG: return "image/jpeg";
        case ZVP_MEDIA_MP4: return "video/mp4";
        case ZVP_MEDIA_ARW: return "application/octet-stream";
        default:            return "application/octet-stream";
    }
}

static bool handle_thumb_req(int fd, zvp_share_ctx_t *ctx, const char *query,
                             const char *req_hdrs, uint8_t *io_buf, size_t io_cap,
                             bool keep_alive, bool head_only)
{
    (void)req_hdrs;
    char path[128] = { 0 };
    char prev_s[8] = { 0 };
    if (!extract_query_param(query, "path", path, sizeof(path)) || !is_safe_fs_path(path)) {
        return send_simple_resp(fd, 400, "Bad Request", "text/plain", "bad path", 8u,
                                NULL, keep_alive, head_only);
    }
    (void)extract_query_param(query, "preview", prev_s, sizeof(prev_s));
    bool want_preview = (prev_s[0] == '1');
    uint32_t max_thumb_sz = want_preview ? ZVP_THUMB_PREV_MAX : ZVP_THUMB_GRID_MAX;

    /* 缩略图直接按实时文件输出并禁用强缓存/304，彻底避免手机浏览器删拍重名后显示旧图 */
    uint64_t cur_sz = 0u;
    bool file_exists = (ctx->ops.stat_path && ctx->ops.stat_path(path, &cur_sz, NULL) == 0 && cur_sz > 0u);
    if (ctx->ops.stat_path && !file_exists) {
        return send_simple_resp(fd, 404, "Not Found", "text/plain", "missing", 7u,
                                "Cache-Control: no-store, no-cache, must-revalidate, max-age=0\r\nPragma: no-cache\r\n",
                                keep_alive, head_only);
    }
    static const char k_no_store[] =
        "Cache-Control: no-store, no-cache, must-revalidate, max-age=0\r\nPragma: no-cache\r\n";

    zvp_share_media_kind_t kind = zvp_share_classify_media(path);
    if (kind == ZVP_MEDIA_MP4 &&
        ctx->ops.open_ro && ctx->ops.read_ro && ctx->ops.close_ro && ctx->ops.stat_path) {
        /* 索尼 XAVC S 伴生封面路径:
         *   <drv>:/PRIVATE/M4ROOT/CLIP/C0052.MP4    -> <drv>:/PRIVATE/M4ROOT/THMBNL/C0052T01.JPG
         *   <drv>:/PRIVATE/M4ROOT/SUB/C0052S01.MP4  -> <drv>:/PRIVATE/M4ROOT/THMBNL/C0052T01.JPG */
        char clip_prefix[32], sub_prefix[32];
        snprintf(clip_prefix, sizeof(clip_prefix), "%c:/PRIVATE/M4ROOT/CLIP/", path[0]);
        snprintf(sub_prefix, sizeof(sub_prefix), "%c:/PRIVATE/M4ROOT/SUB/", path[0]);
        const char *fname = NULL;
        bool is_sub_proxy = false;
        if (strncasecmp(path, clip_prefix, strlen(clip_prefix)) == 0) {
            fname = path + strlen(clip_prefix);
        } else if (strncasecmp(path, sub_prefix, strlen(sub_prefix)) == 0) {
            fname = path + strlen(sub_prefix);
            is_sub_proxy = true;
        }
        if (fname) {
            const char *dot = strrchr(fname, '.');
            size_t base_len = dot ? (size_t)(dot - fname) : strlen(fname);
            if (is_sub_proxy && base_len > 3u &&
                strncasecmp(fname + base_len - 3u, "S01", 3u) == 0) {
                base_len -= 3u;
            }
            if (base_len > 0u && base_len < 40u) {
                char base[48];
                memcpy(base, fname, base_len);
                base[base_len] = '\0';
                char thm_path[128] = { 0 };
                uint64_t thm_sz = 0u;
                static const char *const k_thm_exts[] = { "T01.JPG", "T01.jpg" };
                for (size_t i = 0u; i < 2u; ++i) {
                    char cand[128];
                    int cn = snprintf(cand, sizeof(cand), "%c:/PRIVATE/M4ROOT/THMBNL/%s%s",
                                      path[0], base, k_thm_exts[i]);
                    if (cn > 0 && (size_t)cn < sizeof(cand)) {
                        uint64_t sz = 0u;
                        if (ctx->ops.stat_path(cand, &sz, NULL) == 0 && sz > 0u && sz <= (1024u * 1024u)) {
                            snprintf(thm_path, sizeof(thm_path), "%s", cand);
                            thm_sz = sz;
                            break;
                        }
                    }
                }
                if (thm_path[0] && thm_sz > 0u) {
                    pthread_mutex_lock(&s_thumb_fsys_lock);
                    int fh = -1;
                    if (ctx->ops.open_ro(thm_path, &fh) == 0 && fh >= 0) {
                        char hdr[384];
                        int hn = snprintf(
                            hdr, sizeof(hdr),
                            "HTTP/1.1 200 OK\r\n"
                            "Content-Type: image/jpeg\r\n"
                            "Content-Length: %llu\r\n"
                            "X-Content-Type-Options: nosniff\r\n"
                            "%s"
                            "%s\r\n\r\n",
                            (unsigned long long)thm_sz,
                            k_no_store,
                            keep_alive ? "Connection: keep-alive\r\nKeep-Alive: timeout=10, max=64"
                                       : "Connection: close");
                        bool ok = (hn > 0 && (size_t)hn < sizeof(hdr) &&
                                   send_all(fd, hdr, (size_t)hn) == 0);
                        if (ok && !head_only) {
                            uint64_t rem = thm_sz;
                            while (rem > 0u && !s_http_stop) {
                                uint32_t chunk = (rem > io_cap) ? (uint32_t)io_cap : (uint32_t)rem;
                                int r = ctx->ops.read_ro(fh, io_buf, chunk);
                                if (r <= 0) { ok = false; break; }
                                if (send_all(fd, io_buf, (size_t)r) != 0) { ok = false; break; }
                                rem -= (uint64_t)r;
                            }
                        }
                        (void)ctx->ops.close_ro(fh);
                        pthread_mutex_unlock(&s_thumb_fsys_lock);
                        return ok && keep_alive;
                    }
                    pthread_mutex_unlock(&s_thumb_fsys_lock);
                }
            }
        }
    }
    if ((kind == ZVP_MEDIA_JPG || kind == ZVP_MEDIA_ARW) &&
        ctx->ops.open_ro && ctx->ops.read_ro && ctx->ops.seek_ro && ctx->ops.close_ro) {
        /* 串行化单次缩略图 Fsys 读取周期，避免多 Worker 并发持有跨核 Fsys 句柄 */
        pthread_mutex_lock(&s_thumb_fsys_lock);
        int fh = -1;
        if (ctx->ops.open_ro(path, &fh) == 0 && fh >= 0) {
            /* Sony lists the 1920x1080 JPEG preview ~100 KB in, past the grid's 64 KB read. */
            size_t hdr_want = (want_preview || io_cap < ZVP_HTTP_HDR_READ) ? io_cap : ZVP_HTTP_HDR_READ;
            size_t got = 0u;
            while (got < hdr_want) {
                int r = ctx->ops.read_ro(fh, io_buf + got, (uint32_t)(hdr_want - got));
                if (r <= 0) break;
                got += (size_t)r;
            }
            uint32_t off = 0u, len = 0u;
            bool has_thumb = want_preview &&
                             zvp_share_extract_preview_range(io_buf, got, kind, cur_sz,
                                                             max_thumb_sz, &off, &len);
            if (!has_thumb) {
                has_thumb = zvp_share_extract_thumb_range(io_buf, got, kind, &off, &len);
            }
            if (has_thumb && (size_t)off + (size_t)len <= got) {
                (void)ctx->ops.close_ro(fh);
                pthread_mutex_unlock(&s_thumb_fsys_lock);
                return send_simple_resp(fd, 200, "OK", "image/jpeg",
                                        io_buf + off, len, k_no_store, keep_alive, head_only);
            }
            if (has_thumb && len > 0u && len <= max_thumb_sz) {
                int64_t new_pos = 0;
                if (ctx->ops.seek_ro(fh, (int64_t)off, SEEK_SET, &new_pos) == 0) {
                    /* 复用 Worker io_buf 直接流式输出，彻底消除高频 malloc/free 堆碎片 */
                    char hdr[384];
                    int hn = snprintf(
                        hdr, sizeof(hdr),
                        "HTTP/1.1 200 OK\r\n"
                        "Content-Type: image/jpeg\r\n"
                        "Content-Length: %u\r\n"
                        "X-Content-Type-Options: nosniff\r\n"
                        "%s"
                        "%s\r\n\r\n",
                        (unsigned)len,
                        k_no_store,
                        keep_alive ? "Connection: keep-alive\r\nKeep-Alive: timeout=10, max=64"
                                   : "Connection: close");
                    bool ok = (hn > 0 && (size_t)hn < sizeof(hdr) &&
                               send_all(fd, hdr, (size_t)hn) == 0);
                    if (ok && !head_only) {
                        uint32_t rem = len;
                        while (rem > 0u && !s_http_stop) {
                            uint32_t chunk = (rem > io_cap) ? (uint32_t)io_cap : rem;
                            int r = ctx->ops.read_ro(fh, io_buf, chunk);
                            if (r <= 0) { ok = false; break; }
                            if (send_all(fd, io_buf, (size_t)r) != 0) { ok = false; break; }
                            rem -= (uint32_t)r;
                        }
                    }
                    (void)ctx->ops.close_ro(fh);
                    pthread_mutex_unlock(&s_thumb_fsys_lock);
                    return ok && keep_alive;
                }
            }
            (void)ctx->ops.close_ro(fh);
        }
        pthread_mutex_unlock(&s_thumb_fsys_lock);
    }

    const char *lbl = (kind == ZVP_MEDIA_MP4) ? "MP4" : ((kind == ZVP_MEDIA_ARW) ? "ARW" : "IMG");
    char svg[256];
    int sn = snprintf(
        svg, sizeof(svg),
        "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 180 120'>"
        "<rect width='180' height='120' fill='#1c2029'/>"
        "<text x='90' y='66' fill='#ff6b2c' font-family='sans-serif' font-size='22' "
        "font-weight='bold' text-anchor='middle'>%s</text></svg>", lbl);
    if (sn > 0) {
        return send_simple_resp(fd, 200, "OK", "image/svg+xml", svg, (size_t)sn,
                                "Cache-Control: no-store, no-cache, must-revalidate, max-age=0\r\nPragma: no-cache\r\n", keep_alive, head_only);
    }
    return false;
}

static bool handle_file_req(int fd, zvp_share_ctx_t *ctx, const char *query,
                            const char *req_hdrs, uint8_t *io_buf, size_t io_cap,
                            bool keep_alive, bool head_only)
{
    char path[128] = { 0 };
    char dl[8] = { 0 };
    if (!extract_query_param(query, "path", path, sizeof(path)) || !is_safe_fs_path(path)) {
        return send_simple_resp(fd, 400, "Bad Request", "text/plain", "bad path", 8u,
                                NULL, keep_alive, head_only);
    }
    (void)extract_query_param(query, "dl", dl, sizeof(dl));

    if (!ctx->ops.open_ro || !ctx->ops.read_ro || !ctx->ops.seek_ro ||
        !ctx->ops.close_ro || !ctx->ops.stat_path) {
        return send_simple_resp(fd, 503, "Service Unavailable", "text/plain", "no fsys", 7u,
                                NULL, keep_alive, head_only);
    }

    /* 优先命中已扫描缓存避免重复跨核 Fsys_Stat */
    uint64_t total_sz = lookup_cached_size(ctx, path);
    if (total_sz == 0u) {
        if (ctx->ops.stat_path(path, &total_sz, NULL) != 0 || total_sz == 0u) {
            return send_simple_resp(fd, 404, "Not Found", "text/plain", "not found", 9u,
                                    NULL, keep_alive, head_only);
        }
    }

    char etag[40] = { 0 };
    (void)zvp_share_build_etag(path, total_sz, etag, sizeof(etag));
    if (etag_matches_header(req_hdrs, etag)) {
        char extra[160];
        snprintf(extra, sizeof(extra), "ETag: %s\r\nAccept-Ranges: bytes\r\n", etag);
        return send_simple_resp(fd, 304, "Not Modified", mime_for_kind(zvp_share_classify_media(path)),
                                NULL, 0u, extra, keep_alive, true);
    }

    uint64_t r_start = 0u, r_end = total_sz - 1u;
    bool is_partial = false;
    const char *rng = find_header_ci(req_hdrs, "Range");
    if (rng) {
        char rng_line[128];
        const char *eol = strstr(rng, "\r\n");
        size_t rl = eol ? (size_t)(eol - rng) : strlen(rng);
        if (rl >= sizeof(rng_line)) rl = sizeof(rng_line) - 1u;
        memcpy(rng_line, rng, rl);
        rng_line[rl] = '\0';
        is_partial = zvp_share_parse_range(rng_line, total_sz, &r_start, &r_end);
        if (!is_partial) {
            char extra[96];
            snprintf(extra, sizeof(extra), "Content-Range: bytes */%llu\r\n",
                     (unsigned long long)total_sz);
            return send_simple_resp(fd, 416, "Range Not Satisfiable", "text/plain",
                                    "bad range", 9u, extra, keep_alive, head_only);
        }
    }

    int fh = -1;
    if (!head_only) {
        if (ctx->ops.open_ro(path, &fh) != 0 || fh < 0) {
            return send_simple_resp(fd, 404, "Not Found", "text/plain", "open failed", 11u,
                                    NULL, keep_alive, false);
        }
        if (r_start > 0u) {
            int64_t pos = 0;
            if (ctx->ops.seek_ro(fh, (int64_t)r_start, SEEK_SET, &pos) != 0) {
                (void)ctx->ops.close_ro(fh);
                return send_simple_resp(fd, 500, "Internal Error", "text/plain", "seek failed", 11u,
                                        NULL, keep_alive, false);
            }
        }
    }

    const char *slash = strrchr(path, '/');
    char fname[64];
    sanitize_filename(slash ? (slash + 1) : "file.bin", fname, sizeof(fname));
    zvp_share_media_kind_t kind = zvp_share_classify_media(fname);
    uint64_t content_len = r_end - r_start + 1u;

    /* 大文件传输关闭 keep-alive 更利于及时回收 FD 与释放发送缓冲 */
    bool use_ka = keep_alive && (content_len <= (512u * 1024u));
    char hdr[640];
    int hn = 0;
    if (is_partial) {
        hn = snprintf(
            hdr, sizeof(hdr),
            "HTTP/1.1 206 Partial Content\r\n"
            "Content-Type: %s\r\n"
            "Content-Length: %llu\r\n"
            "Content-Range: bytes %llu-%llu/%llu\r\n"
            "Accept-Ranges: bytes\r\n"
            "ETag: %s\r\n"
            "X-Content-Type-Options: nosniff\r\n"
            "%s%s%s"
            "%s\r\n\r\n",
            mime_for_kind(kind), (unsigned long long)content_len,
            (unsigned long long)r_start, (unsigned long long)r_end, (unsigned long long)total_sz,
            etag,
            dl[0] ? "Content-Disposition: attachment; filename=\"" : "",
            dl[0] ? fname : "",
            dl[0] ? "\"\r\n" : "",
            use_ka ? "Connection: keep-alive\r\nKeep-Alive: timeout=10, max=64"
                   : "Connection: close");
    } else {
        hn = snprintf(
            hdr, sizeof(hdr),
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: %s\r\n"
            "Content-Length: %llu\r\n"
            "Accept-Ranges: bytes\r\n"
            "ETag: %s\r\n"
            "X-Content-Type-Options: nosniff\r\n"
            "%s%s%s"
            "%s\r\n\r\n",
            mime_for_kind(kind), (unsigned long long)content_len,
            etag,
            dl[0] ? "Content-Disposition: attachment; filename=\"" : "",
            dl[0] ? fname : "",
            dl[0] ? "\"\r\n" : "",
            use_ka ? "Connection: keep-alive\r\nKeep-Alive: timeout=10, max=64"
                   : "Connection: close");
    }

    bool ok = (hn > 0 && (size_t)hn < sizeof(hdr) && send_all(fd, hdr, (size_t)hn) == 0);
    if (!head_only) {
        bool use_cork = (content_len >= (256u * 1024u) && s_fn_sso != NULL);
        uint8_t *big_buf = NULL;
        uint8_t *big_buf2 = NULL;
        uint8_t *tx_buf = io_buf;
        size_t tx_cap = io_cap;
        if (ok && content_len >= ZVP_HTTP_RA_MIN_SZ && io_cap < ZVP_HTTP_LARGE_CHK_SZ) {
            big_buf = (uint8_t *)malloc(ZVP_HTTP_LARGE_CHK_SZ);
            if (big_buf) {
                tx_buf = big_buf;
                tx_cap = ZVP_HTTP_LARGE_CHK_SZ;
            }
        }
        zvp_share_ra_t ra;
        bool use_ra = false;
        if (ok && content_len >= ZVP_HTTP_RA_MIN_SZ && s_ra_pt.create && s_ra_pt.join) {
            big_buf2 = (uint8_t *)malloc(tx_cap);
            if (big_buf2 &&
                zvp_share_ra_start(&ra, &s_ra_pt, ctx->ops.read_ro, zvp_monotonic_ms,
                                   fh, tx_buf, big_buf2, tx_cap, content_len) == 0) {
                use_ra = true;
            }
        }
        if (ok && use_cork) {
            int zero = 0, one = 1;
            (void)s_fn_sso(fd, IPPROTO_TCP, TCP_NODELAY, &zero, (socklen_t)sizeof(zero));
            (void)s_fn_sso(fd, IPPROTO_TCP, TCP_CORK, &one, (socklen_t)sizeof(one));
        }
        uint64_t t0 = zvp_monotonic_ms();
        uint64_t read_ms = 0u, send_ms = 0u;
        uint64_t sent_bytes = 0u;
        if (ok && use_ra) {
            while (!s_http_stop) {
                const uint8_t *ptr = NULL;
                size_t len = 0u;
                int ar = zvp_share_ra_acquire(&ra, &ptr, &len);
                if (ar < 0) { ok = false; break; }
                if (ar == 0) break;
                uint64_t ts0 = zvp_monotonic_ms();
                int sr = send_download(fd, ptr, len);
                send_ms += (zvp_monotonic_ms() - ts0);
                zvp_share_ra_release(&ra);
                if (sr != 0) { ok = false; break; }
                sent_bytes += (uint64_t)len;
            }
            read_ms = zvp_share_ra_read_ms(&ra);
            zvp_share_ra_close(&ra);
        } else if (ok) {
            uint64_t rem = content_len;
            while (rem > 0u && !s_http_stop) {
                uint32_t want = (rem > tx_cap) ? (uint32_t)tx_cap : (uint32_t)rem;
                uint64_t tr0 = zvp_monotonic_ms();
                int r = ctx->ops.read_ro(fh, tx_buf, want);
                uint64_t tr1 = zvp_monotonic_ms();
                read_ms += (tr1 - tr0);
                if (r <= 0) { ok = false; break; }
                if (send_download(fd, tx_buf, (size_t)r) != 0) { ok = false; break; }
                send_ms += (zvp_monotonic_ms() - tr1);
                sent_bytes += (uint64_t)r;
                rem -= (uint64_t)r;
            }
        }
        if (use_cork) {
            int zero = 0, one = 1;
            (void)s_fn_sso(fd, IPPROTO_TCP, TCP_CORK, &zero, (socklen_t)sizeof(zero));
            (void)s_fn_sso(fd, IPPROTO_TCP, TCP_NODELAY, &one, (socklen_t)sizeof(one));
        }
        if (use_ra && ra.running) {
            zvp_share_ra_close(&ra);
        }
        free(big_buf2);
        free(big_buf);
        (void)ctx->ops.close_ro(fh);
        if (sent_bytes > 0u) {
            __atomic_add_fetch(&ctx->http_bytes_sent, sent_bytes, __ATOMIC_RELAXED);
            if (sent_bytes >= (256u * 1024u)) {
                uint64_t dt = zvp_monotonic_ms() - t0;
                if (dt == 0u) dt = 1u;
                uint32_t kbps = (uint32_t)((sent_bytes * 1000u) / (dt * 1024u));
                ctx->http_last_kbps = kbps;
                zvp_logf("[share] http sent %s %lluB in %llums (%uKB/s) [read=%llums send=%llums chk=%uKB cork=%d ra=%d]",
                         fname, (unsigned long long)sent_bytes,
                         (unsigned long long)dt, (unsigned)kbps,
                         (unsigned long long)read_ms, (unsigned long long)send_ms,
                         (unsigned)(tx_cap / 1024u), use_cork ? 1 : 0, use_ra ? 1 : 0);
            }
        }
    }
    return ok && use_ka;
}

/* Multi-file download: the page posts newline-separated paths to /api/zip_add in small pieces (a
 * request is limited to 4 KB), then opens /api/zip?id=N once. Lists stay until their slot is
 * reused, because phones may request the same download twice. */
#define ZVP_ZIP_SLOTS     4
#define ZVP_ZIP_LIST_MAX  (64u * 1024u)
#define ZVP_ZIP_MAX_FILES 1000u

static pthread_mutex_t s_zip_lock = PTHREAD_MUTEX_INITIALIZER;
static struct {
    uint64_t id; uint32_t seq; size_t len; char *list;
    /* Checksums of the files sent so far, so a resumed download need not read them again. */
    uint64_t crc_total; uint32_t crc_n; uint32_t *crc;
} s_zip[ZVP_ZIP_SLOTS];
static uint32_t s_zip_seq = 0u;

/* Not strtoull: newer toolchains bind it to GLIBC_2.38, which the camera's libc lacks. */
static uint64_t zip_parse_id(const char *s)
{
    uint64_t v = 0u;
    for (; *s >= '0' && *s <= '9'; ++s) v = v * 10u + (uint64_t)(*s - '0');
    return (*s == '\0') ? v : 0u;
}

static bool zip_list_append(uint64_t id, const char *body, size_t len)
{
    if (id == 0u || len == 0u) return false;
    bool ok = false;
    pthread_mutex_lock(&s_zip_lock);
    int sl = -1, oldest = 0;
    for (int i = 0; i < ZVP_ZIP_SLOTS; ++i) {
        if (s_zip[i].id == id) sl = i;
        if (s_zip[i].seq < s_zip[oldest].seq) oldest = i;
    }
    if (sl < 0) {
        sl = oldest;
        s_zip[sl].id = id;
        s_zip[sl].len = 0u;
        s_zip[sl].crc_n = 0u;
        s_zip[sl].seq = ++s_zip_seq;
    }
    size_t need = s_zip[sl].len + len + 2u;
    char *nb = (need <= ZVP_ZIP_LIST_MAX) ? (char *)realloc(s_zip[sl].list, need) : NULL;
    if (nb) {
        memcpy(nb + s_zip[sl].len, body, len);
        s_zip[sl].len += len;
        nb[s_zip[sl].len++] = '\n';
        nb[s_zip[sl].len] = '\0';
        s_zip[sl].list = nb;
        ok = true;
    }
    pthread_mutex_unlock(&s_zip_lock);
    return ok;
}

static char *zip_list_copy(uint64_t id)
{
    char *out = NULL;
    pthread_mutex_lock(&s_zip_lock);
    for (int i = 0; id != 0u && i < ZVP_ZIP_SLOTS; ++i) {
        if (s_zip[i].id == id && s_zip[i].list && s_zip[i].len > 0u) {
            out = (char *)malloc(s_zip[i].len + 1u);
            if (out) memcpy(out, s_zip[i].list, s_zip[i].len + 1u);
            break;
        }
    }
    pthread_mutex_unlock(&s_zip_lock);
    return out;
}

/* The first files' checksums if they are known for this very ZIP; how many. */
static uint32_t zip_crc_load(uint64_t id, uint64_t total, zvp_zip_entry_t *ents, uint32_t n)
{
    uint32_t have = 0u;
    pthread_mutex_lock(&s_zip_lock);
    for (int i = 0; id != 0u && i < ZVP_ZIP_SLOTS; ++i) {
        if (s_zip[i].id != id || !s_zip[i].crc || s_zip[i].crc_total != total) continue;
        have = s_zip[i].crc_n < n ? s_zip[i].crc_n : n;
        for (uint32_t k = 0u; k < have; ++k) ents[k].crc = s_zip[i].crc[k];
        break;
    }
    pthread_mutex_unlock(&s_zip_lock);
    return have;
}

static void zip_crc_store(uint64_t id, uint64_t total, uint32_t at, uint32_t crc)
{
    pthread_mutex_lock(&s_zip_lock);
    for (int i = 0; id != 0u && i < ZVP_ZIP_SLOTS; ++i) {
        if (s_zip[i].id != id) continue;
        if (!s_zip[i].crc) s_zip[i].crc = (uint32_t *)malloc(ZVP_ZIP_MAX_FILES * sizeof(uint32_t));
        if (s_zip[i].crc_total != total) {
            s_zip[i].crc_total = total;
            s_zip[i].crc_n = 0u;
        }
        if (s_zip[i].crc && s_zip[i].crc_n == at && at < ZVP_ZIP_MAX_FILES) {
            s_zip[i].crc[at] = crc;
            s_zip[i].crc_n = at + 1u;
        }
        break;
    }
    pthread_mutex_unlock(&s_zip_lock);
}

/* The ZIP is made in order; only the bytes [from, to) are sent. */
typedef struct zip_out {
    int      fd;
    uint64_t pos, from, to;
    uint64_t send_ms;
} zip_out_t;

static bool zip_put(zip_out_t *o, const void *data, size_t len)
{
    const uint64_t a = o->pos > o->from ? o->pos : o->from;
    const uint64_t e = o->pos + len < o->to ? o->pos + len : o->to;
    const uint8_t *p = (const uint8_t *)data + (size_t)(a - o->pos < len ? a - o->pos : len);
    o->pos += len;
    if (a >= e) return true;
    const uint64_t t0 = zvp_monotonic_ms();
    const int rc = send_download(o->fd, p, (size_t)(e - a));
    o->send_ms += zvp_monotonic_ms() - t0;
    return rc == 0;
}

/* The files of a ZIP read as one stream, so the read-ahead does not stop between them. */
typedef struct zip_rd {
    zvp_share_ctx_t       *ctx;
    const zvp_zip_entry_t *ents;
    const char           **paths;
    uint32_t               n, at, left;
    int                    fh;
} zip_rd_t;

static int zip_rd_read(zip_rd_t *rd, uint8_t *buf, uint32_t want)
{
    uint32_t got = 0u;
    while (got < want && rd->at < rd->n && !s_http_stop) {
        if (rd->fh < 0) {
            rd->left = rd->ents[rd->at].size;
            if (rd->left == 0u) {
                rd->at++;
                continue;
            }
            if (rd->ctx->ops.open_ro(rd->paths[rd->at], &rd->fh) != 0 || rd->fh < 0) {
                rd->fh = -1;
                return -1;
            }
        }
        const uint32_t ask = want - got < rd->left ? want - got : rd->left;
        const int r = rd->ctx->ops.read_ro(rd->fh, buf + got, ask);
        if (r <= 0 || (uint32_t)r > ask) return -1; /* shorter than the ZIP says */
        got += (uint32_t)r;
        rd->left -= (uint32_t)r;
        if (rd->left == 0u) {
            (void)rd->ctx->ops.close_ro(rd->fh);
            rd->fh = -1;
            rd->at++;
        }
    }
    return (int)got;
}

/* The read-ahead hands its reader a number: the place in this table. */
static zip_rd_t *s_zip_rd[ZVP_HTTP_WORKERS];

static int zip_ra_read(int at, void *buf, uint32_t want)
{
    zip_rd_t *rd = __atomic_load_n(&s_zip_rd[at], __ATOMIC_ACQUIRE);
    return rd ? zip_rd_read(rd, (uint8_t *)buf, want) : -1;
}

typedef struct zip_src {
    zip_rd_t       rd;
    zvp_share_ra_t ra;
    int            slot;     /* in s_zip_rd, -1 = no read-ahead */
    bool           borrowed; /* a read-ahead buffer is in use */
    uint8_t       *buf;
    size_t         cap;
    const uint8_t *p;
    size_t         have;
    uint64_t       read_ms;
} zip_src_t;

static void zip_src_open(zip_src_t *s, uint8_t *buf, uint8_t *buf2, size_t cap, uint64_t bytes)
{
    s->buf = buf;
    s->cap = cap;
    s->slot = -1;
    if (!buf2 || bytes < ZVP_HTTP_RA_MIN_SZ || !s_ra_pt.create || !s_ra_pt.join) return;
    for (int i = 0; i < ZVP_HTTP_WORKERS; ++i) {
        zip_rd_t *none = NULL;
        if (!__atomic_compare_exchange_n(&s_zip_rd[i], &none, &s->rd, false,
                                         __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) continue;
        if (zvp_share_ra_start(&s->ra, &s_ra_pt, zip_ra_read, zvp_monotonic_ms, i,
                               buf, buf2, cap, bytes) == 0) {
            s->slot = i;
        } else {
            __atomic_store_n(&s_zip_rd[i], NULL, __ATOMIC_RELEASE);
        }
        return;
    }
}

static void zip_src_close(zip_src_t *s)
{
    if (s->slot >= 0) {
        s->read_ms = zvp_share_ra_read_ms(&s->ra);
        zvp_share_ra_close(&s->ra); /* waits for its thread */
        __atomic_store_n(&s_zip_rd[s->slot], NULL, __ATOMIC_RELEASE);
        s->slot = -1;
    }
    if (s->rd.fh >= 0) (void)s->rd.ctx->ops.close_ro(s->rd.fh);
    s->rd.fh = -1;
}

/* Up to want bytes; 0 = the card failed or sharing stops. */
static size_t zip_src_take(zip_src_t *s, size_t want, const uint8_t **out)
{
    if (s->have == 0u) {
        if (s->slot >= 0) {
            if (s->borrowed) zvp_share_ra_release(&s->ra);
            s->borrowed = zvp_share_ra_acquire(&s->ra, &s->p, &s->have) == 1;
            if (!s->borrowed) s->have = 0u;
        } else {
            const uint64_t t0 = zvp_monotonic_ms();
            const int r = zip_rd_read(&s->rd, s->buf, (uint32_t)s->cap);
            s->read_ms += zvp_monotonic_ms() - t0;
            s->p = s->buf;
            s->have = r > 0 ? (size_t)r : 0u;
        }
        if (s->have == 0u) {
            errno = EIO;
            return 0u;
        }
    }
    const size_t len = want < s->have ? want : s->have;
    *out = s->p;
    s->p += len;
    s->have -= len;
    return len;
}

static bool zip_name_used(const zvp_zip_entry_t *ents, uint32_t n, const char *name)
{
    for (uint32_t i = 0u; i < n; ++i) {
        if (strcasecmp(ents[i].name, name) == 0) return true;
    }
    return false;
}

/* Two DCIM folders can hold the same file name: add the folder, then a number. */
static void zip_pick_name(zvp_zip_entry_t *ents, uint32_t n, const char *path)
{
    const char *slash = strrchr(path, '/');
    char base[40], dir[13] = { 0 };
    sanitize_filename(slash ? slash + 1 : path, base, sizeof(base));
    snprintf(ents[n].name, sizeof(ents[n].name), "%s", base);
    if (!zip_name_used(ents, n, ents[n].name)) return;
    if (slash) {
        const char *d = slash;
        while (d > path && d[-1] != '/') d--;
        size_t dl = (size_t)(slash - d);
        if (dl >= sizeof(dir)) dl = sizeof(dir) - 1u;
        memcpy(dir, d, dl);
        snprintf(ents[n].name, sizeof(ents[n].name), "%s_%s", dir, base);
    }
    if (zip_name_used(ents, n, ents[n].name)) {
        snprintf(ents[n].name, sizeof(ents[n].name), "%u_%s", (unsigned)(n + 1u), base);
    }
}

static bool zip_send_file(zip_out_t *out, zip_src_t *src, zvp_zip_entry_t *e)
{
    uint8_t bh[5];
    uint32_t rem = e->size;
    e->crc = 0u;
    if (rem == 0u) return zip_put(out, bh, zvp_share_zip_block_header(0u, true, bh));
    while (rem > 0u) {
        uint32_t bl = rem > ZVP_ZIP_BLOCK ? ZVP_ZIP_BLOCK : rem;
        rem -= bl;
        if (!zip_put(out, bh, zvp_share_zip_block_header(bl, rem == 0u, bh))) return false;
        while (bl > 0u) {
            const uint8_t *p = NULL;
            const size_t len = s_http_stop ? 0u : zip_src_take(src, bl, &p);
            if (len == 0u) return false;
            e->crc = zvp_share_crc32_update(e->crc, p, len);
            if (!zip_put(out, p, len)) return false;
            bl -= (uint32_t)len;
        }
    }
    return true;
}

static bool handle_zip_req(int fd, zvp_share_ctx_t *ctx, const char *query, const char *req_hdrs,
                           uint8_t *io_buf, size_t io_cap, bool keep_alive, bool head_only)
{
    char ids[24] = { 0 };
    (void)extract_query_param(query, "id", ids, sizeof(ids));
    const uint64_t id = zip_parse_id(ids);
    char *list = zip_list_copy(id);
    uint32_t lines = 0u;
    for (const char *c = list; c && *c; ++c) lines += (*c == '\n');
    if (lines > ZVP_ZIP_MAX_FILES) lines = ZVP_ZIP_MAX_FILES;
    zvp_zip_entry_t *ents = lines ? (zvp_zip_entry_t *)calloc(lines, sizeof(*ents)) : NULL;
    const char **paths = lines ? (const char **)calloc(lines, sizeof(*paths)) : NULL;
    uint32_t n = 0u;
    uint64_t total = 0u, cd_size = 0u;
    if (ents && paths && ctx->ops.stat_path && ctx->ops.open_ro && ctx->ops.read_ro && ctx->ops.close_ro) {
        char *save = NULL;
        for (char *ln = strtok_r(list, "\r\n", &save); ln && n < lines; ln = strtok_r(NULL, "\r\n", &save)) {
            zvp_share_media_item_t tm;
            memset(&tm, 0, sizeof(tm));
            uint64_t sz = 0u;
            if (!is_safe_fs_path(ln) || ctx->ops.stat_path(ln, &sz, &tm) != 0 || sz > UINT32_MAX) continue;
            zip_pick_name(ents, n, ln);
            ents[n].size = (uint32_t)sz;
            ents[n].dos_time = zvp_share_zip_dos_time(&tm);
            ents[n].offset = (uint32_t)total;
            paths[n] = ln;
            size_t nl = strlen(ents[n].name);
            total += 30u + nl + zvp_share_zip_packed_size(sz) + 16u;
            cd_size += 46u + nl;
            n++;
            if (total + cd_size + 22u > UINT32_MAX) break;
        }
    }
    bool ok = false;
    if (n == 0u || total + cd_size + 22u > UINT32_MAX) {
        bool big = (n != 0u);
        ok = send_simple_resp(fd, big ? 413 : 404, big ? "Payload Too Large" : "Not Found", "text/plain",
                              big ? "too big" : "missing", 7u, NULL, keep_alive, head_only);
        free(paths);
        free(ents);
        free(list);
        return ok;
    }

    /* A download that broke off goes on where it stopped. "Accept-Ranges" is left out on
     * purpose: Chrome would open several connections at once, and each has to read the card. */
    const uint64_t full = total + cd_size + 22u;
    char etag[48];
    snprintf(etag, sizeof(etag), "\"zip-%llu-%llu\"", (unsigned long long)id, (unsigned long long)full);
    uint64_t r_start = 0u, r_end = full - 1u;
    bool partial = false;
    const char *rng = find_header_ci(req_hdrs, "Range");
    const char *cond = find_header_ci(req_hdrs, "If-Range");
    if (rng && (!cond || strncmp(cond, etag, strlen(etag)) == 0)) {
        char line[96];
        const size_t rl = strcspn(rng, "\r\n");
        snprintf(line, sizeof(line), "%.*s", (int)(rl < sizeof(line) ? rl : sizeof(line) - 1u), rng);
        partial = zvp_share_parse_range(line, full, &r_start, &r_end);
        if (!partial) {
            char extra[64];
            snprintf(extra, sizeof(extra), "Content-Range: bytes */%llu\r\n", (unsigned long long)full);
            ok = send_simple_resp(fd, 416, "Range Not Satisfiable", "text/plain", "bad range", 9u,
                                  extra, keep_alive, head_only);
            free(paths);
            free(ents);
            free(list);
            return ok;
        }
    }
    char crange[96] = "";
    if (partial) {
        snprintf(crange, sizeof(crange), "Content-Range: bytes %llu-%llu/%llu\r\n",
                 (unsigned long long)r_start, (unsigned long long)r_end, (unsigned long long)full);
    }
    char hdr[512];
    int hn = snprintf(hdr, sizeof(hdr),
                      "HTTP/1.1 %s\r\n"
                      "Content-Type: application/zip\r\n"
                      "Content-Length: %llu\r\n"
                      "%s"
                      "ETag: %s\r\n"
                      "Content-Disposition: attachment; filename=\"ZV-E10_%u_files.zip\"\r\n"
                      "Cache-Control: no-store\r\n"
                      "X-Content-Type-Options: nosniff\r\n"
                      "Connection: close\r\n\r\n",
                      partial ? "206 Partial Content" : "200 OK",
                      (unsigned long long)(r_end - r_start + 1u), crange, etag, (unsigned)n);
    ok = (hn > 0 && (size_t)hn < sizeof(hdr) && send_all(fd, hdr, (size_t)hn) == 0);
    if (ok && !head_only) {
        uint8_t *big_buf = (uint8_t *)malloc(ZVP_HTTP_LARGE_CHK_SZ);
        uint8_t *big_buf2 = big_buf ? (uint8_t *)malloc(ZVP_HTTP_LARGE_CHK_SZ) : NULL;
        uint8_t rec[128];
        int one = 1;
        if (s_fn_sso) (void)s_fn_sso(fd, IPPROTO_TCP, TCP_CORK, &one, (socklen_t)sizeof(one));
        uint64_t t0 = zvp_monotonic_ms();
        zip_out_t out = { fd, 0u, r_start, r_end + 1u, 0u };
        const uint32_t known = zip_crc_load(id, total, ents, n);
        uint32_t first = 0u;
        while (first < known) { /* files the phone already has */
            const uint64_t next = first + 1u < n ? ents[first + 1u].offset : total;
            if (next > out.from) break;
            out.pos = next;
            first++;
        }
        uint64_t bytes = 0u;
        for (uint32_t i = first; i < n; ++i) bytes += ents[i].size;
        zip_src_t src;
        memset(&src, 0, sizeof(src));
        src.rd = (zip_rd_t){ ctx, ents, paths, n, first, 0u, -1 };
        zip_src_open(&src, big_buf ? big_buf : io_buf, big_buf2,
                     big_buf ? ZVP_HTTP_LARGE_CHK_SZ : io_cap, bytes);
        const bool ahead = src.slot >= 0;
        for (uint32_t i = first; ok && i < n && out.pos < out.to; ++i) {
            ok = zip_put(&out, rec, zvp_share_zip_local(&ents[i], rec, sizeof(rec))) &&
                 zip_send_file(&out, &src, &ents[i]);
            if (!ok) break;
            zip_crc_store(id, total, i, ents[i].crc);
            ok = zip_put(&out, rec, zvp_share_zip_descriptor(&ents[i], rec));
        }
        for (uint32_t i = 0u; ok && i < n && out.pos < out.to; ++i) {
            ok = zip_put(&out, rec, zvp_share_zip_central(&ents[i], rec, sizeof(rec)));
        }
        if (ok && out.pos < out.to) {
            ok = zip_put(&out, rec, zvp_share_zip_end(n, (uint32_t)cd_size, (uint32_t)total, rec));
        }
        const int why = ok ? 0 : errno;
        zip_src_close(&src);
        const uint64_t t1 = zvp_monotonic_ms();
        int zero = 0;
        if (s_fn_sso) (void)s_fn_sso(fd, IPPROTO_TCP, TCP_CORK, &zero, (socklen_t)sizeof(zero));
        free(big_buf2);
        free(big_buf);
        const int left = ok ? wait_confirmed(fd) : -1;
        if (ok) __atomic_add_fetch(&ctx->http_bytes_sent, r_end - r_start + 1u, __ATOMIC_RELAXED);
        zvp_logf("[share] http zip files=%u %lluB from=%llu at=%llu in %llums ok=%d err=%d [read=%llums send=%llums ra=%d] unconfirmed=%d after %llums", (unsigned)n,
                 (unsigned long long)full, (unsigned long long)r_start, (unsigned long long)out.pos,
                 (unsigned long long)(t1 - t0), ok ? 1 : 0, why,
                 (unsigned long long)src.read_ms, (unsigned long long)out.send_ms, ahead ? 1 : 0,
                 left, (unsigned long long)(zvp_monotonic_ms() - t1));
    }
    free(paths);
    free(ents);
    free(list);
    return false;   /* the response says Connection: close */
}

#if ZVP_FEAT_LUT
/* /api/look/...: see zvp_look_remote.h. The UI thread does the work. */
static bool handle_look_req(int fd, const char *what, const char *query, const char *req,
                            bool is_get, uint8_t *io_buf, size_t io_cap,
                            bool keep_alive, bool head_only)
{
    static const char k_no_store[] = "Cache-Control: no-store\r\n";
    char v[24] = { 0 }, op[16] = { 0 };
    if (is_get && strcmp(what, "scene") == 0) {
        size_t n = 0u;
        const uint8_t *px = zvp_lr_scene(&n);
        return send_simple_resp(fd, 200, "OK", "application/octet-stream", px, n, NULL, keep_alive, head_only);
    }
    if (is_get && strcmp(what, "pics") == 0) {
        (void)extract_query_param(query, "first", v, sizeof(v));
        const uint32_t first = (uint32_t)atoi(v);
        v[0] = '\0';
        (void)extract_query_param(query, "count", v, sizeof(v));
        const size_t n = zvp_lr_pics(first, (uint32_t)atoi(v), io_buf, io_cap, &s_http_stop);
        if (n > 0u) {
            return send_simple_resp(fd, 200, "OK", "application/octet-stream", io_buf, n,
                                    k_no_store, keep_alive, head_only);
        }
        return send_simple_resp(fd, 503, "Service Unavailable", "text/plain", "busy", 4u,
                                k_no_store, keep_alive, head_only);
    }

    zvp_lr_req_t r;
    memset(&r, 0, sizeof(r));
    r.out = (char *)io_buf;
    r.cap = io_cap;
    bool known = true;
    if (is_get) {
        if (strcmp(what, "state") == 0) r.op = ZVP_LR_STATE;
        else if (strcmp(what, "list") == 0) r.op = ZVP_LR_LIST;
        else if (strcmp(what, "sets") == 0) r.op = ZVP_LR_SETS;
        else if (strcmp(what, "file") == 0) {
            r.op = ZVP_LR_READ_SET;
            (void)extract_query_param(query, "path", r.path, sizeof(r.path));
        }
        else known = false;
    } else {
        /* Only our own page can add this header: another web site open on the
         * same phone must not change the camera. */
        const char *own = find_header_ci(req, "X-ZVP");
        (void)extract_query_param(query, "op", op, sizeof(op));
        (void)extract_query_param(query, "id", r.id, sizeof(r.id));
        (void)extract_query_param(query, "path", r.path, sizeof(r.path));
        (void)extract_query_param(query, "v", v, sizeof(v));
        r.value = atoi(v);
        v[0] = '\0';
        r.param = extract_query_param(query, "p", v, sizeof(v)) && v[0] >= '0' && v[0] <= '9'
                      ? (uint32_t)atoi(v) : ZVP_LR_PARAMS;
        if (!own || strcmp(what, "do") != 0) known = false;
        else if (strcmp(op, "select") == 0) r.op = ZVP_LR_SELECT;
        else if (strcmp(op, "fav") == 0) r.op = ZVP_LR_FAVORITE;
        else if (strcmp(op, "param") == 0) r.op = ZVP_LR_PARAM;
        else if (strcmp(op, "reset") == 0) r.op = ZVP_LR_RESET;
        else if (strcmp(op, "set") == 0) r.op = ZVP_LR_LOAD_SET;
        else if (strcmp(op, "del") == 0) r.op = ZVP_LR_DELETE_SET;
        else known = false;
    }
    if (!known) {
        return send_simple_resp(fd, 400, "Bad Request", "text/plain", "bad req", 7u,
                                k_no_store, keep_alive, head_only);
    }
    if (!zvp_lr_call(&r, &s_http_stop)) {
        return send_simple_resp(fd, 503, "Service Unavailable", "text/plain", "busy", 4u,
                                k_no_store, keep_alive, head_only);
    }
    return send_simple_resp(fd, 200, "OK",
                            r.op == ZVP_LR_READ_SET ? "application/octet-stream" : "application/json; charset=utf-8",
                            io_buf, r.len, k_no_store, keep_alive, head_only);
}
#endif

#if ZVP_FEAT_LUT
/* GET /api/camera: the page's status line. */
static bool handle_camera_req(int fd, zvp_share_ctx_t *ctx, uint8_t *io_buf, size_t io_cap,
                              bool keep_alive, bool head_only)
{
    static const char k_no_store[] = "Cache-Control: no-store\r\n";
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    static int s_card = -1; /* 1 = card, 0 = none, -1 = not known */
    static uint32_t s_free_mb = 0u;
    static uint64_t s_read_ms = 0u;
    zvp_lr_req_t r;
    memset(&r, 0, sizeof(r));
    r.op = ZVP_LR_CAMERA;
    r.out = (char *)io_buf;
    r.cap = io_cap;
    if (!zvp_lr_call(&r, &s_http_stop)) {
        return send_simple_resp(fd, 503, "Service Unavailable", "text/plain", "busy", 4u,
                                k_no_store, keep_alive, head_only);
    }
    const bool rec = strstr((const char *)io_buf, "\"rec\":1,") != NULL;
    pthread_mutex_lock(&lock);
    const uint64_t now = zvp_monotonic_ms();
    /* Counting free space can take the card a while: now and then, never while recording. */
    if (!rec && ctx->ops.card_free && (s_read_ms == 0u || now - s_read_ms >= 20000u)) {
        uint32_t mb = 0u;
        const int rc = ctx->ops.card_free(&mb);
        s_card = rc == 0 ? 1 : (rc == 1 ? 0 : -1);
        s_free_mb = mb;
        s_read_ms = zvp_monotonic_ms();
    }
    const int card = s_card;
    const uint32_t mb = s_free_mb;
    pthread_mutex_unlock(&lock);
    size_t len = r.len - 1u; /* two more fields, before the closing brace */
    len += (size_t)snprintf((char *)io_buf + len, io_cap - len, ",\"card\":%d,\"free\":%u}", card, (unsigned)mb);
    return send_simple_resp(fd, 200, "OK", "application/json; charset=utf-8", io_buf, len,
                            k_no_store, keep_alive, head_only);
}

/* POST /api/look/save: the body is a whole filter set. body holds what came with the headers. */
static bool handle_look_save(int fd, const char *query, const char *req, const char *body,
                             size_t have, size_t len, uint8_t *io_buf, size_t io_cap)
{
    static const char k_no_store[] = "Cache-Control: no-store\r\n";
    if (!find_header_ci(req, "X-ZVP") || len == 0u || len > ZVP_LUT_BUNDLE_MAX_BYTES || have > len) {
        (void)send_simple_resp(fd, 400, "Bad Request", "text/plain", "bad req", 7u, k_no_store, false, false);
        return false;
    }
    uint8_t *in = (uint8_t *)malloc(len);
    bool ok = in != NULL;
    if (ok) memcpy(in, body, have);
    while (ok && have < len) {
        const ssize_t n = s_http_stop ? 0 : recv(fd, in + have, len - have, MSG_DONTWAIT);
        if (n > 0) have += (size_t)n;
        else if (n == 0) ok = false;
        else if (errno == EINTR) continue;
        else if (errno == EAGAIN || errno == EWOULDBLOCK) ok = wait_fd(fd, POLLIN, 5000) > 0;
        else ok = false;
    }
    zvp_lr_req_t r;
    memset(&r, 0, sizeof(r));
    r.op = ZVP_LR_SAVE_SET;
    r.in = in;
    r.in_len = len;
    r.out = (char *)io_buf;
    r.cap = io_cap;
    (void)extract_query_param(query, "name", r.name, sizeof(r.name));
    (void)extract_query_param(query, "path", r.path, sizeof(r.path));
    ok = ok && zvp_lr_call(&r, &s_http_stop);
    free(in);
    if (ok) {
        return send_simple_resp(fd, 200, "OK", "application/json; charset=utf-8", io_buf, r.len,
                                k_no_store, false, false) && false; /* always a fresh connection next */
    }
    (void)send_simple_resp(fd, 503, "Service Unavailable", "text/plain", "busy", 4u, k_no_store, false, false);
    return false;
}
#endif

static void *apply_wifi_bg_thread(void *arg)
{
    zvp_share_ctx_t *ctx = (zvp_share_ctx_t *)arg;
    usleep(200000);
    if (!ctx) return NULL;
    if (zvp_share_set_enabled(ctx, false) == 0) {
        for (int i = 0; i < 60 && ctx->busy; ++i) {
            usleep(100000);
        }
    }
    (void)zvp_share_set_enabled(ctx, true);
    return NULL;
}

/* 返回 true 表示可继续复用此连接处理下一条 HTTP/1.1 Keep-Alive 请求 */
static bool dispatch_one_request(int cfd, zvp_share_ctx_t *ctx, uint8_t *io_buf,
                                 size_t io_cap, bool is_first_req)
{
    char req[4096];
    size_t rlen = 0u;
    int wait_ms = is_first_req ? 3000 : ZVP_HTTP_KA_IDLE_MS;
    while (rlen + 1u < sizeof(req) && !s_http_stop) {
        ssize_t n = recv(cfd, req + rlen, sizeof(req) - 1u - rlen, MSG_DONTWAIT);
        if (n > 0) {
            rlen += (size_t)n;
            req[rlen] = '\0';
            if (strstr(req, "\r\n\r\n") != NULL) break;
            wait_ms = 2000;
            continue;
        }
        if (n == 0) return false;
        if (errno == EINTR) continue;
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            int pr = wait_fd(cfd, POLLIN, wait_ms);
            if (pr <= 0) return false;
            continue;
        }
        return false;
    }
    if (rlen < 12u) return false;

    char method[16] = { 0 };
    char target[512] = { 0 };
    const char *rp = req;
    while (*rp == ' ' || *rp == '\t') rp++;
    size_t mi = 0u;
    while (*rp && *rp != ' ' && *rp != '\t' && *rp != '\r' && *rp != '\n') {
        if (mi + 1u < sizeof(method)) method[mi++] = *rp;
        rp++;
    }
    method[mi] = '\0';
    while (*rp == ' ' || *rp == '\t') rp++;
    size_t ti = 0u;
    while (*rp && *rp != ' ' && *rp != '\t' && *rp != '\r' && *rp != '\n') {
        if (ti + 1u < sizeof(target)) target[ti++] = *rp;
        rp++;
    }
    target[ti] = '\0';
    if (mi == 0u || ti == 0u) {
        (void)send_simple_resp(cfd, 400, "Bad Request", "text/plain", "bad req", 7u, NULL, false, false);
        return false;
    }

    __atomic_add_fetch(&ctx->http_requests, 1u, __ATOMIC_RELAXED);

    bool is_head = (strcmp(method, "HEAD") == 0);
    bool is_get  = (strcmp(method, "GET") == 0) || is_head;
    bool keep_alive = (strstr(req, "HTTP/1.1") != NULL) &&
                      !header_value_contains_ci(req, "Connection", "close");

    char *hdr_end = strstr(req, "\r\n\r\n");
    const char *body = hdr_end ? (hdr_end + 4) : "";
    size_t body_have = hdr_end ? (rlen - (size_t)(body - req)) : 0u;
    const char *cl_hdr = find_header_ci(req, "Content-Length");
    size_t content_len = cl_hdr ? (size_t)atoi(cl_hdr) : 0u;
    while (body_have < content_len && rlen + 1u < sizeof(req) && !s_http_stop) {
        ssize_t n = recv(cfd, req + rlen, sizeof(req) - 1u - rlen, MSG_DONTWAIT);
        if (n > 0) {
            rlen += (size_t)n;
            body_have += (size_t)n;
            req[rlen] = '\0';
            continue;
        }
        if (n == 0) break;
        if (errno == EINTR) continue;
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            if (wait_fd(cfd, POLLIN, 1500) <= 0) break;
            continue;
        }
        break;
    }

    char *qmark = strchr(target, '?');
    const char *query = "";
    if (qmark) {
        *qmark = '\0';
        query = qmark + 1;
    }

    __atomic_add_fetch(&ctx->http_active_reqs, 1u, __ATOMIC_RELAXED);
    bool cont = false;

    if (is_get && (strcmp(target, "/") == 0 || strcmp(target, "/index.html") == 0)) {
        cont = send_simple_resp(cfd, 200, "OK", "text/html; charset=utf-8",
                                g_zvp_share_index_html, sizeof(g_zvp_share_index_html) - 1u,
                                "Cache-Control: no-store, no-cache, must-revalidate, max-age=0\r\nPragma: no-cache\r\n",
                                keep_alive, is_head);
#if ZVP_FEAT_LUT
    } else if (is_get && strcmp(target, "/looks.js") == 0) {
        cont = send_simple_resp(cfd, 200, "OK", "application/javascript; charset=utf-8",
                                g_zvp_share_looks_js, sizeof(g_zvp_share_looks_js) - 1u,
                                "Cache-Control: no-store\r\n", keep_alive, is_head);
    } else if (is_get && strcmp(target, "/api/camera") == 0) {
        cont = handle_camera_req(cfd, ctx, io_buf, io_cap, keep_alive, is_head);
    } else if (is_get && strcmp(target, "/cube.js") == 0) {
        cont = send_simple_resp(cfd, 200, "OK", "application/javascript; charset=utf-8",
                                g_zvp_share_cube_js, sizeof(g_zvp_share_cube_js) - 1u,
                                "Cache-Control: no-store\r\n", keep_alive, is_head);
    } else if (strcmp(method, "POST") == 0 && strcmp(target, "/api/look/save") == 0) {
        cont = handle_look_save(cfd, query, req, body, body_have, content_len, io_buf, io_cap);
    } else if ((is_get || strcmp(method, "POST") == 0) && strncmp(target, "/api/look/", 10u) == 0) {
        cont = handle_look_req(cfd, target + 10, query, req, is_get, io_buf, io_cap, keep_alive, is_head);
#endif
    } else if (is_get && strcmp(target, "/api/status") == 0) {
        size_t slen = zvp_share_build_status_json(ctx, (char *)io_buf, io_cap);
        cont = send_simple_resp(cfd, 200, "OK", "application/json; charset=utf-8",
                                io_buf, slen, NULL, keep_alive, is_head);
    } else if (is_get && strcmp(target, "/api/localsend/v2/info") == 0) {
        if (!ctx->cfg.localsend_enabled) {
            cont = send_simple_resp(cfd, 404, "Not Found", "text/plain",
                                    "localsend disabled", 18u, NULL, keep_alive, is_head);
        } else {
            size_t ilen = zvp_share_build_localsend_info_json(ctx, (char *)io_buf, io_cap);
            cont = send_simple_resp(cfd, 200, "OK", "application/json; charset=utf-8",
                                    io_buf, ilen, NULL, keep_alive, is_head);
        }
    } else if (strcmp(method, "POST") == 0 && strcmp(target, "/api/localsend/v2/register") == 0) {
        if (!ctx->cfg.localsend_enabled) {
            cont = send_simple_resp(cfd, 404, "Not Found", "text/plain",
                                    "localsend disabled", 18u, NULL, keep_alive, false);
        } else {
            struct sockaddr_in peer_addr;
            socklen_t plen = (socklen_t)sizeof(peer_addr);
            char peer_ip[32] = { 0 };
            memset(&peer_addr, 0, sizeof(peer_addr));
            if (getpeername(cfd, (struct sockaddr *)&peer_addr, &plen) == 0 &&
                peer_addr.sin_family == AF_INET) {
                uint32_t a = ntohl(peer_addr.sin_addr.s_addr);
                snprintf(peer_ip, sizeof(peer_ip), "%u.%u.%u.%u",
                         (unsigned)((a >> 24) & 0xFFu), (unsigned)((a >> 16) & 0xFFu),
                         (unsigned)((a >> 8) & 0xFFu), (unsigned)(a & 0xFFu));
            }
            zvp_share_ls_peer_t lsp;
            char own_fp[64];
            zvp_share_localsend_fingerprint(ctx, own_fp, sizeof(own_fp));
            if (zvp_share_parse_localsend_peer(body, body_have, peer_ip, zvp_monotonic_ms(), &lsp, NULL) &&
                strcmp(lsp.fingerprint, own_fp) != 0) {
                __atomic_add_fetch(&ctx->ls_rx_count, 1u, __ATOMIC_RELAXED);
                zvp_share_upsert_localsend_peer(ctx, &lsp);
            }
            size_t ilen = zvp_share_build_localsend_info_json(ctx, (char *)io_buf, io_cap);
            cont = send_simple_resp(cfd, 200, "OK", "application/json; charset=utf-8",
                                    io_buf, ilen, NULL, keep_alive, false);
        }
    } else if (is_get && strcmp(target, "/api/media") == 0) {
        char tf[16] = "all";
        char df[16] = { 0 };
        char ob[16] = { 0 }, lb[16] = { 0 }, rs[8] = { 0 };
        (void)extract_query_param(query, "type", tf, sizeof(tf));
        (void)extract_query_param(query, "date", df, sizeof(df));
        (void)extract_query_param(query, "offset", ob, sizeof(ob));
        (void)extract_query_param(query, "limit", lb, sizeof(lb));
        (void)extract_query_param(query, "rescan", rs, sizeof(rs));
        uint32_t off = ob[0] ? (uint32_t)atoi(ob) : 0u;
        uint32_t lim = lb[0] ? (uint32_t)atoi(lb) : 48u;
        size_t jlen = 0u;
        /* 首页加载/下拉刷新/切换分类 (offset=0) 自动重扫 SD 卡（300ms 防抖），彻底解决录完视频不显示 MP4 */
        pthread_mutex_lock(&s_media_lock);
        if (off == 0u && rs[0] != '0' && !s_http_stop) {
            uint64_t now_ms = zvp_monotonic_ms();
            if (rs[0] == '1' || s_last_http_scan_ms == 0u || now_ms - s_last_http_scan_ms >= 300u) {
                (void)zvp_share_refresh_media(ctx);
                s_last_http_scan_ms = now_ms;
            }
        }
        jlen = zvp_share_build_media_json_ex(ctx, tf, df[0] ? df : NULL, off, lim, (char *)io_buf, io_cap);
        pthread_mutex_unlock(&s_media_lock);
        cont = send_simple_resp(cfd, 200, "OK", "application/json; charset=utf-8",
                                io_buf, jlen,
                                "Cache-Control: no-store, no-cache, must-revalidate, max-age=0\r\nPragma: no-cache\r\n",
                                keep_alive, is_head);
    } else if (is_get && strcmp(target, "/api/fs") == 0) {
        cont = handle_fs_req(cfd, ctx, query, io_buf, io_cap, keep_alive, is_head);
    } else if (is_get && strcmp(target, "/api/thumb") == 0) {
        cont = handle_thumb_req(cfd, ctx, query, req, io_buf, io_cap, keep_alive, is_head);
    } else if (is_get && strcmp(target, "/api/file") == 0) {
        cont = handle_file_req(cfd, ctx, query, req, io_buf, io_cap, keep_alive, is_head);
    } else if (is_get && strcmp(target, "/api/zip") == 0) {
        cont = handle_zip_req(cfd, ctx, query, req, io_buf, io_cap, keep_alive, is_head);
    } else if (strcmp(method, "POST") == 0 && strcmp(target, "/api/zip_add") == 0) {
        char ids[24] = { 0 };
        (void)extract_query_param(query, "id", ids, sizeof(ids));
        /* Never accept a list that was cut off by the request buffer. */
        bool added = body_have == content_len && zip_list_append(zip_parse_id(ids), body, body_have);
        const char *js = added ? "{\"ok\":true}" : "{\"ok\":false}";
        cont = send_simple_resp(cfd, 200, "OK", "application/json", js, strlen(js), NULL,
                                keep_alive && body_have == content_len, false);
    } else if (strcmp(method, "POST") == 0 && strcmp(target, "/api/scan") == 0) {
        pthread_mutex_lock(&s_media_lock);
        int rc = zvp_share_refresh_media(ctx);
        s_last_http_scan_ms = zvp_monotonic_ms();
        uint32_t total = ctx->media_count;
        uint32_t mp4 = ctx->media_mp4_count;
        pthread_mutex_unlock(&s_media_lock);
        char resp[128];
        int rn = snprintf(resp, sizeof(resp), "{\"ok\":%s,\"total\":%u,\"mp4\":%u}",
                          (rc == 0) ? "true" : "false", (unsigned)total, (unsigned)mp4);
        cont = send_simple_resp(cfd, 200, "OK", "application/json", resp, (size_t)rn,
                                "Cache-Control: no-store, no-cache, must-revalidate, max-age=0\r\nPragma: no-cache\r\n",
                                keep_alive, false);
    } else if (is_get && strcmp(target, "/api/config") == 0) {
        size_t clen = zvp_share_build_config_json(ctx, (char *)io_buf, io_cap);
        cont = send_simple_resp(cfd, 200, "OK", "application/json; charset=utf-8",
                                io_buf, clen, NULL, keep_alive, is_head);
    } else if (strcmp(method, "POST") == 0 && strcmp(target, "/api/config") == 0) {
        int rc = zvp_share_apply_config_json(ctx, body, body_have);
        const char *ok_str = (rc == 0) ? "{\"ok\":true}" : "{\"ok\":false}";
        cont = send_simple_resp(cfd, 200, "OK", "application/json", ok_str, strlen(ok_str),
                                NULL, keep_alive, false);
    } else if (is_get && strcmp(target, "/api/myip") == 0) {
        struct sockaddr_in peer;
        socklen_t plen = (socklen_t)sizeof(peer);
        memset(&peer, 0, sizeof(peer));
        char resp[96];
        if (getpeername(cfd, (struct sockaddr *)&peer, &plen) == 0 && peer.sin_family == AF_INET) {
            uint32_t a = ntohl(peer.sin_addr.s_addr);
            int rn = snprintf(resp, sizeof(resp), "{\"ok\":true,\"ip\":\"%u.%u.%u.%u\"}",
                              (unsigned)((a >> 24) & 0xFFu), (unsigned)((a >> 16) & 0xFFu),
                              (unsigned)((a >> 8) & 0xFFu), (unsigned)(a & 0xFFu));
            cont = send_simple_resp(cfd, 200, "OK", "application/json", resp, (size_t)rn,
                                    NULL, keep_alive, is_head);
        } else {
            const char *fail_s = "{\"ok\":false,\"ip\":\"\"}";
            cont = send_simple_resp(cfd, 200, "OK", "application/json", fail_s, strlen(fail_s),
                                    NULL, keep_alive, is_head);
        }
    } else if (strcmp(method, "POST") == 0 && strcmp(target, "/api/apply_wifi") == 0) {
        (void)send_simple_resp(cfd, 200, "OK", "application/json", "{\"ok\":true}", 11u,
                               NULL, false, false);
        fn_pt_create_t fn_cr = (fn_pt_create_t)dlsym(RTLD_DEFAULT, "pthread_create");
        fn_pt_detach_t fn_det = (fn_pt_detach_t)dlsym(RTLD_DEFAULT, "pthread_detach");
        fn_pt_attr_init_t fn_ai = (fn_pt_attr_init_t)dlsym(RTLD_DEFAULT, "pthread_attr_init");
        fn_pt_attr_setstack_t fn_as = (fn_pt_attr_setstack_t)dlsym(RTLD_DEFAULT, "pthread_attr_setstacksize");
        fn_pt_attr_destroy_t fn_ad = (fn_pt_attr_destroy_t)dlsym(RTLD_DEFAULT, "pthread_attr_destroy");
        if (fn_cr && !ctx->busy) {
            pthread_t tid;
            pthread_attr_t attr;
            bool use_attr = (fn_ai && fn_as && fn_ai(&attr) == 0);
            if (use_attr) (void)fn_as(&attr, ZVP_HTTP_STACK_SZ);
            if (fn_cr(&tid, use_attr ? &attr : NULL, apply_wifi_bg_thread, ctx) == 0 && fn_det) {
                (void)fn_det(tid);
            }
            if (use_attr && fn_ad) (void)fn_ad(&attr);
        }
        cont = false;
    } else if (is_get && strcmp(target, "/api/ftp_status") == 0) {
        size_t flen = zvp_share_build_ftp_status_json(ctx, (char *)io_buf, io_cap);
        cont = send_simple_resp(cfd, 200, "OK", "application/json; charset=utf-8",
                                io_buf, flen, NULL, keep_alive, is_head);
    } else if (strcmp(method, "POST") == 0 && strcmp(target, "/api/ftp_push") == 0) {
        if (!ctx->cfg.ftp_url[0]) {
            const char *err_s = "{\"ok\":false,\"err\":\"FTP URL empty\"}";
            cont = send_simple_resp(cfd, 200, "OK", "application/json; charset=utf-8",
                                    err_s, strlen(err_s), NULL, keep_alive, false);
        } else {
            int enq = 0;
            const char *parr = strstr(body, "\"paths\"");
            if (parr && ctx->ops.ftp_enqueue) {
                const char *p = strchr(parr, '[');
                const char *endb = p ? strchr(p, ']') : NULL;
                while (p && endb && p < endb) {
                    const char *q1 = strchr(p, '"');
                    if (!q1 || q1 >= endb) break;
                    const char *q2 = strchr(q1 + 1, '"');
                    if (!q2 || q2 >= endb) break;
                    size_t plen = (size_t)(q2 - (q1 + 1));
                    if (plen > 0u && plen < 96u) {
                        char fpath[96];
                        memcpy(fpath, q1 + 1, plen);
                        fpath[plen] = '\0';
                        if (is_safe_fs_path(fpath)) {
                            zvp_share_media_item_t it;
                            memset(&it, 0, sizeof(it));
                            snprintf(it.path, sizeof(it.path), "%s", fpath);
                            const char *slash = strrchr(fpath, '/');
                            const char *bname = slash ? (slash + 1) : fpath;
                            snprintf(it.name, sizeof(it.name), "%.31s", bname);
                            it.kind = (uint8_t)zvp_share_classify_media(it.name);
                            it.size_bytes = lookup_cached_size(ctx, it.path);
                            if (it.size_bytes == 0u && ctx->ops.stat_path) {
                                (void)ctx->ops.stat_path(it.path, &it.size_bytes, NULL);
                            }
                            if (ctx->ops.ftp_enqueue(&it) == 0) enq++;
                        }
                    }
                    p = q2 + 1;
                }
            } else {
                int rc = zvp_share_trigger_ftp_push(ctx);
                enq = (rc >= 0) ? rc : 0;
            }
            char resp[128];
            int rn = snprintf(resp, sizeof(resp), "{\"ok\":true,\"queued\":%d}", enq);
            cont = send_simple_resp(cfd, 200, "OK", "application/json",
                                    resp, (size_t)rn, NULL, keep_alive, false);
        }
    } else {
        cont = send_simple_resp(cfd, 404, "Not Found", "text/plain", "not found", 9u,
                                NULL, keep_alive, is_head);
    }

    __atomic_sub_fetch(&ctx->http_active_reqs, 1u, __ATOMIC_RELAXED);
    return cont;
}

static void tune_client_socket(int cfd)
{
    if (s_fn_fc) {
        int fl = s_fn_fc(cfd, F_GETFL, 0);
        if (fl >= 0) (void)s_fn_fc(cfd, F_SETFL, fl | O_NONBLOCK);
    }
    if (s_fn_sso) {
        int yes = 1;
        int sndbuf = ZVP_HTTP_SNDBUF_SZ;
        (void)s_fn_sso(cfd, IPPROTO_TCP, TCP_NODELAY, &yes, (socklen_t)sizeof(yes));
        (void)s_fn_sso(cfd, SOL_SOCKET, SO_SNDBUF, &sndbuf, (socklen_t)sizeof(sndbuf));
    }
}

static void *http_worker_loop(void *arg)
{
    int wid = (int)(intptr_t)arg;
    size_t io_cap = ZVP_HTTP_CHUNK_SZ;
    uint8_t *io_buf = (uint8_t *)malloc(io_cap);
    if (!io_buf) {
        io_cap = ZVP_HTTP_CHUNK_FB_SZ;
        io_buf = (uint8_t *)malloc(io_cap);
    }
    if (!io_buf) {
        zvp_logf("[share] http worker #%d malloc failed", wid);
        return NULL;
    }
    zvp_logf("[share] http worker #%d ready (buf=%uKB)", wid, (unsigned)(io_cap / 1024u));

    while (!s_http_stop) {
        int lfd = __atomic_load_n(&s_listen_fd, __ATOMIC_ACQUIRE);
        if (lfd < 0) break;

        /* 事件驱动等待新连接（空闲 0% CPU，连接到达 0ms 响应） */
        int pr = wait_fd(lfd, POLLIN, 200);
        if (pr <= 0) continue;

        int cfd = accept(lfd, NULL, NULL);
        if (cfd < 0) {
            if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR && !s_http_stop) {
                zvp_logf("[share] http worker #%d accept err=%d", wid, errno);
                usleep(50000);
            }
            continue;
        }

        tune_client_socket(cfd);
        for (int req_i = 0; req_i < ZVP_HTTP_KA_MAX_REQS && !s_http_stop; ++req_i) {
            if (!s_http_ctx || !dispatch_one_request(cfd, s_http_ctx, io_buf, io_cap, req_i == 0)) {
                break;
            }
        }
        close(cfd);
    }

    free(io_buf);
    return NULL;
}

int zvp_share_http_start(zvp_share_ctx_t *ctx, uint16_t port)
{
    if (!ctx) return -EINVAL;
    zvp_share_http_stop();

    pthread_mutex_lock(&s_http_ctl_lock);
    s_fn_sso = (fn_setsockopt_t)dlsym(RTLD_DEFAULT, "setsockopt");
    s_fn_fc  = (fn_fcntl_t)dlsym(RTLD_DEFAULT, "fcntl");
    s_fn_ioctl = (int (*)(int, unsigned long, ...))dlsym(RTLD_DEFAULT, "ioctl");

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        pthread_mutex_unlock(&s_http_ctl_lock);
        return -errno;
    }
    if (s_fn_sso) {
        int yes = 1;
        (void)s_fn_sso(fd, SOL_SOCKET, SO_REUSEADDR, &yes, (socklen_t)sizeof(yes));
    }
    if (s_fn_fc) {
        int flags = s_fn_fc(fd, F_GETFL, 0);
        if (flags >= 0) (void)s_fn_fc(fd, F_SETFL, flags | O_NONBLOCK);
    }

    struct sockaddr_in sin;
    memset(&sin, 0, sizeof(sin));
    sin.sin_family = AF_INET;
    sin.sin_addr.s_addr = htonl(INADDR_ANY);
    uint16_t eport = port ? port : ZVP_SHARE_DEFAULT_HTTP_PORT;
    sin.sin_port = htons(eport);
    if (bind(fd, (struct sockaddr *)&sin, sizeof(sin)) != 0 || listen(fd, 32) != 0) {
        int e = -errno;
        close(fd);
        zvp_logf("[share] http bind/listen(%u) failed rc=%d", (unsigned)eport, e);
        pthread_mutex_unlock(&s_http_ctl_lock);
        return e;
    }

    fn_pt_create_t fn_cr = (fn_pt_create_t)dlsym(RTLD_DEFAULT, "pthread_create");
    if (!fn_cr) {
        close(fd);
        pthread_mutex_unlock(&s_http_ctl_lock);
        return -ENOSYS;
    }

    s_http_ctx = ctx;
    __atomic_store_n(&s_listen_fd, fd, __ATOMIC_RELEASE);
    s_http_stop = false;

    fn_pt_attr_init_t fn_ai = (fn_pt_attr_init_t)dlsym(RTLD_DEFAULT, "pthread_attr_init");
    fn_pt_attr_setstack_t fn_as = (fn_pt_attr_setstack_t)dlsym(RTLD_DEFAULT, "pthread_attr_setstacksize");
    fn_pt_attr_destroy_t fn_ad = (fn_pt_attr_destroy_t)dlsym(RTLD_DEFAULT, "pthread_attr_destroy");
    fn_pt_join_t fn_jn = (fn_pt_join_t)dlsym(RTLD_DEFAULT, "pthread_join");
    s_ra_pt.create       = fn_cr;
    s_ra_pt.join         = fn_jn;
    s_ra_pt.attr_init    = fn_ai;
    s_ra_pt.attr_setstack = fn_as;
    s_ra_pt.attr_destroy = fn_ad;
    pthread_attr_t attr;
    bool use_attr = (fn_ai && fn_as && fn_ai(&attr) == 0);
    if (use_attr) (void)fn_as(&attr, ZVP_HTTP_STACK_SZ);

    int started = 0;
    for (int i = 0; i < ZVP_HTTP_WORKERS; ++i) {
        if (fn_cr(&s_worker_tids[started], use_attr ? &attr : NULL, http_worker_loop, (void *)(intptr_t)i) == 0) {
            started++;
        }
    }
    if (use_attr && fn_ad) (void)fn_ad(&attr);
    if (started == 0) {
        s_http_stop = true;
        close(fd);
        __atomic_store_n(&s_listen_fd, -1, __ATOMIC_RELEASE);
        pthread_mutex_unlock(&s_http_ctl_lock);
        return -EIO;
    }
    s_worker_started = started;
    pthread_mutex_unlock(&s_http_ctl_lock);
    zvp_logf("[share] HTTP server listening on port %u (%d workers, poll+keepalive+256KB+ra512KB+cork+1MBsnd)",
             (unsigned)eport, started);
    return 0;
}

void zvp_share_http_stop(void)
{
    pthread_mutex_lock(&s_http_ctl_lock);
    s_http_stop = true;
    int lfd = __atomic_exchange_n(&s_listen_fd, -1, __ATOMIC_ACQ_REL);
    if (lfd >= 0) {
        close(lfd);
    }
    if (s_worker_started > 0) {
        fn_pt_join_t fn_jn = (fn_pt_join_t)dlsym(RTLD_DEFAULT, "pthread_join");
        if (fn_jn) {
            for (int i = 0; i < s_worker_started; ++i) {
                (void)fn_jn(s_worker_tids[i], NULL);
            }
        }
        s_worker_started = 0;
    }
    s_http_ctx = NULL;
    pthread_mutex_unlock(&s_http_ctl_lock);
}
