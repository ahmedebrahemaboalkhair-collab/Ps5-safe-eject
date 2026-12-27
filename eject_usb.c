#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/mount.h>
#include <errno.h>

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

void show_notify(const char *msg) {
    notify_request_t req;
    memset(&req, 0, sizeof(req));
    strncpy(req.message, msg, sizeof(req.message) - 1);
    sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
}

int main(void) {
    char path[32];
    int unmounted_count = 0;
    int busy_count = 0;

    // تفريغ البيانات العالقة في الذاكرة إلى الهارد
    sync();
    sleep(1);

    // فحص منافذ USB من usb0 إلى usb7 وفصلها بأمان (بدون إجبار)
    for (int i = 0; i < 8; i++) {
        snprintf(path, sizeof(path), "/mnt/usb%d", i);
        if (unmount(path, 0) == 0) {
            unmounted_count++;
        } else if (errno == EBUSY) {
            busy_count++;
        }
    }

    // إظهار إشعار بالنتيجة على شاشة الـ PS5
    if (unmounted_count > 0 && busy_count == 0) {
        show_notify("Safe Eject: USB drive(s) unmounted successfully.");
    } else if (unmounted_count > 0 && busy_count > 0) {
        show_notify("Safe Eject: Some USB drives unmounted, others are busy.");
    } else if (busy_count > 0) {
        show_notify("Safe Eject: Drive is busy! Close file manager/apps first.");
    } else {
        show_notify("Safe Eject: No mounted USB drive found.");
    }

    return 0;
}
