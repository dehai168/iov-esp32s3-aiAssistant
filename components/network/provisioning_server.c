#include "provisioning_server.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "esp_check.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "nvs_config.h"
#include "wifi_manager.h"
#include "wifi_state_utils.h"

static const char *TAG = "prov_server";
static httpd_handle_t s_server;

static const char *s_page_html =
    "<!doctype html><html><head><meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>WiFi Setup</title>"
    "<style>body{font-family:sans-serif;background:#f7f3ea;padding:20px;}form,.card{background:#fff;padding:16px;border-radius:12px;max-width:360px;margin:auto;}input,select{width:100%;padding:10px;margin:8px 0;}button{width:100%;padding:10px;background:#e85d3f;color:#fff;border:0;border-radius:8px;}small{color:#666}#status{max-width:360px;margin:12px auto;color:#444}#wifi_state{max-width:360px;margin:12px auto;padding:12px;background:#fff;border-radius:12px;color:#333}</style>"
    "</head><body><form method='POST' action='/configure'>"
    "<h2>Configure WiFi</h2><small>Select a network or type one manually.</small>"
    "<select id='ssid_list' onchange='document.getElementById(\"ssid\").value=this.value'><option value=''>Scanning...</option></select>"
    "<input id='ssid' name='ssid' placeholder='SSID'/>"
    "<input name='password' type='password' placeholder='Password'/>"
    "<button type='submit'>Save and Connect</button></form><div id='status'>Device portal is ready.</div><div id='wifi_state' class='card'>Waiting for WiFi setup.</div>"
    "<script>"
    "function renderState(data){const box=document.getElementById('wifi_state');"
    "if(data.status==='connected'){box.textContent='Connected to '+data.ssid+' at '+data.ip;return;}"
    "if(data.status==='connecting'){box.textContent='Connecting to '+(data.ssid||'selected WiFi')+'...';return;}"
    "if(data.status==='failed'){box.textContent='Connection failed for '+(data.ssid||'selected WiFi')+'. Please check the password and try again.';return;}"
    "box.textContent='Portal ready. Connect this device to your home WiFi.';}"
    "function loadScan(){fetch('/api/scan').then(r=>r.json()).then(list=>{const sel=document.getElementById('ssid_list');sel.innerHTML='<option value=\"\">Choose WiFi</option>';list.forEach(item=>{const o=document.createElement('option');o.value=item.ssid;o.textContent=item.ssid+' ('+item.rssi+' dBm)';sel.appendChild(o);});document.getElementById('status').textContent='Found '+list.length+' networks';}).catch(()=>{document.getElementById('status').textContent='Scan failed. Enter SSID manually.';});}"
    "function pollStatus(){fetch('/api/status').then(r=>r.json()).then(renderState).catch(()=>{});}"
    "loadScan();pollStatus();setInterval(pollStatus,2000);"
    "</script>"
    "</body></html>";

static const char *s_connecting_page_html =
    "<!doctype html><html><head><meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>Connecting</title>"
    "<style>body{font-family:sans-serif;background:#f7f3ea;padding:20px}.card{background:#fff;padding:16px;border-radius:12px;max-width:360px;margin:auto}#state{margin-top:12px;color:#444}</style>"
    "</head><body><div class='card'><h2>Connecting Device</h2><p>The board has saved your WiFi settings and is trying to join the target network.</p><div id='state'>Waiting for status...</div></div>"
    "<script>"
    "function refresh(){fetch('/api/status').then(r=>r.json()).then(data=>{const box=document.getElementById('state');"
    "if(data.status==='connected'){box.textContent='Connected to '+data.ssid+' at '+data.ip+'. You can return to the device now.';return;}"
    "if(data.status==='failed'){box.textContent='Connection failed for '+(data.ssid||'selected WiFi')+'. Go back and submit the password again.';return;}"
    "if(data.status==='connecting'){box.textContent='Connecting to '+(data.ssid||'selected WiFi')+'...';return;}"
    "box.textContent='Portal is ready for WiFi setup.';}).catch(()=>{});}"
    "refresh();setInterval(refresh,2000);"
    "</script></body></html>";

typedef struct {
    char json[768];
    size_t len;
    bool first;
} wifi_scan_json_ctx_t;

static esp_err_t root_get_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_send(req, s_page_html, HTTPD_RESP_USE_STRLEN);
}

static char from_hex(char c)
{
    if ((c >= '0') && (c <= '9')) {
        return (char)(c - '0');
    }
    c = (char)tolower((unsigned char)c);
    if ((c >= 'a') && (c <= 'f')) {
        return (char)(10 + c - 'a');
    }
    return 0;
}

static void url_decode_inplace(char *text)
{
    char *src = text;
    char *dst = text;

    while ((src != NULL) && (*src != '\0')) {
        if ((*src == '%') && isxdigit((unsigned char)src[1]) && isxdigit((unsigned char)src[2])) {
            *dst++ = (char)((from_hex(src[1]) << 4) | from_hex(src[2]));
            src += 3;
        } else if (*src == '+') {
            *dst++ = ' ';
            ++src;
        } else {
            *dst++ = *src++;
        }
    }
    *dst = '\0';
}

static void form_get_value(const char *body, const char *key, char *out, size_t out_size)
{
    const char *start;
    const char *end;
    size_t key_len;

    if ((body == NULL) || (key == NULL) || (out == NULL) || (out_size == 0U)) {
        return;
    }

    key_len = strlen(key);
    start = strstr(body, key);
    if (start == NULL) {
        out[0] = '\0';
        return;
    }
    start += key_len;
    end = strchr(start, '&');
    if (end == NULL) {
        end = body + strlen(body);
    }
    size_t len = (size_t)(end - start);
    if (len >= out_size) {
        len = out_size - 1U;
    }
    memcpy(out, start, len);
    out[len] = '\0';
    url_decode_inplace(out);
}

static void wifi_scan_json_callback(const char *ssid, int8_t rssi, void *user_ctx)
{
    wifi_scan_json_ctx_t *ctx = (wifi_scan_json_ctx_t *)user_ctx;
    if ((ctx == NULL) || (ssid == NULL) || (ssid[0] == '\0')) {
        return;
    }

    int written = snprintf(ctx->json + ctx->len,
                           sizeof(ctx->json) - ctx->len,
                           "%s{\"ssid\":\"%s\",\"rssi\":%d}",
                           ctx->first ? "" : ",",
                           ssid,
                           rssi);
    if (written > 0) {
        ctx->len += (size_t)written;
        ctx->first = false;
    }
}

static esp_err_t scan_get_handler(httpd_req_t *req)
{
    wifi_scan_json_ctx_t ctx = {
        .json = "[",
        .len = 1U,
        .first = true,
    };

    esp_err_t err = wifi_scan(wifi_scan_json_callback, &ctx);
    if (err != ESP_OK) {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "scan failed");
    }

    if (ctx.len < sizeof(ctx.json) - 2U) {
        ctx.json[ctx.len++] = ']';
        ctx.json[ctx.len] = '\0';
    }

    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, ctx.json);
}

static esp_err_t status_get_handler(httpd_req_t *req)
{
    const wifi_state_t *state = wifi_get_state();
    char json[256];
    char escaped_ssid[80];

    wifi_json_escape_string((state != NULL) ? state->ssid : "", escaped_ssid, sizeof(escaped_ssid));

    int written = snprintf(json,
                           sizeof(json),
                           "{\"status\":\"%s\",\"ssid\":\"%s\",\"ip\":\"%s\",\"provisioning\":%s,\"reason\":%ld}",
                           wifi_portal_status_text(state),
                           escaped_ssid,
                           (state != NULL) ? state->ipv4 : "0.0.0.0",
                           ((state != NULL) && state->provisioning_enabled) ? "true" : "false",
                           (long)((state != NULL) ? state->last_disconnect_reason : 0L));
    if ((written < 0) || ((size_t)written >= sizeof(json))) {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "status encode failed");
    }

    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, json);
}

static esp_err_t configure_post_handler(httpd_req_t *req)
{
    char body[256];
    char ssid[33];
    char password[65];
    int received = httpd_req_recv(req, body, sizeof(body) - 1);
    if (received <= 0) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "invalid body");
    }
    body[received] = '\0';

    form_get_value(body, "ssid=", ssid, sizeof(ssid));
    form_get_value(body, "password=", password, sizeof(password));

    if (ssid[0] == '\0') {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "ssid required");
    }

    ESP_LOGI(TAG, "Received WiFi config for SSID: %s", ssid);
    ESP_ERROR_CHECK_WITHOUT_ABORT(nvs_save_wifi_config(ssid, password));
    ESP_ERROR_CHECK_WITHOUT_ABORT(wifi_connect(ssid, password));

    httpd_resp_set_type(req, "text/html");
    return httpd_resp_sendstr(req, s_connecting_page_html);
}

static esp_err_t redirect_to_root_handler(httpd_req_t *req, httpd_err_code_t err)
{
    (void)err;
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", "/");
    return httpd_resp_send(req, "Redirecting to portal", HTTPD_RESP_USE_STRLEN);
}

static const httpd_uri_t s_root_uri = {
    .uri = "/",
    .method = HTTP_GET,
    .handler = root_get_handler,
};

static const httpd_uri_t s_config_uri = {
    .uri = "/configure",
    .method = HTTP_POST,
    .handler = configure_post_handler,
};

static const httpd_uri_t s_scan_uri = {
    .uri = "/api/scan",
    .method = HTTP_GET,
    .handler = scan_get_handler,
};

static const httpd_uri_t s_status_uri = {
    .uri = "/api/status",
    .method = HTTP_GET,
    .handler = status_get_handler,
};

static const httpd_uri_t s_android_uri = {
    .uri = "/generate_204",
    .method = HTTP_GET,
    .handler = root_get_handler,
};

static const httpd_uri_t s_ios_uri = {
    .uri = "/hotspot-detect.html",
    .method = HTTP_GET,
    .handler = root_get_handler,
};

static const httpd_uri_t s_msft_uri = {
    .uri = "/ncsi.txt",
    .method = HTTP_GET,
    .handler = root_get_handler,
};

esp_err_t provisioning_server_start(void)
{
    if (s_server != NULL) {
        return ESP_OK;
    }

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_open_sockets = 7;
    config.lru_purge_enable = true;

    ESP_RETURN_ON_ERROR(httpd_start(&s_server, &config), TAG, "http server start failed");
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(s_server, &s_root_uri), TAG, "register root uri failed");
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(s_server, &s_config_uri), TAG, "register config uri failed");
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(s_server, &s_scan_uri), TAG, "register scan uri failed");
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(s_server, &s_status_uri), TAG, "register status uri failed");
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(s_server, &s_android_uri), TAG, "register android uri failed");
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(s_server, &s_ios_uri), TAG, "register ios uri failed");
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(s_server, &s_msft_uri), TAG, "register msft uri failed");
    ESP_RETURN_ON_ERROR(httpd_register_err_handler(s_server, HTTPD_404_NOT_FOUND, redirect_to_root_handler), TAG, "register 404 redirect failed");
    ESP_LOGI(TAG, "Provisioning server started");
    return ESP_OK;
}

esp_err_t provisioning_server_stop(void)
{
    if (s_server == NULL) {
        return ESP_OK;
    }
    ESP_RETURN_ON_ERROR(httpd_stop(s_server), TAG, "http server stop failed");
    s_server = NULL;
    return ESP_OK;
}
