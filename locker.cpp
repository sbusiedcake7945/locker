#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <security/pam_appl.h>
#include <signal.h>
#include <unistd.h>
#include <pwd.h>
#include <string>
#include <cstring>
#include <cstdlib>
#include <iostream>

Display* display;
Window root_window;
Window lock_window;
GC gc;
std::string password_input = "";
std::string username;
bool auth_failed = false;

void signal_handler(int sig) {
}

int pam_conversation(int num_msg, const struct pam_message **msg,
                     struct pam_response **resp, void *appdata_ptr) {
    struct pam_response *response = (struct pam_response*)malloc(num_msg * sizeof(struct pam_response));
    
    for (int i = 0; i < num_msg; i++) {
        response[i].resp_retcode = 0;
        if (msg[i]->msg_style == PAM_PROMPT_ECHO_OFF) {
            response[i].resp = strdup(password_input.c_str());
        } else {
            response[i].resp = nullptr;
        }
    }
    
    *resp = response;
    return PAM_SUCCESS;
}

bool authenticate_user() {
    struct pam_conv conv = {
        pam_conversation,
        nullptr
    };
    
    pam_handle_t *pamh = nullptr;
    
    int retval = pam_start("system-auth", username.c_str(), &conv, &pamh);
    
    if (retval != PAM_SUCCESS) {
        retval = pam_start("other", username.c_str(), &conv, &pamh);
        if (retval != PAM_SUCCESS) {
            return false;
        }
    }
    
    retval = pam_authenticate(pamh, 0);
    
    if (retval == PAM_SUCCESS) {
        retval = pam_acct_mgmt(pamh, 0);
    }
    
    pam_end(pamh, retval);
    
    return retval == PAM_SUCCESS;
}

void mute_audio() {
    system("amixer set Master mute 2>/dev/null || pactl set-sink-mute @DEFAULT_SINK@ 1 2>/dev/null");
}

void unmute_audio() {
    system("amixer set Master unmute 2>/dev/null || pactl set-sink-mute @DEFAULT_SINK@ 0 2>/dev/null");
}

void draw_text(const char* text, int x, int y, unsigned long color) {
    XSetForeground(display, gc, color);
    XDrawString(display, lock_window, gc, x, y, text, strlen(text));
}

void draw_ui() {
    XSetForeground(display, gc, BlackPixel(display, DefaultScreen(display)));
    XFillRectangle(display, lock_window, gc, 0, 0, 1920, 1080);
    
    std::string title = "System Locked";
    draw_text(title.c_str(), 800, 300, WhitePixel(display, DefaultScreen(display)));
    
    std::string user_text = "User: " + username;
    draw_text(user_text.c_str(), 800, 400, WhitePixel(display, DefaultScreen(display)));
    
    std::string pw_display = "Password: ";
    for (size_t i = 0; i < password_input.length(); i++) {
        pw_display += "*";
    }
    if (password_input.empty()) {
        pw_display += "________";
    }
    draw_text(pw_display.c_str(), 800, 500, WhitePixel(display, DefaultScreen(display)));
    
    if (auth_failed) {
        draw_text("Wrong password! Try again:", 800, 600, 0xFF0000);
    }
    
    XFlush(display);
}

int main() {
    struct passwd *pw = getpwuid(getuid());
    username = pw->pw_name;
    
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    signal(SIGHUP, signal_handler);
    
    display = XOpenDisplay(nullptr);
    if (!display) {
        std::cerr << "X11 display could not be opened!" << std::endl;
        return 1;
    }
    
    int screen = DefaultScreen(display);
    root_window = RootWindow(display, screen);
    
    int screen_width = DisplayWidth(display, screen);
    int screen_height = DisplayHeight(display, screen);
    
    lock_window = XCreateSimpleWindow(
        display, root_window,
        0, 0, screen_width, screen_height,
        0, BlackPixel(display, screen), BlackPixel(display, screen)
    );
    
    XSetWindowAttributes attrs;
    attrs.override_redirect = True;
    attrs.save_under = True;
    XChangeWindowAttributes(display, lock_window, CWOverrideRedirect | CWSaveUnder, &attrs);
    
    XMapRaised(display, lock_window);
    
    XGrabKeyboard(display, lock_window, True, GrabModeAsync, GrabModeAsync, CurrentTime);
    XGrabPointer(display, lock_window, True, 0, GrabModeAsync, GrabModeAsync, lock_window, None, CurrentTime);
    
    gc = XCreateGC(display, lock_window, 0, nullptr);
    XSetForeground(display, gc, WhitePixel(display, screen));
    
    mute_audio();
    
    draw_ui();
    
    XEvent event;
    while (true) {
        XNextEvent(display, &event);
        
        switch (event.type) {
            case KeyPress: {
                KeySym keysym = XLookupKeysym(&event.xkey, 0);
                
                if (keysym == XK_Escape || keysym == XK_Alt_L || keysym == XK_Alt_R ||
                    keysym == XK_Tab || keysym == XK_Super_L || keysym == XK_Super_R ||
                    keysym == XK_F4 || keysym == XK_F1 || keysym == XK_F2 || keysym == XK_F3) {
                    break;
                }
                
                if (keysym == XK_Return || keysym == XK_KP_Enter) {
                    if (authenticate_user()) {
                        unmute_audio();
                        XUngrabKeyboard(display, CurrentTime);
                        XUngrabPointer(display, CurrentTime);
                        XDestroyWindow(display, lock_window);
                        XCloseDisplay(display);
                        return 0;
                    } else {
                        password_input.clear();
                        auth_failed = true;
                        draw_ui();
                    }
                    break;
                }
                
                if (keysym == XK_BackSpace) {
                    if (!password_input.empty()) {
                        password_input.pop_back();
                        auth_failed = false;
                        draw_ui();
                    }
                    break;
                }
                
                char buffer[10];
                int len = XLookupString(&event.xkey, buffer, sizeof(buffer), nullptr, nullptr);
                if (len > 0 && buffer[0] >= 32 && buffer[0] <= 126) {
                    password_input += buffer[0];
                    auth_failed = false;
                    draw_ui();
                }
                break;
            }
            
            case Expose:
                draw_ui();
                break;
        }
    }
    
    return 0;
}
