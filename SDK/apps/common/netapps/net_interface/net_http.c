#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".net_interface.data.bss")
#pragma data_seg(".net_interface.data")
#pragma const_seg(".net_interface.text.const")
#pragma code_seg(".net_interface.text")
#endif
#include "net_http.h"
#include <string.h>

#if NET_INTERFACE_EN
#define LOG_TAG_CONST       NET_INTERFACE
#define LOG_TAG             "[NET_INTERFACE_HTTP]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"

#define NET_HTTP_TIMEOUT_MS         (5000)
#define NET_HTTP_INIT_BODY_SIZE     (2 * 1024)
#define NET_HTTP_MAX_BODY_SIZE      (512 * 1024)

/*
 * Grow the receive buffer and append one piece of body data.
 *
 * net_interface_realloc() is used here so that malloc/realloc/free always stay
 * in the same heap. The library default callback (httpin_default_cb) grows this
 * buffer with its internal allocator, which corrupts the PSRAM heap.
 */
static int net_http_body_append(http_body_obj *body, const void *buf, unsigned int size)
{
    unsigned int need;
    unsigned int new_len;
    char *new_buf = NULL;

    need = body->recv_len + size;
    if (need > NET_HTTP_MAX_BODY_SIZE) {
        log_error("body too large: %u\n", need);
        return -1;
    }

    if (need > body->buf_len) {
        new_len = body->buf_len;
        while (new_len < need) {
            new_len = (new_len > NET_HTTP_MAX_BODY_SIZE / 2) ?
                      NET_HTTP_MAX_BODY_SIZE : (new_len * 2);
        }
        new_buf = (char *)net_interface_realloc(body->p, new_len);
        if (new_buf == NULL) {
            log_error("body realloc failed: %u\n", new_len);
            return -1;
        }
        body->p = new_buf;
        body->buf_len = new_len;
    }

    memcpy(body->p + body->recv_len, buf, size);
    body->recv_len += size;

    return 0;
}

/*
 * Terminate the body and, for a chunked response, decode it in place.
 *
 * The library default callback ignores the length returned by the chunked
 * decoder, leaving recv_len at the raw (framed) length. Restore the real
 * length here so the caller gets a clean body without chunk headers.
 */
static int net_http_body_finish(httpcli_ctx *ctx, http_body_obj *body)
{
    char *new_buf = NULL;
    int decoded_len = 0;

    if (body->recv_len + 1 > body->buf_len) {
        new_buf = (char *)net_interface_realloc(body->p, body->recv_len + 1);
        if (new_buf == NULL) {
            log_error("body realloc failed: %u\n", body->recv_len + 1);
            return -1;
        }
        body->p = new_buf;
        body->buf_len = body->recv_len + 1;
    }
    body->p[body->recv_len] = '\0';

    /* An empty chunked body is valid, and the decoder treats length 0 as an
     * error, so only decode when some data was received. */
    if (body->recv_len > 0 && ctx != NULL && strcmp(ctx->transfer_encoding, "chunked") == 0) {
        decoded_len = transfer_chunked_analysis(body->p, body->recv_len);
        if (decoded_len < 0) {
            log_error("chunked body decode failed\n");
            return -1;
        }
        body->recv_len = (unsigned int)decoded_len;
        body->p[body->recv_len] = '\0';
    }

    return 0;
}

static int net_http_body_cb(void *_ctx, void *buf, unsigned int size, void *priv,
                            httpin_status status)
{
    http_body_obj *body = (http_body_obj *)priv;

    if (body == NULL || body->p == NULL) {
        return -1;
    }

    switch (status) {
    case HTTPIN_PROGRESS:
        return net_http_body_append(body, buf, size);
    case HTTPIN_FINISHED:
        return net_http_body_finish((httpcli_ctx *)_ctx, body);
    case HTTPIN_HEADER:
    case HTTPIN_ABORT:
    case HTTPIN_ERROR:
    case HTTPIN_NON_BLOCK:
    default:
        /* An empty body (Content-Length: 0 / 204) is a valid response. */
        return 0;
    }
}

static httpcli_ctx *net_http_ctx_create(const char *url, http_body_obj *body)
{
    httpcli_ctx *ctx = NULL;

    memset(body, 0, sizeof(*body));

    ctx = (httpcli_ctx *)net_interface_calloc(1, sizeof(*ctx));
    if (ctx == NULL) {
        log_error("ctx calloc failed\n");
        return NULL;
    }

    body->buf_len = NET_HTTP_INIT_BODY_SIZE;
    body->buf_count = 1;
    body->p = (char *)net_interface_malloc(body->buf_len);
    if (body->p == NULL) {
        log_error("body malloc failed: %u\n", body->buf_len);
        net_interface_free(ctx);
        return NULL;
    }

    ctx->url = url;
    ctx->timeout_millsec = NET_HTTP_TIMEOUT_MS;
    ctx->priv = body;
    ctx->cb = net_http_body_cb;
    ctx->connection = "close";
    ctx->data_format = "application/json";

    return ctx;
}

static void net_http_ctx_release(httpcli_ctx *ctx, http_body_obj *body)
{
    if (ctx != NULL) {
        httpcli_close(ctx);
        net_interface_free(ctx);
    }

    if (body->p != NULL) {
        net_interface_free(body->p);
        body->p = NULL;
    }
}

/* response is allocated with net_interface_malloc(), the caller releases it
 * with net_interface_free(). */
static int net_http_copy_response(const http_body_obj *body, char **response)
{
    unsigned int len = body->recv_len;
    char *buf = NULL;

    if (response == NULL) {
        return 0;
    }

    buf = (char *)net_interface_malloc(len + 1);
    if (buf == NULL) {
        log_error("response malloc failed: %u\n", len + 1);
        return -1;
    }

    if (len > 0) {
        memcpy(buf, body->p, len);
    }
    buf[len] = '\0';
    *response = buf;

    return 0;
}

/* The query string may carry credentials, only log scheme://host/path. */
static void net_http_log_url(const char *url)
{
    const char *query = strchr(url, '?');
    int len = (query != NULL) ? (int)(query - url) : (int)strlen(url);

    log_info("http request: %.*s\n", len, url);
}

int net_http_get_request(const char *url, char **response)
{
    http_body_obj body;
    httpcli_ctx *ctx = NULL;
    int ret = 0;

    if (response != NULL) {
        *response = NULL;
    }
    if (url == NULL) {
        log_error("url is NULL\n");
        return -1;
    }
    net_http_log_url(url);

    ctx = net_http_ctx_create(url, &body);
    if (ctx == NULL) {
        return -1;
    }

    ret = httpcli_get(ctx);
    if (ret != HERROR_OK) {
        log_error("http get failed: %d\n", ret);
    } else if (net_http_copy_response(&body, response) != 0) {
        ret = -1;
    } else {
        log_info("http get ok, %u bytes\n", body.recv_len);
    }

    net_http_ctx_release(ctx, &body);

    return ret;
}

int net_http_post_request(const char *url, const char *data, int data_len, char **response)
{
    http_body_obj body;
    httpcli_ctx *ctx = NULL;
    int ret = 0;

    if (response != NULL) {
        *response = NULL;
    }
    if (url == NULL) {
        log_error("url is NULL\n");
        return -1;
    }
    if (data_len < 0 || (data == NULL && data_len > 0)) {
        log_error("invalid post data\n");
        return -1;
    }
    net_http_log_url(url);

    ctx = net_http_ctx_create(url, &body);
    if (ctx == NULL) {
        return -1;
    }

    if (data != NULL && data_len > 0) {
        ctx->post_data = data;
        ctx->data_len = data_len;
    } else {
        log_info("http post without body\n");
    }

    ret = httpcli_post(ctx);
    if (ret != HERROR_OK) {
        log_error("http post failed: %d\n", ret);
    } else if (net_http_copy_response(&body, response) != 0) {
        ret = -1;
    } else {
        log_info("http post ok, %u bytes\n", body.recv_len);
    }

    net_http_ctx_release(ctx, &body);

    return ret;
}

#endif //NET_INTERFACE_EN
