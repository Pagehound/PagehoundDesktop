// One bounded HTTPS request per handle. The UI and the worker own one
// reference each. No worker keeps a pointer into a Blood value.
#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif
#define SDL_MAIN_HANDLED
#if __has_include(<SDL2/SDL.h>)
#include <SDL2/SDL.h>
#else
#include <SDL.h>
#endif
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "upload_file.h"
#include "save_file.h"

// Negative statuses are local. Only a transient media failure may be retried.
enum { TRANSFER_RETRY = -3, RANGE_INVALID = -4, BAD_PREFIX = -7, SAVE_IO = -8, PREFIX_IO = -9 };

typedef struct {
    SDL_atomic_t refs, cancelled, status, rejection;
    int want_error, json_type, error_complete;
    SaveFile *save;
    char *url, *auth, *body;
    size_t length, capacity, limit;
    unsigned char *data;
    int method;
    size_t body_size;
    uint64_t file, offset;
    char range[80], expected[96], tag[68];
    char multipart[112], revision[544];
    int span_ok, tag_ok, verify_audio, save_status_ok;
    uint64_t start, timeout_ms, server_ms;
} Transfer;

static void forget(char *p) {
    if (!p) return;
    size_t n = strlen(p);
    for (volatile char *q = p; n; --n) *q++ = 0;
    free(p);
}

static void release(Transfer *r) {
    if (!SDL_AtomicDecRef(&r->refs)) return;
    forget(r->url);
    forget(r->auth);
    if (r->body) {
        volatile char *p = r->body;
        for (size_t i = 0; i < r->body_size; ++i) p[i] = 0;
        free(r->body);
    }
    save_release(r->save);
    ph_close_file(r->file);
    if (r->data) {
        volatile unsigned char *p = r->data;
        for (size_t i = 0; i < r->length; ++i) p[i] = 0;
        free(r->data);
    }
    free(r);
}

static int expired(Transfer *r) {
    if (r->save) return SDL_AtomicGet(&r->cancelled) ||
        SDL_GetTicks() - (Uint32)SDL_AtomicGet(&r->save->last_write) >= r->timeout_ms;
    return SDL_AtomicGet(&r->cancelled) || SDL_GetTicks64() - r->start > r->timeout_ms;
}

static int append(Transfer *r, const void *bytes, size_t n) {
    if (expired(r) || n > r->limit - r->length) return 0;
    if (r->save) {
        if (!r->save_status_ok || (*r->range && (r->span_ok != 1 || r->tag_ok != 1))) return 0;
        if (!save_bytes(r->save, bytes, n, r->length)) return 0;
        r->length += n;
        return 1;
    }
    if (r->capacity < r->length + n) {
        size_t cap = 2 * (r->length + n);
        if (cap > r->limit) cap = r->limit;
        void *next = realloc(r->data, cap);
        if (!next) return 0;
        r->data = next;
        r->capacity = cap;
    }
    if (n) memcpy(r->data + r->length, bytes, n);
    r->length += n;
    return 1;
}

// Rejections have their own budget and are never successful file bytes.
// Authentication and access changes must not wait on a response body.
enum { ERROR_CAP = 8192 };
static int collect_error(Transfer *r, int code) {
    return code >= 400 && code <= 599 && code != 401 && code != 403 && code != 426 &&
           r->want_error && r->json_type == 1;
}

static int json_type(const char *v, size_t len) {
    const size_t n = sizeof("application/json") - 1;
    while (len && (*v == ' ' || *v == '\t')) { ++v; --len; }
    if (len < n || SDL_strncasecmp(v, "application/json", n)) return 0;
    size_t i = n;
    while (i < len && (v[i] == ' ' || v[i] == '\t')) ++i;
    return i == len || v[i] == ';';
}

#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>

static int win_failure(Transfer *r) {
    DWORD error = GetLastError();
    if ((*r->range || (r->save && r->save->offline && save_headers(r->save))) &&
        (error == ERROR_WINHTTP_TIMEOUT || error == ERROR_WINHTTP_CANNOT_CONNECT ||
        error == ERROR_WINHTTP_CONNECTION_ERROR || error == ERROR_WINHTTP_NAME_NOT_RESOLVED)) return TRANSFER_RETRY;
    return -1;
}

static int absent_header(HINTERNET req, DWORD name) {
    DWORD size = 0;
    return !WinHttpQueryHeaders(req, name, NULL, NULL, &size, NULL) &&
           GetLastError() == ERROR_WINHTTP_HEADER_NOT_FOUND;
}

static int unique_header(HINTERNET req, DWORD name, const char *expected) {
    WCHAR value[160], wire[160];
    DWORD index = 0, size = sizeof value;
    if (!WinHttpQueryHeaders(req, name, NULL, value, &size, &index) ||
        !MultiByteToWideChar(CP_UTF8, 0, expected, -1, wire, 160) || wcscmp(value, wire)) return 0;
    size = sizeof value;
    return !WinHttpQueryHeaders(req, name, NULL, value, &size, &index) &&
           GetLastError() == ERROR_WINHTTP_HEADER_NOT_FOUND;
}

static int fetch(Transfer *r) {
    WCHAR url[8192], host[256], headers[4608];
    URL_COMPONENTS parts = {0};
    parts.dwStructSize = sizeof parts;
    parts.lpszHostName = host;
    parts.dwHostNameLength = 256;
    parts.dwUrlPathLength = (DWORD)-1;
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, r->url, -1, url, 8192) ||
        !WinHttpCrackUrl(url, 0, 0, &parts) || parts.nScheme != INTERNET_SCHEME_HTTPS ||
        !parts.lpszUrlPath || parts.dwHostNameLength >= 256) return -1;
    int status = -1;
    HINTERNET session = WinHttpOpen(L"PagehoundDesktop/0.1", WINHTTP_ACCESS_TYPE_NO_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return -1;
    HINTERNET conn = NULL, req = NULL;
    DWORD flags = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
    DWORD code, size = sizeof code, n;
    BYTE block[16384];
    if (!WinHttpSetTimeouts(session, 6000, 6000, (int)r->timeout_ms, (int)r->timeout_ms)) goto end;
    conn = WinHttpConnect(session, host, parts.nPort, 0);
    if (!conn) goto end;
    req = WinHttpOpenRequest(conn, r->method == 0 ? L"GET" : r->method == 1 ? L"POST" : L"PUT",
        parts.lpszUrlPath, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_SECURE | WINHTTP_FLAG_ESCAPE_DISABLE);
    if (!req || !WinHttpSetOption(req, WINHTTP_OPTION_DISABLE_FEATURE, &flags, sizeof flags)) goto end;
    if (r->auth && (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, r->auth, -1, headers, 4608) ||
        !WinHttpAddRequestHeaders(req, headers, (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD))) goto end;
    if (*r->range) {
        char h[192];
        snprintf(h, sizeof h, "Range: bytes=%s\r\nIf-Range: %s", r->range, r->tag);
        if (!MultiByteToWideChar(CP_UTF8, 0, h, -1, headers, 4608) ||
            !WinHttpAddRequestHeaders(req, headers, (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD)) goto end;
    }
    if (*r->multipart) {
        const char *fields[] = { r->multipart, r->revision };
        for (size_t i = 0; i < 2; ++i) {
            if (!*fields[i]) continue;
            if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, fields[i], -1, headers, 4608) ||
                !WinHttpAddRequestHeaders(req, headers, (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD)) goto end;
        }
    }
    n = (DWORD)r->body_size;
    const WCHAR *type = r->file ? L"Content-Type: application/octet-stream" : L"Content-Type: application/json";
    if (expired(r)) { if (*r->range) status = TRANSFER_RETRY; goto end; }
    if (!WinHttpSendRequest(req, n && !*r->multipart ? type : NULL, n && !*r->multipart ? (DWORD)-1 : 0,
        n ? r->body : NULL, n, n, 0) || !WinHttpReceiveResponse(req, NULL) ||
        !WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             NULL, &code, &size, NULL)) {
        status = win_failure(r);
        goto end;
    }
    if (code >= 400 && code <= 599) {
        status = (int)code;
        SDL_AtomicSet(&r->rejection, status);
        WCHAR type_name[256];
        char value[512];
        DWORD index = 0;
        size = sizeof type_name;
        if (!WinHttpQueryHeaders(req, WINHTTP_QUERY_CONTENT_TYPE, NULL, type_name, &size, &index) ||
            !WideCharToMultiByte(CP_UTF8, 0, type_name, -1, value, sizeof value, NULL, NULL)) goto end;
        size = sizeof type_name;
        if (WinHttpQueryHeaders(req, WINHTTP_QUERY_CONTENT_TYPE, NULL, type_name, &size, &index) ||
            GetLastError() != ERROR_WINHTTP_HEADER_NOT_FOUND) goto end;
        r->json_type = json_type(value, strlen(value));
        if (!collect_error(r, status)) goto end;
        r->limit = ERROR_CAP;
        DWORD expected = 0;
        size = sizeof expected;
        int known = WinHttpQueryHeaders(req, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER,
                                        NULL, &expected, &size, NULL);
        if (known ? expected > ERROR_CAP : GetLastError() != ERROR_WINHTTP_HEADER_NOT_FOUND) goto end;
        do {
            if (expired(r) || !WinHttpReadData(req, block, ERROR_CAP + 1, &n) || !append(r, block, n)) goto end;
        } while (n);
        r->error_complete = !known || r->length == expected;
        goto end;
    }
    if (r->save && code == (*r->range ? 206 : 200)) {
        if (*r->range) status = RANGE_INVALID;
        SaveFile *s = r->save;
        char count[32];
        WCHAR header[32];
        DWORD index = 0;
        size = sizeof header;
        if (!WinHttpQueryHeaders(req, WINHTTP_QUERY_CONTENT_LENGTH, NULL, header, &size, &index) ||
            !WideCharToMultiByte(CP_UTF8,0,header,-1,count,sizeof count,NULL,NULL) ||
            !unique_header(req,WINHTTP_QUERY_CONTENT_LENGTH,count)) goto end;
        s->length_ok = save_length(s,count,strlen(count));
        s->tag_ok = unique_header(req,WINHTTP_QUERY_ETAG,s->tag);
        s->type_ok = unique_header(req,WINHTTP_QUERY_CONTENT_TYPE,s->mime);
        if (!save_headers(s) || (!*r->range && !absent_header(req, WINHTTP_QUERY_CONTENT_RANGE)) ||
            !absent_header(req, WINHTTP_QUERY_CONTENT_ENCODING) ||
            !absent_header(req, WINHTTP_QUERY_TRANSFER_ENCODING)) goto end;
        r->save_status_ok = 1;
    }
    if (code == 200 && r->method == 1) {
        SYSTEMTIME date;
        FILETIME utc;
        size = sizeof date;
        if (WinHttpQueryHeaders(req, WINHTTP_QUERY_DATE | WINHTTP_QUERY_FLAG_SYSTEMTIME, NULL,
                                &date, &size, NULL) && SystemTimeToFileTime(&date, &utc)) {
            uint64_t ms = (((uint64_t)utc.dwHighDateTime << 32) | utc.dwLowDateTime) / 10000;
            if (ms > 11644473600000ULL) r->server_ms = ms - 11644473600000ULL;
        }
    }
    int exact_length = 0;
    if (code == 206 && *r->range) {
        r->span_ok = unique_header(req, WINHTTP_QUERY_CONTENT_RANGE, r->expected);
        r->tag_ok = unique_header(req, WINHTTP_QUERY_ETAG, r->tag);
        if (!r->span_ok || !r->tag_ok) { status = RANGE_INVALID; goto end; }
        if (!r->save && !absent_header(req, WINHTTP_QUERY_CONTENT_LENGTH)) {
            char count[32];
            snprintf(count, sizeof count, "%zu", r->limit);
            if (!unique_header(req, WINHTTP_QUERY_CONTENT_LENGTH, count) ||
                !absent_header(req, WINHTTP_QUERY_TRANSFER_ENCODING) ||
                !absent_header(req, WINHTTP_QUERY_CONTENT_ENCODING)) { status = RANGE_INVALID; goto end; }
            exact_length = 1;
        }
    }
    if (code == (*r->range ? 206 : 200)) {
        do {
            if (expired(r)) { if (*r->range) status = TRANSFER_RETRY; goto end; }
            if (!WinHttpReadData(req, block, sizeof block, &n)) { status = win_failure(r); goto end; }
            if (!append(r, block, n)) {
                if (*r->range) status = expired(r) ? TRANSFER_RETRY : RANGE_INVALID;
                goto end;
            }
        } while (n);
        // WinHTTP can report a clean EOF even after only part of the
        // declared range arrived. Retry the block from its original offset.
        if (exact_length && r->length < r->limit) { status = TRANSFER_RETRY; goto end; }
    }
    status = code > 0 ? (int)code : -1;
end:
    SecureZeroMemory(headers, sizeof headers);
    SecureZeroMemory(block, sizeof block);
    if (req) WinHttpCloseHandle(req);
    if (conn) WinHttpCloseHandle(conn);
    WinHttpCloseHandle(session);
    return status;
}
#else
#include <curl/curl.h>
#include <pthread.h>
#ifdef PH_TEST_CA_FILE
#include <unistd.h>
#endif

// Cancelled workers can outlive their UI handles. Initialize once before
// starting any of them, and keep libcurl alive until process exit.
static pthread_once_t curl_once = PTHREAD_ONCE_INIT;
static CURLcode curl_init_result = CURLE_FAILED_INIT;
static void init_curl(void) { curl_init_result = curl_global_init(CURL_GLOBAL_DEFAULT); }

static size_t receive(char *p, size_t size, size_t n, void *ctx) {
    return size == 1 && append(ctx, p, n) ? n : 0;
}
static size_t response_header(char *line, size_t size, size_t n, void *ctx) {
    Transfer *r = ctx;
    size_t len = size * n, m = len;
    while (m && (line[m-1] == '\r' || line[m-1] == '\n' || line[m-1] == ' ')) --m;
    if (m >= 5 && !memcmp(line, "HTTP/", 5)) {
        r->span_ok = r->tag_ok = r->json_type = 0;
        r->server_ms = 0;
        if (r->save) r->save->length_ok = r->save->tag_ok = r->save->type_ok = 0;
        const char *p = memchr(line, ' ', m);
        r->save_status_ok = p && line + m - p >= 4 && !memcmp(p+1, *r->range ? "206" : "200", 3);
        int code = 0;
        if (p && line + m - p >= 4 && (p[1] == '4' || p[1] == '5') &&
            p[2] >= '0' && p[2] <= '9' && p[3] >= '0' && p[3] <= '9') {
            code = 100*(p[1]-'0') + 10*(p[2]-'0') + (p[3]-'0');
        }
        SDL_AtomicSet(&r->rejection, code);
        return len;
    }
    int rejection = SDL_AtomicGet(&r->rejection);
    if (!m && rejection) {
        if (!collect_error(r, rejection)) return 0;
        r->limit = ERROR_CAP;
    }
    const char *colon = memchr(line, ':', m);
    if (!colon) return len;
    size_t key = (size_t)(colon - line), i = key + 1;
    while (i < m && (line[i] == ' ' || line[i] == '\t')) ++i;
    if (r->save) {
        SaveFile *s = r->save;
        if ((!*r->range && key == 13 && !SDL_strncasecmp(line,"Content-Range",key)) ||
            (key == 16 && !SDL_strncasecmp(line,"Content-Encoding",key)) ||
            (key == 17 && !SDL_strncasecmp(line,"Transfer-Encoding",key))) return 0;
        if (key == 12 && !SDL_strncasecmp(line,"Content-Type",key))
            s->type_ok = save_value(s->mime,line+i,m-i,s->type_ok);
        if (key == 4 && !SDL_strncasecmp(line,"ETag",key))
            s->tag_ok = save_value(s->tag,line+i,m-i,s->tag_ok);
        if (key == 14 && !SDL_strncasecmp(line,"Content-Length",key))
            s->length_ok = save_length(s,line+i,m-i);
    }
    if (key == 12 && !SDL_strncasecmp(line, "Content-Type", key))
        r->json_type = !r->json_type && json_type(line + i, m - i) ? 1 : -1;
    if (r->method == 1 && key == 4 && !SDL_strncasecmp(line, "Date", key) && m-i == 29) {
        char date[30] = {0};
        memcpy(date, line+i, 29);
        time_t sec = curl_getdate(date, NULL);
        if (sec > 0) r->server_ms = (uint64_t)sec * 1000;
    }
    if (key == 13 && !SDL_strncasecmp(line, "Content-Range", key))
        r->span_ok = !r->span_ok && m-i == strlen(r->expected) && !memcmp(line+i, r->expected, m-i) ? 1 : -1;
    if (key == 4 && !SDL_strncasecmp(line, "ETag", key))
        r->tag_ok = !r->tag_ok && m-i == strlen(r->tag) && !memcmp(line+i, r->tag, m-i) ? 1 : -1;
    return len;
}
static int progress(void *ctx, curl_off_t a, curl_off_t b, curl_off_t c, curl_off_t d) {
    (void)a; (void)b; (void)c; (void)d;
    return expired(ctx);
}
static int fetch(Transfer *r) {
    CURL *c = curl_easy_init();
    if (!c) return -1;
    long status = -1;
    struct curl_slist *headers = curl_slist_append(NULL, *r->multipart ? r->multipart : r->file ? "Content-Type: application/octet-stream" : *r->body ? "Content-Type: application/json" : "Content-Type:");
    if (!headers) goto end;
    if (*r->revision) {
        struct curl_slist *next = curl_slist_append(headers, r->revision);
        if (!next) goto end;
        headers = next;
    }
    if (r->file || *r->multipart) {
        struct curl_slist *next = curl_slist_append(headers, "Expect:");
        if (!next) goto end;
        headers = next;
    }
    if (r->auth) {
        struct curl_slist *next = curl_slist_append(headers, r->auth);
        if (!next) goto end;
        headers = next;
    }
#define SET(k,v) do { if (curl_easy_setopt(c, CURLOPT_##k, v) != CURLE_OK) goto end; } while (0)
#ifdef PH_TEST_CA_FILE
    // Only the transport test compiler defines this fixed path. Verify the
    // peer and hostname as usual, with system trust before and after the test.
    if (access(PH_TEST_CA_FILE, F_OK) == 0) SET(CAINFO, PH_TEST_CA_FILE);
#endif
    if (*r->range) {
        char h[96];
        snprintf(h, sizeof h, "If-Range: %s", r->tag);
        struct curl_slist *next = curl_slist_append(headers, h);
        if (!next) goto end;
        headers = next;
        SET(RANGE, r->range);
    }
    SET(HEADERFUNCTION, response_header);
    SET(HEADERDATA, r);
    SET(URL, r->url);
    SET(PROXY, "");
    SET(FOLLOWLOCATION, 0L);
    SET(SSL_VERIFYHOST, 2L);
    SET(SSL_VERIFYPEER, 1L);
    SET(NOSIGNAL, 1L);
    SET(CONNECTTIMEOUT_MS, 6000L);
    SET(TIMEOUT_MS, r->save ? 0L : (long)r->timeout_ms);
    SET(HTTPHEADER, headers);
    SET(WRITEFUNCTION, receive);
    SET(WRITEDATA, r);
    SET(XFERINFOFUNCTION, progress);
    SET(XFERINFODATA, r);
    SET(NOPROGRESS, 0L);
    if (r->method) {
        SET(POSTFIELDSIZE, (long)r->body_size);
        SET(POSTFIELDS, r->body);
        if (r->method == 2) SET(CUSTOMREQUEST, "PUT");
    }
#undef SET
    CURLcode result = curl_easy_perform(c);
    long http = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &http);
    if (http >= 400 && http <= 599) {
        status = http;
        r->error_complete = result == CURLE_OK && collect_error(r, (int)http) &&
                            SDL_AtomicGet(&r->rejection) == http && r->length <= ERROR_CAP;
    } else if (http == (*r->range ? 206 : 200) && r->save && r->save->offline && save_headers(r->save) &&
               (result == CURLE_PARTIAL_FILE || result == CURLE_RECV_ERROR ||
                result == CURLE_HTTP2 || result == CURLE_HTTP2_STREAM)) {
        status = TRANSFER_RETRY;
    } else if (*r->range && result != CURLE_OK) {
        if (http == 200 || (http == 206 && (r->span_ok < 0 || r->tag_ok < 0 ||
                 (result == CURLE_WRITE_ERROR && !expired(r))))) status = RANGE_INVALID;
        else if (result == CURLE_OPERATION_TIMEDOUT || result == CURLE_COULDNT_CONNECT ||
                 result == CURLE_COULDNT_RESOLVE_HOST || result == CURLE_RECV_ERROR ||
                 result == CURLE_SEND_ERROR || result == CURLE_PARTIAL_FILE ||
                 result == CURLE_HTTP2 || result == CURLE_HTTP2_STREAM ||
                 result == CURLE_GOT_NOTHING || expired(r)) status = TRANSFER_RETRY;
    } else if (result == CURLE_OK || (result == CURLE_WRITE_ERROR && http >= 300 && http < 400)) {
        status = http;
    }
end:
    curl_easy_cleanup(c);
    for (struct curl_slist *h = headers; h; h = h->next) {
        volatile char *s = h->data;
        while (*s) *s++ = 0;
    }
    curl_slist_free_all(headers);
    return status ? (int)status : -1;
}
#endif

// Hash the retained bytes again before sending the range request. Never
// append in place. The indexed file remains usable if this attempt stops.
static int seed_track(Transfer *r) {
    SaveFile *s = r->save;
    if (!s || !s->skip) return 0;
    uint8_t *block = malloc(TRACK_BLOCK);
    int error = block ? 0 : -1;
    while (!error && r->length < s->skip) {
        if (expired(r)) { error = -1; break; }
        if (!read_piece(s->source, r->length, (char *)block, TRACK_BLOCK)) { error = PREFIX_IO; break; }
        if (SDL_LockMutex(s->writer)) { error = -1; break; }
        if (!save_write(s, block, TRACK_BLOCK, r->length)) error = SAVE_IO;
        SDL_UnlockMutex(s->writer);
        if (!error) r->length += TRACK_BLOCK;
    }
    free(block);
    ph_close_file(s->source);
    s->source = 0;
    uint8_t actual[64];
    if (!error && !ph_digest_checkpoint(s->digest, actual)) return -1;
    if (!error && memcmp(actual, s->checkpoint, 64)) error = BAD_PREFIX;
    return error;
}

// A stalled initial GET and a stalled range keep the same restart policy.
// This can run on either side of the UI poll, so only read atomic progress.
static int timeout_result(Transfer *r) {
    return *r->range || (r->save && SDL_AtomicGet(&r->save->resumable)) ? TRANSFER_RETRY : -1;
}

static int SDLCALL request_worker(void *ctx) {
    Transfer *r = ctx;
    int ready = !expired(r);
    int changed = ready && r->file && !read_piece(r->file, r->offset, r->body, r->body_size);
    int status = changed ? -2 : ready ? seed_track(r) : -1;
    if (!status) status = expired(r) ? -1 : fetch(r);
    if (*r->range) {
        if (status == 206 && r->span_ok == 1 && r->tag_ok == 1 && r->length == r->limit) status = 200;
        else if (status == 206 && r->save && save_headers(r->save) &&
                 r->span_ok == 1 && r->tag_ok == 1 && r->length < r->limit) status = TRANSFER_RETRY;
        else if (status >= 200 && status < 300) status = RANGE_INVALID;
    }
    // A short read with valid headers can mean the login expired mid-track.
    // Never retry a local write, ETag, content type or verification failure.
    if (r->save && r->save->offline && status == 200 && save_headers(r->save) &&
        r->length < r->save->length) status = TRANSFER_RETRY;
    if (r->save && status == 200) {
        if (expired(r) || !save_headers(r->save) || r->length != r->save->length) status = -1;
        else if (!save_flush(r->save)) status = r->save->skip ? BAD_PREFIX : -1;
    }
    // Both transports translate a rejected body callback into a transfer
    // error. A local write or flush failure says nothing about the prefix.
    if (status == -1 && r->save && expired(r)) status = timeout_result(r);
    if (r->save && r->save->io_error && status < 0) status = SAVE_IO;
    SDL_AtomicSet(&r->status, status);
    release(r);
    return 0;
}

static char *copy_string(const char *prefix, const char *src, size_t n) {
    size_t k = strlen(prefix);
    if (n && memchr(src, 0, n)) return NULL;
    char *s = malloc(k + n + 1);
    if (s) {
        memcpy(s, prefix, k);
        if (n) memcpy(s + k, src, n);
        s[k + n] = 0;
    }
    return s;
}

// A single image part. The local filename is never part of the request.
// These slices belong to Blood only until start_transfer returns.
typedef struct {
    const char *revision, *boundary;
    size_t nr, nb;
    int theme;
} PreviewForm;

static const char *preview_type(const char *image, size_t n) {
    const char *type = NULL;
    if (n >= 8 && !memcmp(image, "\x89PNG\r\n\x1a\n", 8)) type = "png";
    if (n >= 3 && !memcmp(image, "\xff\xd8\xff", 3)) type = "jpeg";
    if (n >= 12 && !memcmp(image, "RIFF", 4) && !memcmp(image+8, "WEBP", 4)) type = "webp";
    return type;
}

int32_t ph_image_supported(const char *image, size_t n) {
    return preview_type(image, n) != NULL;
}

static void make_preview(Transfer *r, const PreviewForm *form, const char *image, size_t n) {
    if ((!form->theme && !form->nr) || form->nr > 512 || form->nb != 36 || !n || n > 8388608) return;
    for (size_t i = 0; i < form->nr; ++i)
        if (form->revision[i] <= ' ' || form->revision[i] >= 127) return;
    for (size_t i = 0; i < form->nb; ++i)
        if (!form->boundary[i] || !strchr("0123456789abcdef-", form->boundary[i])) return;
    snprintf(r->multipart, sizeof r->multipart, "Content-Type: multipart/form-data; boundary=%.36s", form->boundary);
    char head[256], tail[224];
    int h, k;
    if (form->theme) {
        h = snprintf(head, sizeof head, "--%.36s\r\nContent-Disposition: form-data; name=\"file\"; "
            "filename=\"theme.bin\"\r\nContent-Type: application/octet-stream\r\n\r\n", form->boundary);
        k = snprintf(tail, sizeof tail, "\r\n--%.36s\r\nContent-Disposition: form-data; name=\"licensed\"\r\n\r\non"
            "\r\n--%.36s--\r\n", form->boundary, form->boundary);
    } else {
        const char *type = preview_type(image, n);
        if (!type) return;
        snprintf(r->revision, sizeof r->revision, "X-Pagehound-Revision: %.*s", (int)form->nr, form->revision);
        h = snprintf(head, sizeof head, "--%.36s\r\nContent-Disposition: form-data; name=\"file\"; "
            "filename=\"image.%s\"\r\nContent-Type: image/%s\r\n\r\n", form->boundary, type, type);
        k = snprintf(tail, sizeof tail, "\r\n--%.36s--\r\n", form->boundary);
    }
    if (h <= 0 || k <= 0 || (size_t)h >= sizeof head || (size_t)k >= sizeof tail) return;
    r->body_size = n + (size_t)h + (size_t)k;
    r->body = malloc(r->body_size);
    if (!r->body) return;
    memcpy(r->body, head, h);
    memcpy(r->body+h, image, n);
    memcpy(r->body+h+n, tail, k);
}

static uint64_t start_transfer(int32_t method, const char *url, size_t nu, const char *token, size_t nt,
                    const char *body, size_t nb, uint64_t limit, uint64_t timeout_ms, const char *digest, uint64_t start, uint64_t total, uint64_t file, int want_error, SaveFile *save, const PreviewForm *form) {
    if (nu < 9 || nu >= 8192 || memcmp(url, "https://", 8) || nt > 4096 ||
        nb > (file || form ? 8388608 : 524288) || limit > 32*1024*1024 || method < 0 || method > 2 ||
        !timeout_ms || timeout_ms > (file ? 1800000 : 180000)) return 0;
    for (size_t i = 0; i < nt; ++i) if (token[i] <= ' ' || token[i] >= 127) return 0;
#ifndef _WIN32
    if (pthread_once(&curl_once, init_curl) || curl_init_result != CURLE_OK) return 0;
#endif
    Transfer *r = calloc(1, sizeof *r);
    if (!r) return 0;
    if (save && save->skip) {
        start = save->skip;
        total = save->expected;
        limit = total - start;
        digest = save->tag + 1;
    }
    if (digest) {
        snprintf(r->range, sizeof r->range, "%llu-%llu", (unsigned long long)start, (unsigned long long)(start+limit-1));
        snprintf(r->expected, sizeof r->expected, "bytes %s/%llu", r->range, (unsigned long long)total);
        snprintf(r->tag, sizeof r->tag, "\"%.64s\"", digest);
    }
    r->method = method;
    r->want_error = want_error;
    r->timeout_ms = timeout_ms;
    r->save = save;
    r->limit = (size_t)(save ? (save->skip ? save->expected : SAVE_MAX) : limit);
    r->url = copy_string("", url, nu);
    r->body_size = nb;
    if (file) {
        r->offset = start;
        r->file = file;
        SelectedFile *selected = (SelectedFile *)(uintptr_t)file;
        SDL_AtomicIncRef(&selected->refs);
        r->body = malloc(nb);
    } else if (form) make_preview(r, form, body, nb);
    else r->body = copy_string("", body, nb);
    r->auth = nt ? copy_string("Authorization: Bearer ", token, nt) : NULL;
    r->start = SDL_GetTicks64();
    SDL_AtomicSet(&r->refs, 2);
    SDL_Thread *worker = NULL;
    if (r->url && r->body && (!nt || r->auth))
        worker = SDL_CreateThread(request_worker, "Pagehound HTTPS", r);
    if (!worker) { r->save = NULL; release(r); release(r); return 0; }
    SDL_DetachThread(worker);
    return (uintptr_t)r;
}

uint64_t ph_theme_preview(const char *url, size_t nu, const char *token, size_t nt,
                          const char *boundary, size_t nb, const char *data, size_t n) {
    if (!nt) return 0;
    PreviewForm form = { NULL, boundary, 0, nb, 1 };
    return start_transfer(1, url, nu, token, nt, data, n, 1048576, 90000, NULL, 0, 0, 0, 0, NULL, &form);
}

uint64_t ph_art_preview(const char *url, size_t nu, const char *token, size_t nt,
                        const char *revision, size_t nr, const char *boundary, size_t nb,
                        const char *image, size_t size) {
    if (!nt) return 0;
    PreviewForm form = { revision, boundary, nr, nb, 0 };
    return start_transfer(1, url, nu, token, nt, image, size, 1048576, 180000, NULL, 0, 0, 0, 0, NULL, &form);
}

uint64_t ph_request(int32_t method, const char *url, size_t nu, const char *token, size_t nt,
                    const char *body, size_t nb, uint64_t limit, uint64_t timeout_ms, int32_t want_error) {
    return start_transfer(method, url, nu, token, nt, body, nb, limit, timeout_ms, NULL, 0, 0, 0, want_error, NULL, NULL);
}

uint64_t ph_chunk(const char *url, size_t nu, const char *token, size_t nt,
                  uint64_t file, uint64_t offset, uint64_t size) {
    if (!nt || !file || !size || size > 8388608) return 0;
    return start_transfer(1, url, nu, token, nt, NULL, (size_t)size, 65536, 1800000, NULL, offset, 0, file, 0, NULL, NULL);
}

uint64_t ph_range(const char *url, size_t nu, const char *token, size_t nt, const char *digest, size_t nd,
                  uint64_t start, uint64_t total) {
    if (!nt || nd != 64 || start >= total) return 0;
    for (size_t i = 0; i < nd; ++i)
        if (!digest[i] || !strchr("0123456789abcdef", digest[i])) return 0;
    uint64_t n = total - start;
    return start_transfer(0, url, nu, token, nt, "", 0, n < 262144 ? n : 262144, 20000, digest, start, total, 0, 0, NULL, NULL);
}

int32_t ph_status(uint64_t id) {
    Transfer *r = (Transfer *)(uintptr_t)id;
    int status = SDL_AtomicGet(&r->status);
    int rejection = SDL_AtomicGet(&r->rejection);
    if (r->save && (rejection == 403 || rejection == 410 || rejection == 426)) return rejection;
    if (status || !expired(r)) return status;
    return rejection ? rejection : timeout_result(r);
}

uint64_t ph_error(uint64_t id, unsigned char *out, size_t capacity) {
    Transfer *r = (Transfer *)(uintptr_t)id;
    int code = SDL_AtomicGet(&r->status);
    if (code < 400 || code > 599 || !r->error_complete ||
        !r->length || r->length > capacity || r->length > ERROR_CAP) return 0;
    memcpy(out, r->data, r->length);
    return r->length;
}

uint64_t ph_server_ms(uint64_t id) {
    Transfer *r = (Transfer *)(uintptr_t)id;
    return SDL_AtomicGet(&r->status) == 200 ? r->server_ms : 0;
}

uint64_t ph_length(uint64_t id) {
    Transfer *r = (Transfer *)(uintptr_t)id;
    return !r->save && SDL_AtomicGet(&r->status) == 200 ? r->length : 0;
}

void ph_copy(uint64_t id, unsigned char *out, size_t n) {
    Transfer *r = (Transfer *)(uintptr_t)id;
    if (!r->save && n && SDL_AtomicGet(&r->status) == 200 && n == r->length) memcpy(out, r->data, n);
}

void ph_drop(uint64_t id) {
    if (!id) return;
    Transfer *r = (Transfer *)(uintptr_t)id;
    SDL_AtomicSet(&r->cancelled, 1);
    if (r->save) save_unlink(r->save);
    release(r);
}

int32_t ph_resumable(uint64_t id) {
    Transfer *r = (Transfer *)(uintptr_t)id;
    return r && r->save && SDL_AtomicGet(&r->save->resumable);
}

uint64_t ph_hold_track(uint64_t id, uint8_t *out, size_t capacity) {
    Transfer *r = (Transfer *)(uintptr_t)id;
    SaveFile *s = r ? r->save : NULL;
    if (!s || !s->writer || capacity < 128 || SDL_LockMutex(s->writer)) return 0;
    SDL_AtomicSet(&r->cancelled, 1);
    int status = SDL_AtomicGet(&r->status);
    uint64_t bytes = !SDL_AtomicGet(&r->rejection) && (!status || status == TRANSFER_RETRY)
        ? save_hold(s, out) : 0;
    SDL_UnlockMutex(s->writer);
    return bytes;
}

typedef struct {
    const char *path, *checkpoint;
    size_t length;
    uint64_t bytes;
} TrackPrefix;

static uint64_t export_file(const char *url, size_t nu, const char *token, size_t nt,
                   const char *job, size_t nj, const char *path, size_t np,
                   const char *mime, size_t nm, uint64_t expected, int offline, const TrackPrefix *prefix) {
    if (!nt || !nj || nj>128 || !np || memchr(path,0,np) || memchr(job,0,nj)) return 0;
    SaveFile *s = calloc(1,sizeof *s);
    if (!s) return 0;
#ifdef _WIN32
    s->file = INVALID_HANDLE_VALUE;
#else
    s->file = s->parent = -1;
#endif
    if (!nm || nm >= sizeof s->mime || memchr(mime,0,nm) ||
        (expected && !(s->digest = ph_digest_start(expected)))) {
        save_release(s);
        return 0;
    }
    s->expected = expected;
    s->offline = offline;
    if (offline && nm >= 7 && !memcmp(mime,"audio/",6)) {
        s->writer = SDL_CreateMutex();
        if (!s->writer) { save_release(s); return 0; }
    }
    int opened = save_open(s,path,np);
    if (opened == 1 && !save_room(s,expected)) opened = 0;
    if (opened == 1 && prefix) {
        int invalid;
        s->source = open_selection(prefix->path, prefix->length, &invalid);
        s->length = expected;
        s->skip = prefix->bytes;
        memcpy(s->checkpoint, prefix->checkpoint, 64);
        if (!s->source) opened = invalid ? BAD_PREFIX : PREFIX_IO;
        else if (((SelectedFile *)(uintptr_t)s->source)->size != s->skip) opened = BAD_PREFIX;
    }
    if (opened != 1) {
        save_release(s);
        if (opened == 0) return 0;
        Transfer *failed = calloc(1,sizeof *failed);
        if (!failed) return 0;
        SDL_AtomicSet(&failed->refs,1);
        SDL_AtomicSet(&failed->status,opened == -2 ? -6 : opened == -1 ? -5 : opened);
        return (uintptr_t)failed;
    }
    memcpy(s->mime, mime, nm);
    snprintf(s->tag,sizeof s->tag,"\"%.*s\"",(int)nj,job);
    SDL_AtomicSet(&s->last_write,(int)SDL_GetTicks());
    uint64_t id = start_transfer(0,url,nu,token,nt,"",0,0,45000,NULL,0,0,0,0,s, NULL);
    if (!id) save_release(s);
    return id;
}

uint64_t ph_export(const char *url, size_t nu, const char *token, size_t nt,
                   const char *job, size_t nj, const char *path, size_t np, int32_t zip) {
    const char *mime = zip ? "application/zip" : "audio/mp4";
    return export_file(url,nu,token,nt,job,nj,path,np,mime,strlen(mime),0,0,NULL);
}

uint64_t ph_original(const char *url, size_t nu, const char *token, size_t nt,
                     const char *hash, size_t nh, const char *path, size_t np,
                     const char *mime, size_t nm, uint64_t length) {
    if (!length || length > SAVE_MAX || nh != 64) return 0;
    return export_file(url,nu,token,nt,hash,nh,path,np,mime,nm,length,0,NULL);
}

#define KEPT_MAX (128ULL << 20)

uint64_t ph_keep(const char *url, size_t nu, const char *token, size_t nt,
                 const char *hash, size_t nh, const char *path, size_t np, uint64_t length) {
    const char *mime = "application/epub+zip";
    if (!length || length > KEPT_MAX || nh != 64) return 0;
    return export_file(url,nu,token,nt,hash,nh,path,np,mime,strlen(mime),length,1,NULL);
}

#define AUDIO_MAX (4ULL << 30)

uint64_t ph_resume_track(const char *url, size_t nu, const char *token, size_t nt,
                         const char *hash, size_t nh, const char *path, size_t np,
                         const char *mime, size_t nm, uint64_t length,
                         const char *prior, size_t nprior, const char *checkpoint, size_t nc, uint64_t skip) {
    if (!skip || skip >= length || skip % TRACK_BLOCK || length > AUDIO_MAX ||
        nh != 64 || nc != 64 || nm < 7 || memcmp(mime, "audio/", 6)) return 0;
    for (size_t i = 0; i < nh; ++i)
        if (!strchr("0123456789abcdef", hash[i])) return 0;
    TrackPrefix prefix = {prior, checkpoint, nprior, skip};
    return export_file(url,nu,token,nt,hash,nh,path,np,mime,nm,length,1,&prefix);
}

uint64_t ph_keep_track(const char *url, size_t nu, const char *token, size_t nt,
                       const char *hash, size_t nh, const char *path, size_t np,
                       const char *mime, size_t nm, uint64_t length) {
    if (!length || length > AUDIO_MAX || nh != 64 || nm < 7 || memcmp(mime, "audio/", 6)) return 0;
    return export_file(url,nu,token,nt,hash,nh,path,np,mime,nm,length,1,NULL);
}

// Parse the verified EPUB bytes directly. For audio retain only the verified
// file handle. read_piece checks file size and mtime before and after each read.
static int SDLCALL kept_worker(void *arg) {
    Transfer *r = arg;
    void *digest = ph_digest_start(r->limit);
    unsigned char *buf = malloc(r->verify_audio ? 524288 : r->limit);
    size_t offset = 0;
    while (digest && buf && offset < r->limit && !expired(r)) {
        size_t n = r->limit - offset;
        if (n > 524288) n = 524288;
        unsigned char *part = buf + (r->verify_audio ? 0 : offset);
        if (!read_piece(r->file,offset,(char *)part,n)) break;
        ph_digest_update(digest,part,n);
        offset += n;
    }
    int ok = offset == r->limit && ph_digest_finish(digest,r->tag);
    ph_digest_free(digest);
    if (r->verify_audio) {
        free(buf);
    } else {
        r->data = buf;
        r->length = offset;
        ph_close_file(r->file);
        r->file = 0;
    }
    SDL_AtomicSet(&r->status,ok ? 200 : -1);
    release(r);
    return 0;
}

static uint64_t verify_kept(const char *path, size_t np, const char *hash, size_t nh, uint64_t length, int audio) {
    if (!length || length > (audio ? AUDIO_MAX : KEPT_MAX) || nh != 64) return 0;
    Transfer *r = calloc(1,sizeof *r);
    if (!r) return 0;
    SDL_AtomicSet(&r->refs,2);
    r->verify_audio = audio;
    r->timeout_ms = audio ? 600000 : 45000;
    r->start = SDL_GetTicks64();
    r->limit = (size_t)length;
    memcpy(r->tag,hash,nh);
    r->file = ph_open_file(path,np);
    SDL_Thread *worker = NULL;
    if (ph_file_size(r->file) == length)
        worker = SDL_CreateThread(kept_worker,"Pagehound download",r);
    if (!worker) { release(r); release(r); return 0; }
    SDL_DetachThread(worker);
    return (uintptr_t)r;
}

uint64_t ph_read_kept(const char *path, size_t np, const char *hash, size_t nh, uint64_t length) {
    return verify_kept(path,np,hash,nh,length,0);
}

uint64_t ph_verify_track(const char *path, size_t np, const char *hash, size_t nh, uint64_t length) {
    return verify_kept(path,np,hash,nh,length,1);
}

// The UI owns the verification request until the track changes. The decoder
// borrows a separate reference on each play or seek and closes it as usual.
uint64_t ph_checked_file(uint64_t id) {
    Transfer *r = (Transfer *)(uintptr_t)id;
    if (!r || !r->verify_audio || SDL_AtomicGet(&r->status) != 200 || ph_file_size(r->file) != r->limit) return 0;
    SelectedFile *file = (SelectedFile *)(uintptr_t)r->file;
    SDL_AtomicIncRef(&file->refs);
    return r->file;
}

int32_t ph_export_progress(uint64_t id) {
    Transfer *r = (Transfer *)(uintptr_t)id;
    return r && r->save ? SDL_AtomicGet(&r->save->percent) : 0;
}

int32_t ph_publish(uint64_t id) {
    Transfer *r = (Transfer *)(uintptr_t)id;
    if (!r || !r->save || SDL_AtomicGet(&r->status) != 200 || SDL_AtomicGet(&r->cancelled)) return 0;
    return save_publish(r->save);
}

// Timing is validated in Blood against the downloaded EPUB. Stage the
// validated bytes with the same free-space floor and exclusive publication
// as a media download.
int32_t ph_save_timing(const char *path, size_t np, const uint8_t *data, size_t n) {
    if (!n || n > (32U << 20) || !np || np > 65535 || memchr(path, 0, np)) return 0;
    SaveFile *s = calloc(1, sizeof *s);
    if (!s) return 0;
#ifdef _WIN32
    s->file = INVALID_HANDLE_VALUE;
#else
    s->file = s->parent = -1;
#endif
    s->offline = 1;
    s->length = n;
    s->length_ok = s->tag_ok = s->type_ok = 1;
    int ok = save_open(s, path, np) == 1 && save_bytes(s, data, n, 0) &&
             save_flush(s) && save_publish(s) == 1;
    save_release(s);
    return ok;
}
