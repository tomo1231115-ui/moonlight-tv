#include "stream/input/session_input.h"

#include "app.h"

#include "stream/session.h"
#include "stream/session_priv.h"

#include <Limelight.h>
#include <SDL.h>

#if TARGET_WEBOS
#include "platform/webos/app_webos.h"
#endif

void stream_input_handle_mbutton(stream_input_t *input, const SDL_MouseButtonEvent *event) {
    (void) input;
    int button;
    switch (event->button) {
        case SDL_BUTTON_LEFT:
            button = BUTTON_LEFT;
            break;
        case SDL_BUTTON_MIDDLE:
            button = BUTTON_MIDDLE;
            break;
        case SDL_BUTTON_RIGHT:
            button = BUTTON_RIGHT;
            break;
        case SDL_BUTTON_X1:
            button = BUTTON_X1;
            break;
        case SDL_BUTTON_X2:
            button = BUTTON_X2;
            break;
        default:
            SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION,
                        "Unhandled button event: %d",
                        event->button);
            return;
    }
    if (event->which == SDL_TOUCH_MOUSEID) {
        if (LiGetHostFeatureFlags() & LI_FF_PEN_TOUCH_EVENTS) {
            // Don't send mouse events from touch devices if the host supports pen/touch events
            return;
        }
        LiSendMousePositionEvent((short) event->x, (short) event->y, (short) input->session->display_width,
                                 (short) input->session->display_height);
    }
    LiSendMouseButtonEvent(event->state == SDL_PRESSED ? BUTTON_ACTION_PRESS : BUTTON_ACTION_RELEASE,
                           button);
}

void stream_input_handle_mwheel(stream_input_t *input, const SDL_MouseWheelEvent *event) {
    if (event->which == SDL_TOUCH_MOUSEID && LiGetHostFeatureFlags() & LI_FF_PEN_TOUCH_EVENTS) {
        // Don't send mouse events from touch devices if the host supports pen/touch events
        return;
    }
#if TARGET_WEBOS
    // Like the native LG UI: scrolling (as well as the arrow keys) hides the Magic Remote pointer.
    if (!SDL_IsScreenKeyboardShown(input->session->app->ui.window)) {
        SDL_webOSCursorVisibility(SDL_FALSE);
    }
#endif
    if (event->y != 0) {
#if TARGET_WEBOS
        // LG Magic Remote reports its scroll wheel with the opposite sign (wheel down scrolled the PC up).
        LiSendScrollEvent((signed char) -event->y);
#else
        LiSendScrollEvent((signed char) event->y);
#endif
    }
    if (event->x != 0) {
        LiSendHScrollEvent((signed char) event->x);
    }
}

void stream_input_handle_mmotion(stream_input_t *input, const SDL_MouseMotionEvent *event, bool hw_mouse) {
    if (input->view_only) {
        return;
    }
    if (event->which == SDL_TOUCH_MOUSEID && LiGetHostFeatureFlags() & LI_FF_PEN_TOUCH_EVENTS) {
        // Don't send mouse events from touch devices if the host supports pen/touch events
        return;
    }
    if (input->no_sdl_mouse) {
        if (!hw_mouse) {
            return;
        }
        LiSendMouseMoveEvent((short) event->xrel, (short) event->yrel);
    } else if (app_get_mouse_relative() && event->which != SDL_TOUCH_MOUSEID) {
        LiSendMouseMoveEvent((short) event->xrel, (short) event->yrel);
    } else {
        LiSendMousePositionEvent((short) event->x, (short) event->y, (short) input->session->display_width,
                                 (short) input->session->display_height);
    }
}
