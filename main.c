#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <unistd.h>
#include <errno.h>
#include <ctype.h>
#include <sys/mount.h>
#include <sys/param.h>

#include <SDL2/SDL.h>

#define MAX_USB 8
#define SCREEN_W 1280
#define SCREEN_H 720

typedef struct notify_request {
    char useless1[45];
    char message[3075];
} notify_request_t;

extern int sceKernelSendNotificationRequest(int, notify_request_t *, size_t, int);

static void ps5_notify(const char *fmt, ...) {
    notify_request_t req;
    memset(&req, 0, sizeof(req));
    va_list args;
    va_start(args, fmt);
    vsnprintf(req.message, sizeof(req.message) - 1, fmt, args);
    va_end(args);
    sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
}

typedef struct {
    int index;
    char path[32];
    char fstype[32];
    double total_gb;
    double free_gb;
    double used_gb;
} UsbDrive;

static int scan_usb_drives(UsbDrive *drives, int max_drives) {
    int count = 0;
    for (int i = 0; i < MAX_USB && count < max_drives; i++) {
        char path[32];
        snprintf(path, sizeof(path), "/mnt/usb%d", i);
        struct statfs st;
        if (statfs(path, &st) != 0) continue;
        if (strcmp(st.f_mntonname, path) != 0) continue;

        UsbDrive *d = &drives[count++];
        d->index = i;
        snprintf(d->path, sizeof(d->path), "%s", path);
        snprintf(d->fstype, sizeof(d->fstype), "%s", st.f_fstypename);
        d->total_gb = ((double)st.f_blocks * (double)st.f_bsize) / (1024.0 * 1024.0 * 1024.0);
        d->free_gb  = ((double)st.f_bavail * (double)st.f_bsize) / (1024.0 * 1024.0 * 1024.0);
        d->used_gb  = d->total_gb - d->free_gb;
        if (d->used_gb < 0) d->used_gb = 0;
    }
    return count;
}

/* Minimal 5x7 bitmap font (ASCII uppercase, digits, punctuation) */
static const uint8_t *get_glyph(char c) {
    static const uint8_t G_SPACE[7] = {0,0,0,0,0,0,0};
    static const uint8_t G_A[7] = {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11};
    static const uint8_t G_B[7] = {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E};
    static const uint8_t G_C[7] = {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E};
    static const uint8_t G_D[7] = {0x1C,0x12,0x11,0x11,0x11,0x12,0x1C};
    static const uint8_t G_E[7] = {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F};
    static const uint8_t G_F[7] = {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10};
    static const uint8_t G_G[7] = {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F};
    static const uint8_t G_H[7] = {0x11,0x11,0x11,0x1F,0x11,0x11,0x11};
    static const uint8_t G_I[7] = {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E};
    static const uint8_t G_J[7] = {0x07,0x02,0x02,0x02,0x12,0x12,0x0C};
    static const uint8_t G_K[7] = {0x11,0x12,0x14,0x18,0x14,0x12,0x11};
    static const uint8_t G_L[7] = {0x10,0x10,0x10,0x10,0x10,0x10,0x1F};
    static const uint8_t G_M[7] = {0x11,0x1B,0x15,0x15,0x11,0x11,0x11};
    static const uint8_t G_N[7] = {0x11,0x19,0x15,0x13,0x11,0x11,0x11};
    static const uint8_t G_O[7] = {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E};
    static const uint8_t G_P[7] = {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10};
    static const uint8_t G_Q[7] = {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D};
    static const uint8_t G_R[7] = {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11};
    static const uint8_t G_S[7] = {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E};
    static const uint8_t G_T[7] = {0x1F,0x04,0x04,0x04,0x04,0x04,0x04};
    static const uint8_t G_U[7] = {0x11,0x11,0x11,0x11,0x11,0x11,0x0E};
    static const uint8_t G_V[7] = {0x11,0x11,0x11,0x11,0x11,0x0A,0x04};
    static const uint8_t G_W[7] = {0x11,0x11,0x11,0x15,0x15,0x1B,0x11};
    static const uint8_t G_X[7] = {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11};
    static const uint8_t G_Y[7] = {0x11,0x11,0x0A,0x04,0x04,0x04,0x04};
    static const uint8_t G_Z[7] = {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F};
    static const uint8_t G_0[7] = {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E};
    static const uint8_t G_1[7] = {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E};
    static const uint8_t G_2[7] = {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F};
    static const uint8_t G_3[7] = {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E};
    static const uint8_t G_4[7] = {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02};
    static const uint8_t G_5[7] = {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E};
    static const uint8_t G_6[7] = {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E};
    static const uint8_t G_7[7] = {0x1F,0x01,0x02,0x04,0x08,0x08,0x08};
    static const uint8_t G_8[7] = {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E};
    static const uint8_t G_9[7] = {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C};
    static const uint8_t G_DASH[7]  = {0x00,0x00,0x00,0x1F,0x00,0x00,0x00};
    static const uint8_t G_SLASH[7] = {0x01,0x02,0x02,0x04,0x08,0x08,0x10};
    static const uint8_t G_COLON[7] = {0x00,0x04,0x04,0x00,0x04,0x04,0x00};
    static const uint8_t G_DOT[7]   = {0x00,0x00,0x00,0x00,0x00,0x06,0x06};
    static const uint8_t G_LBR[7]   = {0x0E,0x08,0x08,0x08,0x08,0x08,0x0E};
    static const uint8_t G_RBR[7]   = {0x0E,0x02,0x02,0x02,0x02,0x02,0x0E};
    static const uint8_t G_LP[7]    = {0x02,0x04,0x08,0x08,0x08,0x04,0x02};
    static const uint8_t G_RP[7]    = {0x08,0x04,0x02,0x02,0x02,0x04,0x08};
    static const uint8_t G_PIPE[7]  = {0x04,0x04,0x04,0x04,0x04,0x04,0x04};
    static const uint8_t G_EXCL[7]  = {0x04,0x04,0x04,0x04,0x04,0x00,0x04};

    c = (char)toupper((unsigned char)c);
    switch (c) {
        case 'A': return G_A; case 'B': return G_B; case 'C': return G_C; case 'D': return G_D;
        case 'E': return G_E; case 'F': return G_F; case 'G': return G_G; case 'H': return G_H;
        case 'I': return G_I; case 'J': return G_J; case 'K': return G_K; case 'L': return G_L;
        case 'M': return G_M; case 'N': return G_N; case 'O': return G_O; case 'P': return G_P;
        case 'Q': return G_Q; case 'R': return G_R; case 'S': return G_S; case 'T': return G_T;
        case 'U': return G_U; case 'V': return G_V; case 'W': return G_W; case 'X': return G_X;
        case 'Y': return G_Y; case 'Z': return G_Z;
        case '0': return G_0; case '1': return G_1; case '2': return G_2; case '3': return G_3;
        case '4': return G_4; case '5': return G_5; case '6': return G_6; case '7': return G_7;
        case '8': return G_8; case '9': return G_9;
        case '-': return G_DASH; case '/': return G_SLASH; case ':': return G_COLON;
        case '.': return G_DOT; case '[': return G_LBR; case ']': return G_RBR;
        case '(': return G_LP; case ')': return G_RP; case '|': return G_PIPE;
        case '!': return G_EXCL;
        default: return G_SPACE;
    }
}

static void draw_text(SDL_Renderer *r, int x, int y, int scale, SDL_Color col, const char *text) {
    SDL_SetRenderDrawColor(r, col.r, col.g, col.b, col.a);
    int cx = x;
    for (const char *p = text; *p; p++) {
        const uint8_t *g = get_glyph(*p);
        for (int row = 0; row < 7; row++) {
            for (int bit = 0; bit < 5; bit++) {
                if (g[row] & (1 << (4 - bit))) {
                    SDL_Rect px = { cx + bit * scale, y + row * scale, scale, scale };
                    SDL_RenderFillRect(r, &px);
                }
            }
        }
        cx += 6 * scale;
    }
}

static void draw_rect_border(SDL_Renderer *r, SDL_Rect rect, SDL_Color fill, SDL_Color border) {
    SDL_SetRenderDrawColor(r, fill.r, fill.g, fill.b, fill.a);
    SDL_RenderFillRect(r, &rect);
    SDL_SetRenderDrawColor(r, border.r, border.g, border.b, border.a);
    SDL_RenderDrawRect(r, &rect);
}

int main(void) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) < 0) {
        ps5_notify("Abu Al-Khair: SDL Init failed");
        return 1;
    }

    SDL_Window *win = SDL_CreateWindow(
        "Abu Al-Khair Safe Eject",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        SCREEN_W, SCREEN_H,
        SDL_WINDOW_SHOWN
    );
    if (!win) {
        ps5_notify("Abu Al-Khair: Window failed");
        SDL_Quit();
        return 1;
    }

    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) {
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    }

    SDL_GameController *pad = NULL;
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        if (SDL_IsGameController(i)) {
            pad = SDL_GameControllerOpen(i);
            if (pad) break;
        }
    }

    UsbDrive drives[MAX_USB];
    int drive_count = scan_usb_drives(drives, MAX_USB);
    int selected = 0;
    char status[160] = "READY - USE D-PAD AND [X] TO SAFE EJECT";
    int status_type = 0; /* 0=info, 1=ok, 2=warn/err */

    SDL_Color c_gold  = { 212, 175, 55, 255 };
    SDL_Color c_white = { 245, 245, 245, 255 };
    SDL_Color c_gray  = { 170, 170, 170, 255 };
    SDL_Color c_green = { 120, 235, 160, 255 };
    SDL_Color c_warn  = { 255, 210, 90, 255 };
    SDL_Color c_red   = { 255, 120, 110, 255 };

    int running = 1;
    SDL_Event ev;
    while (running) {
        int do_eject = 0;
        int do_refresh = 0;

        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                running = 0;
            } else if (ev.type == SDL_CONTROLLERDEVICEADDED && !pad) {
                pad = SDL_GameControllerOpen(ev.cdevice.which);
            } else if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
                switch (ev.cbutton.button) {
                    case SDL_CONTROLLER_BUTTON_DPAD_UP:
                        if (drive_count > 0) selected = (selected - 1 + drive_count) % drive_count;
                        break;
                    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
                        if (drive_count > 0) selected = (selected + 1) % drive_count;
                        break;
                    case SDL_CONTROLLER_BUTTON_A: /* DualSense Cross (X) */
                        do_eject = 1;
                        break;
                    case SDL_CONTROLLER_BUTTON_Y: /* DualSense Triangle */
                        do_refresh = 1;
                        break;
                    case SDL_CONTROLLER_BUTTON_B: /* DualSense Circle */
                        running = 0;
                        break;
                    default:
                        break;
                }
            } else if (ev.type == SDL_KEYDOWN) {
                switch (ev.key.keysym.sym) {
                    case SDLK_UP:
                        if (drive_count > 0) selected = (selected - 1 + drive_count) % drive_count;
                        break;
                    case SDLK_DOWN:
                        if (drive_count > 0) selected = (selected + 1) % drive_count;
                        break;
                    case SDLK_RETURN:
                    case SDLK_x:
                        do_eject = 1;
                        break;
                    case SDLK_r:
                        do_refresh = 1;
                        break;
                    case SDLK_ESCAPE:
                        running = 0;
                        break;
                    default:
                        break;
                }
            }
        }

        if (do_refresh) {
            drive_count = scan_usb_drives(drives, MAX_USB);
            if (selected >= drive_count) selected = (drive_count > 0) ? drive_count - 1 : 0;
            snprintf(status, sizeof(status), "LIST UPDATED - %d DRIVE(S) FOUND", drive_count);
            status_type = 0;
        }

        if (do_eject && drive_count > 0 && selected >= 0 && selected < drive_count) {
            const char *path = drives[selected].path;
            sync();
            if (unmount(path, 0) == 0) {
                snprintf(status, sizeof(status), "SAFE EJECT OK: %s - UNPLUG NOW", path);
                status_type = 1;
                ps5_notify("Safe Eject OK: %s - Abu Al-Khair", path);
            } else {
                int err = errno;
                if (err == EBUSY) {
                    snprintf(status, sizeof(status), "DRIVE BUSY (EBUSY): %s", path);
                    status_type = 2;
                    ps5_notify("Drive busy (EBUSY): %s", path);
                } else {
                    snprintf(status, sizeof(status), "EJECT FAILED: %s (ERR %d)", path, err);
                    status_type = 3;
                    ps5_notify("Eject failed: %s (%d)", path, err);
                }
            }
            drive_count = scan_usb_drives(drives, MAX_USB);
            if (selected >= drive_count) selected = (drive_count > 0) ? drive_count - 1 : 0;
        }

        /* Background */
        SDL_SetRenderDrawColor(ren, 12, 12, 12, 255);
        SDL_RenderClear(ren);

        /* Header card */
        SDL_Rect hdr = { 48, 30, SCREEN_W - 96, 105 };
        draw_rect_border(ren, hdr, (SDL_Color){22,22,22,255}, c_gold);
        draw_text(ren, 80, 52, 4, c_gold, "ABU AL-KHAIR GAMING SHOP");
        draw_text(ren, 80, 96, 2, c_white, "PS5 SAFE EJECT - USB DISK MANAGER (OFFLINE)");

        /* Status bar */
        SDL_Rect sbar = { 48, 152, SCREEN_W - 96, 52 };
        SDL_Color s_border = (status_type == 1) ? c_green : (status_type == 2 ? c_warn : (status_type == 3 ? c_red : (SDL_Color){70,70,70,255}));
        SDL_Color s_fill   = (status_type == 1) ? (SDL_Color){16,45,26,255} : (status_type == 2 ? (SDL_Color){50,38,10,255} : (status_type == 3 ? (SDL_Color){55,16,16,255} : (SDL_Color){24,24,24,255}));
        draw_rect_border(ren, sbar, s_fill, s_border);
        draw_text(ren, 72, 171, 2, s_border, status);

        /* Drive list */
        if (drive_count == 0) {
            SDL_Rect empty = { 48, 232, SCREEN_W - 96, 120 };
            draw_rect_border(ren, empty, (SDL_Color){20,20,20,255}, (SDL_Color){80,80,80,255});
            draw_text(ren, 260, 272, 3, c_gray, "NO EXFAT/FAT32 USB DRIVES FOUND");
            draw_text(ren, 390, 312, 2, c_gold, "PRESS [TRIANGLE] TO REFRESH");
        } else {
            int y = 228;
            for (int i = 0; i < drive_count; i++) {
                SDL_Rect card = { 48, y, SCREEN_W - 96, 72 };
                int is_sel = (i == selected);
                SDL_Color fill   = is_sel ? (SDL_Color){38, 32, 14, 255} : (SDL_Color){22, 22, 22, 255};
                SDL_Color border = is_sel ? c_gold : (SDL_Color){55, 55, 55, 255};
                draw_rect_border(ren, card, fill, border);

                char line1[64], line2[128];
                snprintf(line1, sizeof(line1), "%s%s", is_sel ? "> " : "  ", drives[i].path);
                snprintf(line2, sizeof(line2), "FS:%s  TOTAL:%.1fGB  FREE:%.1fGB  USED:%.1fGB",
                         drives[i].fstype, drives[i].total_gb, drives[i].free_gb, drives[i].used_gb);

                draw_text(ren, 72, y + 14, 3, is_sel ? c_gold : c_white, line1);
                draw_text(ren, 72, y + 44, 2, c_gray, line2);

                if (is_sel) {
                    SDL_Rect badge = { SCREEN_W - 255, y + 18, 180, 36 };
                    draw_rect_border(ren, badge, c_gold, c_gold);
                    draw_text(ren, SCREEN_W - 235, y + 29, 2, (SDL_Color){15,15,15,255}, "[X] SAFE EJECT");
                }
                y += 84;
            }
        }

        /* Footer controls */
        SDL_Rect ftr = { 48, SCREEN_H - 76, SCREEN_W - 96, 50 };
        draw_rect_border(ren, ftr, (SDL_Color){18,18,18,255}, (SDL_Color){55,55,55,255});
        draw_text(ren, 72, SCREEN_H - 58, 2, c_white, "[UP/DOWN] SELECT    [X] EJECT    [TRIANGLE] REFRESH    [O] EXIT");

        SDL_RenderPresent(ren);
        SDL_Delay(16);
    }

    if (pad) SDL_GameControllerClose(pad);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
