#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <unistd.h>
#include <errno.h>
#include <sys/mount.h>
#include <sys/param.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define PORT 8085
#define MAX_USB 8
#define BUF_SIZE 16384

typedef struct notify_request {
    char useless1[45];
    char message[3075];
} notify_request_t;

extern int sceKernelSendNotificationRequest(int, notify_request_t *, size_t, int);

static void notify(const char *fmt, ...) {
    notify_request_t req;
    memset(&req, 0, sizeof(req));
    va_list args;
    va_start(args, fmt);
    vsnprintf(req.message, sizeof(req.message) - 1, fmt, args);
    va_end(args);
    sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
}

static void send_all(int fd, const char *buf, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        ssize_t n = send(fd, buf + sent, len - sent, 0);
        if (n <= 0) break;
        sent += (size_t)n;
    }
}

static void send_http_response(int client_fd, const char *status, const char *body) {
    char header[512];
    size_t body_len = strlen(body);
    int hlen = snprintf(header, sizeof(header),
        "HTTP/1.1 %s\r\n"
        "Content-Type: text/html; charset=utf-8\r\n"
        "Content-Length: %zu\r\n"
        "Connection: close\r\n"
        "Cache-Control: no-store\r\n\r\n",
        status, body_len);
    if (hlen > 0) {
        send_all(client_fd, header, (size_t)hlen);
    }
    send_all(client_fd, body, body_len);
}

static int is_usb_mounted(int idx, struct statfs *out_st) {
    char path[32];
    snprintf(path, sizeof(path), "/mnt/usb%d", idx);
    struct statfs st;
    if (statfs(path, &st) != 0) {
        return 0;
    }
    if (strcmp(st.f_mntonname, path) != 0) {
        return 0;
    }
    if (out_st) {
        *out_st = st;
    }
    return 1;
}

static void build_html(char *out, size_t out_size, const char *status_msg, const char *status_class) {
    size_t off = 0;
    off += (size_t)snprintf(out + off, out_size - off,
        "<!DOCTYPE html>"
        "<html lang=\"ar\" dir=\"rtl\">"
        "<head>"
        "<meta charset=\"utf-8\">"
        "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
        "<title>Abu Al-Khair | PS5 Safe Eject</title>"
        "<style>"
        "body{margin:0;background:#0d0d0d;color:#f5f5f5;font-family:Tahoma,Arial,sans-serif;padding:20px;text-align:center}"
        ".wrap{max-width:720px;margin:0 auto}"
        ".brand{border:1px solid #d4af37;border-radius:16px;padding:18px;background:linear-gradient(145deg,#171717,#0a0a0a);margin-bottom:20px}"
        ".brand h1{margin:0;color:#d4af37;font-size:26px;letter-spacing:1px}"
        ".brand p{margin:6px 0 0;color:#ccc;font-size:14px}"
        ".alert{padding:12px 16px;border-radius:10px;margin-bottom:18px;font-weight:bold}"
        ".ok{background:#12361f;border:1px solid #2ecc71;color:#8ef0b4}"
        ".warn{background:#3d2f0c;border:1px solid #f1c40f;color:#ffe07d}"
        ".err{background:#3d1212;border:1px solid #e74c3c;color:#ff9e94}"
        ".card{background:#181818;border:1px solid #333;border-radius:14px;padding:16px;margin-bottom:12px;text-align:right;display:flex;justify-content:space-between;align-items:center;gap:12px;flex-wrap:wrap}"
        ".info h3{margin:0 0 6px;color:#fff;font-size:18px}"
        ".info span{display:inline-block;margin-left:10px;color:#bbb;font-size:13px}"
        ".btn{display:inline-block;padding:10px 18px;border-radius:10px;text-decoration:none;font-weight:bold;font-size:14px;border:none;cursor:pointer}"
        ".btn-eject{background:#d4af37;color:#111}"
        ".btn-ref{background:#2a2a2a;color:#fff;border:1px solid #555;margin:6px}"
        ".btn-exit{background:#5a1717;color:#ffd0d0;border:1px solid #a33;margin:6px}"
        ".empty{padding:28px;background:#161616;border:1px dashed #444;border-radius:14px;color:#aaa}"
        ".footer{margin-top:20px;color:#777;font-size:12px}"
        "</style>"
        "</head>"
        "<body><div class=\"wrap\">"
        "<div class=\"brand\">"
        "<h1>ABU AL-KHAIR GAMING SHOP</h1>"
        "<p>إدارة وفصل الهاردات الخارجية بأمان — PS5 Safe Eject</p>"
        "</div>");

    if (status_msg && status_msg[0] != '\0' && off < out_size) {
        off += (size_t)snprintf(out + off, out_size - off,
            "<div class=\"alert %s\">%s</div>",
            status_class ? status_class : "ok", status_msg);
    }

    int found = 0;
    for (int i = 0; i < MAX_USB && off < out_size - 512; i++) {
        struct statfs st;
        if (!is_usb_mounted(i, &st)) {
            continue;
        }
        found++;
        double total_gb = ((double)st.f_blocks * (double)st.f_bsize) / (1024.0 * 1024.0 * 1024.0);
        double free_gb  = ((double)st.f_bavail * (double)st.f_bsize) / (1024.0 * 1024.0 * 1024.0);
        double used_gb  = total_gb - free_gb;
        if (used_gb < 0) used_gb = 0;

        off += (size_t)snprintf(out + off, out_size - off,
            "<div class=\"card\">"
            "<div class=\"info\">"
            "<h3>/mnt/usb%d</h3>"
            "<span>النظام: <b>%s</b></span>"
            "<span>المساحة: <b>%.1f GB</b></span>"
            "<span>المتاح: <b>%.1f GB</b></span>"
            "<span>المستخدم: <b>%.1f GB</b></span>"
            "</div>"
            "<a class=\"btn btn-eject\" href=\"/eject?usb=%d\">فصل آمن</a>"
            "</div>",
            i, st.f_fstypename, total_gb, free_gb, used_gb, i);
    }

    if (found == 0 && off < out_size - 256) {
        off += (size_t)snprintf(out + off, out_size - off,
            "<div class=\"empty\">لا توجد هاردات أو فلاشات خارجية (exFAT/FAT32) متصلة حالياً.</div>");
    }

    if (off < out_size - 256) {
        off += (size_t)snprintf(out + off, out_size - off,
            "<div style=\"margin-top:18px\">"
            "<a class=\"btn btn-ref\" href=\"/\">تحديث القائمة</a>"
            "<a class=\"btn btn-exit\" href=\"/exit\">إغلاق البايلود</a>"
            "</div>"
            "<div class=\"footer\">Abu Al-Khair Safe Eject • Port %d</div>"
            "</div></body></html>",
            PORT);
    }
}

int main(void) {
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        notify("Abu Al-Khair Eject: Socket error (%d)", errno);
        return 1;
    }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(PORT);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        notify("Abu Al-Khair Eject: Port %d busy (%d)", PORT, errno);
        close(server_fd);
        return 1;
    }

    if (listen(server_fd, 4) < 0) {
        notify("Abu Al-Khair Eject: Listen error (%d)", errno);
        close(server_fd);
        return 1;
    }

    notify("Abu Al-Khair Safe Eject شغال على بورت %d", PORT);

    char *html = (char *)malloc(BUF_SIZE);
    if (!html) {
        close(server_fd);
        return 1;
    }

    int running = 1;
    while (running) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        int client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_len);
        if (client_fd < 0) {
            continue;
        }

        char req[1024];
        ssize_t n = recv(client_fd, req, sizeof(req) - 1, 0);
        if (n <= 0) {
            close(client_fd);
            continue;
        }
        req[n] = '\0';

        char status_msg[256] = "";
        const char *status_class = "ok";

        if (strncmp(req, "GET /exit", 9) == 0) {
            snprintf(html, BUF_SIZE,
                "<!DOCTYPE html><html lang=\"ar\" dir=\"rtl\"><head><meta charset=\"utf-8\">"
                "<title>Closed</title></head>"
                "<body style=\"background:#0d0d0d;color:#d4af37;font-family:Tahoma;text-align:center;padding:50px\">"
                "<h2>تم إغلاق Abu Al-Khair Safe Eject بنجاح</h2>"
                "</body></html>");
            send_http_response(client_fd, "200 OK", html);
            close(client_fd);
            notify("Abu Al-Khair Safe Eject: تم الإغلاق");
            running = 0;
            break;
        } else if (strncmp(req, "GET /eject?usb=", 15) == 0) {
            int idx = atoi(req + 15);
            if (idx < 0 || idx >= MAX_USB) {
                snprintf(status_msg, sizeof(status_msg), "رقم المنفذ غير صحيح.");
                status_class = "err";
            } else {
                char path[32];
                snprintf(path, sizeof(path), "/mnt/usb%d", idx);
                if (!is_usb_mounted(idx, NULL)) {
                    snprintf(status_msg, sizeof(status_msg), "الهارد %s غير متصل حالياً.", path);
                    status_class = "warn";
                } else {
                    sync();
                    if (unmount(path, 0) == 0) {
                        snprintf(status_msg, sizeof(status_msg), "تم فصل %s بأمان. يمكنك سحب الكابل الآن.", path);
                        status_class = "ok";
                        notify("تم فصل %s بأمان - Abu Al-Khair", path);
                    } else {
                        int err = errno;
                        if (err == EBUSY) {
                            snprintf(status_msg, sizeof(status_msg), "الهارد %s مشغول حالياً (EBUSY). أغلق أي تطبيق يستخدمه ثم حاول مجدداً.", path);
                            status_class = "warn";
                            notify("%s مشغول (EBUSY)", path);
                        } else {
                            snprintf(status_msg, sizeof(status_msg), "فشل فصل %s (خطأ رقم %d).", path, err);
                            status_class = "err";
                            notify("خطأ في فصل %s (%d)", path, err);
                        }
                    }
                }
            }
        }

        build_html(html, BUF_SIZE, status_msg, status_class);
        send_http_response(client_fd, "200 OK", html);
        close(client_fd);
    }

    free(html);
    close(server_fd);
    return 0;
}
