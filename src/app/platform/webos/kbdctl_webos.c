/*
 * External control of the on-screen keyboard during streaming.
 * Listens on UDP 127.0.0.1:48899 (localhost only): "open" shows the webOS soft keyboard over the
 * running stream (same as overlay -> "Soft keyboard"), "close" hides it.
 * Diagnostics are appended to /tmp/mlkbd.log.
 */
#include "app.h"
#include "kbdctl_webos.h"
#include "stream/session.h"
#include "ui/root.h"
#include "ui/ui_input.h"
#include "util/bus.h"

#include <SDL.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define KBDCTL_PORT 48899

void kbdctl_log(const char *fmt, ...) {
    FILE *f = fopen("/tmp/mlkbd.log", "a");
    if (f == NULL) {
        return;
    }
    time_t t = time(NULL);
    struct tm tmv;
    localtime_r(&t, &tmv);
    char ts[16];
    strftime(ts, sizeof(ts), "%H:%M:%S", &tmv);
    fprintf(f, "%s ", ts);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

static void kbd_open(void *data) {
    app_t *app = data;
    if (app->session == NULL) {
        kbdctl_log("open: ignored (no session)");
        return;
    }
    bool was_active = SDL_IsTextInputActive();
    // Panel state reported by the compositor (SDL-webOS osk_input_panel_state); SDL_IsTextInputActive
    // stays true after the user hides the keyboard, so it can't be used for this.
    if (SDL_IsScreenKeyboardShown(app->ui.window)) {
        // Already shown: restarting would reset the keyboard and lose the character being typed.
        kbdctl_log("open: already open");
        return;
    }
    // SDL may report text input as active without the keyboard shown (e.g. right after start);
    // restart it so webOS actually shows the keyboard (the overlay button does stop -> start too).
    SDL_StopTextInput();
    app_start_text_input(&app->ui.input, 0, app->ui.height / 2 - 40, app->ui.width, 40);
    SDL_StartTextInput();
    session_screen_keyboard_opened(app->session);
    kbdctl_log("open: ok (text input was %d)", was_active);
}

static void kbd_close(void *data) {
    app_t *app = data;
    app_stop_text_input(&app->ui.input);
    if (app->session != NULL) {
        session_screen_keyboard_closed(app->session);
    }
    kbdctl_log("close: ok");
}

static int kbdctl_thread(void *data) {
    app_t *app = data;
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        kbdctl_log("socket failed");
        return 1;
    }
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(KBDCTL_PORT);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(fd, (struct sockaddr *) &addr, sizeof(addr)) < 0) {
        kbdctl_log("bind 127.0.0.1:%d failed", KBDCTL_PORT);
        close(fd);
        return 1;
    }
    kbdctl_log("listening on 127.0.0.1:%d", KBDCTL_PORT);
    char buf[32];
    for (;;) {
        ssize_t n = recv(fd, buf, sizeof(buf) - 1, 0);
        if (n <= 0) {
            continue;
        }
        buf[n] = '\0';
        if (strncmp(buf, "open", 4) == 0) {
            app_bus_post(app, kbd_open, app);
        } else if (strncmp(buf, "close", 5) == 0) {
            app_bus_post(app, kbd_close, app);
        }
    }
}

void kbdctl_start(app_t *app) {
    SDL_Thread *thread = SDL_CreateThread(kbdctl_thread, "kbdctl", app);
    if (thread != NULL) {
        SDL_DetachThread(thread);
    }
}
