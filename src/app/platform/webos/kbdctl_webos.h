#pragma once

typedef struct app_t app_t;

void kbdctl_start(app_t *app);

void kbdctl_log(const char *fmt, ...);
