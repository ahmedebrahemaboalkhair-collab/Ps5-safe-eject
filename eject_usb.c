#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/mount.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define PORT 8085
#define BUF_SIZE 16384

typedef struct {
    int type;
    int req_id;
    int priority;
    int msg_id;
    int target_id;
    int user_id;
    int unk1;
    int unk2;
    int app_id;
    int error_num;
    int unk3;
    char use_icon_image_uri;
    char message[1024];
    char uri[1024];
    char unkstr[1024];
} notify_request_t;

extern int sceKernelSendNotificationRequest(int device, notify_request_t *req, size_t size, int blocking);

static int g_running = 1;

static void show_notify(const char *msg) {
    notify_request_t req;
    memset(&req, 0, sizeof(req));
    strncpy(req.message, msg, sizeof(req.message) - 1);
    sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
}

static void send_http(int client_fd, const char *body) {
    char header[512];
    int body_len = (int)strlen(body);
    int header_len = snprintf(header, sizeof(header),
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: text/html; charset=utf-8\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n\r\n",
        body_len);
    send(client_fd, header, header_len, 0);
    send(client_fd, body, body_len, 0);
}

static int is_usb_mounted(const char *path, struct statfs *sfs) {
    struct statfs root_sfs;
    if (statfs("/", &root_sfs) != 0) return 0;
    if (statfs(path, sfs) != 0) return 0;
    // التأكد أن المسار فعلاً هارد مربوط وليس مجرد مجلد فارغ داخل النظام
    if (strcmp(sfs->f_mntonname, path) == 0) {
        return 1;
    }
    return 0;
}

static void build_page(char *out, size_t out_size, const char *status_msg, const char *status_color) {
    int pos = snprintf(out, out_size,
        "<!DOCTYPE html><html lang='ar' dir='rtl'><head>"
        "<meta charset='utf-8'>"
        "<meta name='viewport' content='width=device-width,initial-scale=1'>"
        "<title>PS5 Safe Eject</title>"
        "<style>"
        "body{font-family:Arial,sans-serif;background:#0d1117;color:#e6edf3;margin:0;padding:20px;text-align:center}"
        ".card{max-width:480px;margin:15px auto;background:#161b22;border:1px solid #30363d;border-radius:12px;padding:18px}"
        "h1{font-size:22px;margin:0 0 10px;color:#58a6ff}"
        ".msg{padding:10px;border-radius:8px;margin-bottom:14px;font-weight:bold;background:%s;color:#fff}"
        ".drive{background:#0d1117;border:1px solid #30363d;border-radius:10px;padding:14px;margin:10px 0}"
        ".btn{display:inline-block;padding:10px 18px;border-radius:8px;text-decoration:none;font-weight:bold;margin-top:8px;color:#fff}"
        ".eject{background:#da3633}.refresh{background:#238636}.stop{background:#6e7681}"
        ".info{font-size:13px;color:#8b949e;margin-top:4px}"
        "</style></head><body>"
        "<div class='card'><h1>PS5 Safe Eject Manager</h1>",
        status_color ? status_color : "transparent");

    if (status_msg && status_msg[0] != '\0') {
        pos += snprintf(out + pos, out_size - pos, "<div class='msg'>%s</div>", status_msg);
    }

    int found = 0;
    for (int i = 0; i < 8; i++) {
        char path[32];
        struct statfs sfs;
        snprintf(path, sizeof(path), "/mnt/usb%d", i);
        if (is_usb_mounted(path, &sfs)) {
            found++;
            double total_gb = (double)(sfs.f_blocks * sfs.f_bsize) / (1024.0 * 1024.0 * 1024.0);
            double free_gb  = (double)(sfs.f_bavail * sfs.f_bsize) / (1024.0 * 1024.0 * 1024.0);
            pos += snprintf(out + pos, out_size - pos,
                "<div class='drive'>"
                "<div><strong>USB %d</strong> (%s)</div>"
                "<div class='info'>النظام: %s | المتاح: %.1f GB من %.1f GB</div>"
                "<a class='btn eject' href='/eject?usb=%d'>فصل الهارد بأمان</a>"
                "</div>",
                i, path, sfs.f_fstypename, free_gb, total_gb, i);
        }
    }

    if (!found) {
        pos += snprintf(out + pos, out_size - pos,
            "<div class='drive'>لا يوجد هارد أو فلاشة (exFAT/FAT32) متصلة حالياً.</div>");
    }

    pos += snprintf(out + pos, out_size - pos,
        "<div style='margin-top:16px'>"
        "<a class='btn refresh' href='/'>تحديث القائمة</a> "
        "<a class='btn stop' href='/exit'>إغلاق الأداة</a>"
        "</div>"
        "<div class='info' style='margin-top:12px'>ملاحظة: هارد التخزين الموسع للألعاب (Extended Storage) يُفصل من إعدادات النظام الرسمية.</div>"
        "</div></body></html>");
}

int main(void) {
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        show_notify("Safe Eject: Failed to create server socket.");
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
        show_notify("Safe Eject: Port 8085 busy.");
        close(server_fd);
        return 1;
    }

    if (listen(server_fd, 5) < 0) {
        close(server_fd);
        return 1;
    }

    show_notify("Safe Eject UI Ready! Open browser: http://PS5_IP:8085");

    char req[2048];
    char page[BUF_SIZE];

    while (g_running) {
        int client_fd = accept(server_fd, NULL, NULL);
        if (client_fd < 0) continue;

        memset(req, 0, sizeof(req));
        recv(client_fd, req, sizeof(req) - 1, 0);

        char status_msg[256] = "";
        const char *status_color = "transparent";

        if (strncmp(req, "GET /eject?usb=", 15) == 0) {
            int usb_idx = atoi(req + 15);
            if (usb_idx >= 0 && usb_idx < 8) {
                char path[32];
                snprintf(path, sizeof(path), "/mnt/usb%d", usb_idx);

                sync();
                sleep(1);

                if (unmount(path, 0) == 0) {
                    snprintf(status_msg, sizeof(status_msg),
                        "تم فصل الهارد (%s) بأمان، يمكنك سحب الكابل الآن.", path);
                    status_color = "#238636";
                    show_notify("Safe Eject: Drive unmounted successfully.");
                } else if (errno == EBUSY) {
                    snprintf(status_msg, sizeof(status_msg),
                        "الهارد (%s) مشغول! أغلق مدير الملفات أو أي تطبيق مفتوح وحاول مجدداً.", path);
                    status_color = "#9e6a03";
                    show_notify("Safe Eject: Drive is busy!");
                } else {
                    snprintf(status_msg, sizeof(status_msg),
                        "تعذر فصل (%s) - تأكد أنه متصل (كود الخطأ: %d).", path, errno);
                    status_color = "#da3633";
                }
            }
        } else if (strncmp(req, "GET /exit", 9) == 0) {
            g_running = 0;
            snprintf(page, sizeof(page),
                "<!DOCTYPE html><html lang='ar' dir='rtl'><head><meta charset='utf-8'></head>"
                "<body style='background:#0d1117;color:#e6edf3;font-family:Arial;text-align:center;padding:40px'>"
                "<h2>تم إغلاق أداة Safe Eject بنجاح.</h2></body></html>");
            send_http(client_fd, page);
            close(client_fd);
            show_notify("Safe Eject UI stopped.");
            break;
        }

        build_page(page, sizeof(page), status_msg, status_color);
        send_http(client_fd, page);
        close(client_fd);
    }

    close(server_fd);
    return 0;
}
