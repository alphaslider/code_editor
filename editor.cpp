#include <FL/Fl.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Double_Window.H>
#include <FL/Fl_Group.H>
#include <FL/Fl_Menu_Bar.H>
#include <FL/Fl_Native_File_Chooser.H>
#include <FL/Fl_Scrollbar.H>
#include <FL/Fl_Text_Buffer.H>
#include <FL/Fl_Text_Editor.H>
#include <FL/fl_ask.H>
#include <FL/fl_draw.H>
#include <FL/x.H>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <X11/Xatom.h>
#endif
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_set>
#include <vector>

enum ThemeId { THEME_GUNMETAL_808 = 0, THEME_CHROME_SLATE = 1, THEME_AMBER_CRT = 2, THEME_FROST_GLASS = 3 };

struct EditorTheme {
    const char* name;
    Fl_Color bar_bg, bar_fg, btn_bg, close_bg, tab_bg, tab_active_bg, border;
    Fl_Color bg, fg, cursor, selection, gutter_bg, gutter_fg;
    Fl_Color kw, type, str, comment, preproc, number;
    unsigned char glass_alpha;
};

static const EditorTheme THEMES[] = {
    {"Gunmetal 808", fl_rgb_color(18,19,22), fl_rgb_color(230,226,218), fl_rgb_color(38,41,47), fl_rgb_color(155,42,36), fl_rgb_color(24,26,30), fl_rgb_color(48,52,60), fl_rgb_color(62,66,74), fl_rgb_color(21,22,26), fl_rgb_color(228,225,216), fl_rgb_color(255,92,48), fl_rgb_color(74,88,112), fl_rgb_color(27,29,34), fl_rgb_color(138,144,156), fl_rgb_color(255,132,62), fl_rgb_color(126,196,255), fl_rgb_color(142,214,148), fl_rgb_color(106,114,128), fl_rgb_color(255,92,48), fl_rgb_color(242,196,82), 246},
    {"Chrome Slate", fl_rgb_color(28,32,38), fl_rgb_color(224,232,240), fl_rgb_color(52,59,69), fl_rgb_color(168,48,48), fl_rgb_color(34,39,47), fl_rgb_color(62,72,86), fl_rgb_color(78,90,108), fl_rgb_color(24,28,34), fl_rgb_color(214,224,234), fl_rgb_color(98,182,245), fl_rgb_color(58,96,138), fl_rgb_color(32,37,45), fl_rgb_color(122,134,150), fl_rgb_color(198,128,238), fl_rgb_color(98,182,245), fl_rgb_color(154,206,126), fl_rgb_color(116,126,142), fl_rgb_color(232,192,118), fl_rgb_color(214,154,102), 244},
    {"Amber CRT",    fl_rgb_color(20,16,10), fl_rgb_color(255,188,72),  fl_rgb_color(44,34,18), fl_rgb_color(150,42,28), fl_rgb_color(26,21,13), fl_rgb_color(56,43,24), fl_rgb_color(92,68,34), fl_rgb_color(15,12,8),   fl_rgb_color(245,178,66),  fl_rgb_color(255,225,130),fl_rgb_color(84,58,22), fl_rgb_color(24,19,13), fl_rgb_color(165,118,46), fl_rgb_color(255,128,56), fl_rgb_color(255,206,96), fl_rgb_color(140,225,160), fl_rgb_color(125,104,68), fl_rgb_color(255,92,64), fl_rgb_color(255,206,96), 246},
    {"Liquid Glass", fl_rgb_color(22,28,38), fl_rgb_color(236,244,255), fl_rgb_color(46,58,76), fl_rgb_color(176,52,64), fl_rgb_color(26,34,46), fl_rgb_color(64,84,112), fl_rgb_color(130,170,215),fl_rgb_color(14,19,27), fl_rgb_color(226,236,248), fl_rgb_color(110,220,255),fl_rgb_color(54,96,142), fl_rgb_color(19,26,37), fl_rgb_color(132,156,184), fl_rgb_color(130,214,255), fl_rgb_color(168,236,210), fl_rgb_color(255,206,132), fl_rgb_color(110,132,160), fl_rgb_color(255,130,170), fl_rgb_color(172,245,215), 218}
};

static Fl_Text_Display::Style_Table_Entry STYLE_TABLE[7];
static const std::unordered_set<std::string> KEYWORDS = {"alignas","alignof","and","auto","break","case","catch","class","const","constexpr","continue","default","delete","do","else","enum","explicit","export","extern","false","for","friend","goto","if","inline","mutable","namespace","new","noexcept","nullptr","operator","private","protected","public","return","sizeof","static","static_assert","struct","switch","template","this","throw","true","try","typedef","typeid","typename","using","virtual","volatile","while","def","elif","except","finally","from","import","in","is","lambda","None","pass","raise","with","yield"};
static const std::unordered_set<std::string> TYPES = {"bool","char","int","long","short","signed","unsigned","size_t","string","void","float","double","uint8_t","uint16_t","uint32_t","uint64_t","int32_t","int64_t","Fl_Widget","Fl_Window","Fl_Text_Buffer","Fl_Text_Editor"};

struct Snapshot { std::string text; int cursor; };
struct TabDoc {
    Fl_Text_Buffer *buf = nullptr, *style_buf = nullptr;
    std::string path; bool dirty = false; int cursor = 0;
    std::vector<Snapshot> undo_stack, redo_stack;
};

static void draw_frosted_sheen(int x, int y, int w, int h, Fl_Color border_col) {
    fl_rectf(x, y, w, std::min(2, h), fl_lighter(border_col));
    fl_color(border_col);
    fl_rect(x, y, w, h);
}

class CodeEditor : public Fl_Text_Editor {
public:
    using Fl_Text_Editor::Fl_Text_Editor;
    void style_scrollbars() {
        auto* vs = dynamic_cast<Fl_Scrollbar*>(mVScrollBar);
        auto* hs = dynamic_cast<Fl_Scrollbar*>(mHScrollBar);
        Fl_Color track = fl_rgb_color(8, 9, 12);
        Fl_Color thumb = fl_rgb_color(28, 30, 36);
        Fl_Color grip  = fl_rgb_color(120, 132, 152);
        if (vs) { vs->color(track); vs->selection_color(thumb); vs->labelcolor(grip); vs->box(FL_FLAT_BOX); vs->slider(FL_FLAT_BOX); }
        if (hs) { hs->color(track); hs->selection_color(thumb); hs->labelcolor(grip); hs->box(FL_FLAT_BOX); hs->slider(FL_FLAT_BOX); }
    }
    void draw() override {
        style_scrollbars();
        Fl_Text_Editor::draw();
        auto* vs = dynamic_cast<Fl_Scrollbar*>(mVScrollBar);
        if (vs && vs->visible()) {
            int sx = x()+w()-16, sy = y(), sw = 16, sh = h();
            fl_rectf(sx, sy, sw, sh, fl_rgb_color(6, 7, 10));
            double total = std::max(1.0, vs->maximum() - vs->minimum());
            double frac = std::clamp((vs->value() - vs->minimum()) / total, 0.0, 1.0);
            int th = std::max(28, (int)(sh * std::clamp(vs->slider_size(), 0.12f, 0.8f)));
            int ty = sy + (int)((sh - th) * frac);
            fl_rectf(sx + 2, ty, sw - 4, th, fl_rgb_color(24, 26, 32));
            fl_color(fl_rgb_color(130, 148, 178));
            fl_rect(sx + 2, ty, sw - 4, th);
            int mid = ty + th / 2;
            for (int dy = -6; dy <= 6; dy += 4) fl_line(sx + 5, mid + dy, sx + sw - 6, mid + dy);
        }
    }
    int handle(int e) override {
        if (e == FL_DND_ENTER || e == FL_DND_DRAG || e == FL_DND_RELEASE) return 1;
        int r = Fl_Text_Editor::handle(e);
        if (e == FL_PUSH || e == FL_DRAG) return 1;
        return r;
    }
};

struct EditorState {
    Fl_Double_Window* win = nullptr;
    Fl_Group* titlebar = nullptr;
    Fl_Box* title_lbl = nullptr;
    Fl_Button *btn_min = nullptr, *btn_max = nullptr, *btn_close = nullptr;
    Fl_Menu_Bar* menu = nullptr;
    Fl_Widget *tabbar = nullptr, *grip = nullptr;
    CodeEditor* ed = nullptr;
    std::vector<TabDoc*> tabs;
    int active_tab = 0, font_size = 14;
    Fl_Font font_face = FL_COURIER;
    ThemeId theme = THEME_FROST_GLASS;
    bool suppress_history = false, dragging_win = false, maximized = false, glass_enabled = true;
    int drag_ox = 0, drag_oy = 0, resize_mode = 0, rx0 = 0, ry0 = 0, rw0 = 0, rh0 = 0;
    int restore_x = 80, restore_y = 60, restore_w = 980, restore_h = 680;
} g;

static TabDoc* cur_doc() { return g.tabs.empty() ? nullptr : g.tabs[g.active_tab = std::clamp(g.active_tab, 0, (int)g.tabs.size()-1)]; }
static std::string buf_str(Fl_Text_Buffer* b) { if (!b) return {}; char* r = b->text(); if (!r) return {}; std::string s(r); free(r); return s; }
static std::string base_name(const std::string& p) { if (p.empty()) return "Untitled"; auto pos = p.find_last_of("/\\"); return pos == std::string::npos ? p : p.substr(pos+1); }

static void apply_x11_glass() {
#ifdef _WIN32
    if (!g.win) return;
    HWND hwnd = (HWND)fl_xid(g.win);
    if (!hwnd) return;
    unsigned char alpha = g.glass_enabled ? THEMES[g.theme].glass_alpha : 255;
    LONG ex = GetWindowLongA(hwnd, GWL_EXSTYLE);
    if (alpha < 255) {
        SetWindowLongA(hwnd, GWL_EXSTYLE, ex | WS_EX_LAYERED);
        SetLayeredWindowAttributes(hwnd, 0, alpha, LWA_ALPHA);
    } else if (ex & WS_EX_LAYERED) {
        SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA);
    }
#else
    if (!g.win || !fl_display) return;
    Window xid = fl_xid(g.win);
    if (!xid) return;
    unsigned char alpha = g.glass_enabled ? THEMES[g.theme].glass_alpha : 255;
    unsigned long opacity = (unsigned long)((alpha / 255.0) * 0xffffffffUL);
    Atom atom_opacity = XInternAtom(fl_display, "_NET_WM_WINDOW_OPACITY", False);
    XChangeProperty(fl_display, xid, atom_opacity, XA_CARDINAL, 32, PropModeReplace, (unsigned char*)&opacity, 1);
    Atom atom_blur = XInternAtom(fl_display, "_KDE_NET_WM_BLUR_BEHIND_REGION", False);
    long blur_val = g.glass_enabled ? 1 : 0;
    XChangeProperty(fl_display, xid, atom_blur, XA_CARDINAL, 32, PropModeReplace, (unsigned char*)&blur_val, 1);
    XFlush(fl_display);
#endif
}

static void highlight_doc(TabDoc* doc) {
    if (!doc || !doc->buf || !doc->style_buf) return;
    std::string t = buf_str(doc->buf); size_t n = t.size(); std::string st(n, 'A');
    for (size_t i = 0; i < n; ) {
        if ((t[i]=='/' && i+1<n && t[i+1]=='/') || (t[i]=='#' && (i==0 || t[i-1]=='\n' || t[i-1]==' ' || t[i-1]=='\t'))) {
            char tag = t[i]=='#' ? 'F' : 'E'; while (i<n && t[i]!='\n') st[i++]=tag; continue;
        }
        if (t[i]=='/' && i+1<n && t[i+1]=='*') { st[i++]=st[i++]='E'; while (i<n) { st[i]='E'; if (t[i]=='*' && i+1<n && t[i+1]=='/') { st[++i]='E'; ++i; break; } ++i; } continue; }
        if (t[i]=='"' || t[i]=='\'') { char q=t[i]; st[i++]='D'; while (i<n) { st[i]='D'; if (t[i]=='\\' && i+1<n) { st[++i]='D'; i+=2; continue; } if (t[i]==q) { ++i; break; } ++i; } continue; }
        if (std::isdigit((unsigned char)t[i])) { while (i<n && (std::isalnum((unsigned char)t[i]) || std::strchr(".xfuUL", t[i]))) st[i++]='G'; continue; }
        if (std::isalpha((unsigned char)t[i]) || t[i]=='_') {
            size_t s=i; while (i<n && (std::isalnum((unsigned char)t[i]) || t[i]=='_')) ++i;
            std::string w(t.data()+s, i-s); char tag = KEYWORDS.count(w)?'B':(TYPES.count(w)?'C':'A');
            for (size_t k=s; k<i; ++k) st[k]=tag; continue;
        }
        ++i;
    }
    g.suppress_history = true; doc->style_buf->text(st.c_str()); g.suppress_history = false;
}

static void push_snap(TabDoc* d) {
    if (!d || g.suppress_history) return;
    Snapshot s{buf_str(d->buf), g.ed ? g.ed->insert_position() : d->cursor};
    if (!d->undo_stack.empty() && d->undo_stack.back().text == s.text) return;
    d->undo_stack.push_back(std::move(s));
    if (d->undo_stack.size() > 200) d->undo_stack.erase(d->undo_stack.begin());
    d->redo_stack.clear();
}

static void update_title() {
    TabDoc* d = cur_doc();
    std::string t = d ? (d->path.empty() ? "Untitled" : d->path) : "Untitled";
    if (d && d->dirty) t += " *";
    if (g.title_lbl) g.title_lbl->copy_label(t.c_str());
    if (g.win) g.win->copy_label(t.c_str());
    if (g.tabbar) g.tabbar->redraw();
}

static void on_mod(int, int ins, int del, int, const char*, void* ud) {
    if (g.suppress_history) return;
    auto* d = static_cast<TabDoc*>(ud); if (!d) return;
    highlight_doc(d);
    if (ins || del) { d->dirty = true; update_title(); }
}

static Fl_Font style_font(Fl_Font base, int mode) {
    if (base == FL_COURIER) return (Fl_Font)(FL_COURIER + mode);
    if (base == FL_HELVETICA) return (Fl_Font)(FL_HELVETICA + mode);
    return base;
}

static void apply_style() {
    const auto& t = THEMES[g.theme];
    int s = g.font_size, gsz = std::max(10, s-1), gw = std::clamp(gsz*2+14, 36, 64);
    Fl_Font f = g.font_face;
    STYLE_TABLE[0]={t.fg,f,s}; STYLE_TABLE[1]={t.kw,style_font(f,1),s}; STYLE_TABLE[2]={t.type,f,s};
    STYLE_TABLE[3]={t.str,f,s}; STYLE_TABLE[4]={t.comment,style_font(f,2),s}; STYLE_TABLE[5]={t.preproc,style_font(f,1),s}; STYLE_TABLE[6]={t.number,f,s};
    if (g.win) g.win->color(t.bg);
    if (g.titlebar) g.titlebar->color(t.bar_bg);
    if (g.title_lbl) { g.title_lbl->color(t.bar_bg); g.title_lbl->labelcolor(t.bar_fg); }
    if (g.btn_min)   { g.btn_min->color(t.btn_bg); g.btn_min->labelcolor(t.bar_fg); }
    if (g.btn_max)   { g.btn_max->color(t.btn_bg); g.btn_max->labelcolor(t.bar_fg); }
    if (g.btn_close) { g.btn_close->color(t.close_bg); g.btn_close->labelcolor(FL_WHITE); }
    if (g.menu)      { g.menu->color(t.bar_bg); g.menu->textcolor(t.bar_fg); }
    TabDoc* d = cur_doc();
    if (g.ed && d) {
        g.ed->color(t.bg); g.ed->textcolor(t.fg); g.ed->cursor_color(t.cursor); g.ed->selection_color(t.selection);
        g.ed->textfont(f); g.ed->textsize(s);
        g.ed->linenumber_width(gw); g.ed->linenumber_bgcolor(t.gutter_bg); g.ed->linenumber_fgcolor(t.gutter_fg);
        g.ed->linenumber_font(f); g.ed->linenumber_size(gsz);
        g.ed->highlight_data(d->style_buf, STYLE_TABLE, 7, 'A', nullptr, nullptr);
        g.ed->scrollbar_width(16);
        g.ed->style_scrollbars();
    }
    apply_x11_glass();
    if (g.win) g.win->redraw();
}

static void switch_tab(int i) {
    if (i<0 || i>=(int)g.tabs.size()) return;
    if (TabDoc* p = cur_doc()) p->cursor = g.ed->insert_position();
    g.active_tab = i; TabDoc* d = cur_doc();
    g.ed->buffer(d->buf); highlight_doc(d); apply_style(); g.ed->insert_position(d->cursor); update_title();
}

static TabDoc* add_tab(const std::string& p = "") {
    auto* d = new TabDoc(); d->buf = new Fl_Text_Buffer(); d->buf->tab_distance(4); d->style_buf = new Fl_Text_Buffer(); d->path = p;
    if (!p.empty()) d->buf->loadfile(p.c_str());
    d->buf->add_modify_callback(on_mod, d); highlight_doc(d); push_snap(d); g.tabs.push_back(d); return d;
}

static void close_tab(int i) {
    if (i<0 || i>=(int)g.tabs.size()) return; TabDoc* d = g.tabs[i];
    if (d->dirty && fl_choice("Discard unsaved changes?", "Cancel", "Discard", nullptr) != 1) return;
    delete d->buf; delete d->style_buf; delete d; g.tabs.erase(g.tabs.begin()+i);
    if (g.tabs.empty()) { add_tab(); g.active_tab = 0; }
    else if (g.active_tab >= (int)g.tabs.size()) g.active_tab = (int)g.tabs.size()-1;
    switch_tab(g.active_tab);
}

static void layout_ui(int W, int H) {
    if (g.titlebar)  g.titlebar->resize(0, 0, W, 34);
    if (g.title_lbl) g.title_lbl->resize(12, 0, std::max(100, W-162), 34);
    if (g.btn_min)   g.btn_min->resize(W-140, 4, 42, 26);
    if (g.btn_max)   g.btn_max->resize(W-94, 4, 42, 26);
    if (g.btn_close) g.btn_close->resize(W-48, 4, 42, 26);
    if (g.menu)      g.menu->resize(0, 34, W, 28);
    if (g.tabbar)    g.tabbar->resize(0, 62, W, 30);
    if (g.ed)        g.ed->resize(0, 92, W, std::max(80, H-106));
    if (g.grip)      g.grip->resize(0, H-14, W, 14);
}

static void toggle_maximize() {
    if (!g.win) return;
    if (!g.maximized) {
        g.restore_x = g.win->x(); g.restore_y = g.win->y();
        g.restore_w = g.win->w(); g.restore_h = g.win->h();
        int sx, sy, sw, sh;
        Fl::screen_work_area(sx, sy, sw, sh, g.win->x(), g.win->y());
        if (sw <= 0 || sh <= 0) Fl::screen_xywh(sx, sy, sw, sh, g.win->x(), g.win->y());
        g.maximized = true;
        g.win->resize(sx, sy, sw, sh);
#ifndef _WIN32
        if (fl_display && fl_xid(g.win)) {
            Atom st = XInternAtom(fl_display, "_NET_WM_STATE", False);
            Atom mh = XInternAtom(fl_display, "_NET_WM_STATE_MAXIMIZED_HORZ", False);
            Atom mv = XInternAtom(fl_display, "_NET_WM_STATE_MAXIMIZED_VERT", False);
            Atom vals[2] = {mh, mv};
            XChangeProperty(fl_display, fl_xid(g.win), st, XA_ATOM, 32, PropModeReplace, (unsigned char*)vals, 2);
            XFlush(fl_display);
        }
#endif
        layout_ui(sw, sh);
        g.win->init_sizes();
        g.win->redraw();
    } else {
        g.maximized = false;
#ifndef _WIN32
        if (fl_display && fl_xid(g.win)) {
            Atom st = XInternAtom(fl_display, "_NET_WM_STATE", False);
            XDeleteProperty(fl_display, fl_xid(g.win), st);
            XFlush(fl_display);
        }
#endif
        g.win->resize(g.restore_x, g.restore_y, g.restore_w, g.restore_h);
        layout_ui(g.restore_w, g.restore_h);
        g.win->init_sizes();
        g.win->redraw();
    }
    if (g.btn_max) g.btn_max->label(g.maximized ? "❐" : "□");
}

static void wm_move_resize(unsigned long direction) {
#ifdef _WIN32
    (void)direction;
#else
    if (!g.win || !fl_display) return;
    Window xid = fl_xid(g.win);
    Atom net_moveresize = XInternAtom(fl_display, "_NET_WM_MOVERESIZE", False);
    XEvent ev{};
    ev.xclient.type = ClientMessage; ev.xclient.window = xid;
    ev.xclient.message_type = net_moveresize; ev.xclient.format = 32;
    ev.xclient.data.l[0] = Fl::event_x_root(); ev.xclient.data.l[1] = Fl::event_y_root();
    ev.xclient.data.l[2] = (long)direction; ev.xclient.data.l[3] = Button1; ev.xclient.data.l[4] = 1;
    XSendEvent(fl_display, RootWindow(fl_display, fl_screen), False, SubstructureRedirectMask | SubstructureNotifyMask, &ev);
    XFlush(fl_display);
#endif
}

class TabBar : public Fl_Widget {
public:
    TabBar(int X,int Y,int W,int H,const char*L=nullptr):Fl_Widget(X,Y,W,H,L){}
    void draw() override {
        const auto& t = THEMES[g.theme]; fl_rectf(x(), y(), w(), h(), t.bar_bg);
        draw_frosted_sheen(x(), y(), w(), h(), t.border);
        int cx = x()+4, tw = 156;
        for (int i = 0; i < (int)g.tabs.size() && cx+tw <= x()+w()-36; ++i) {
            fl_rectf(cx, y()+3, tw-4, h()-4, i==g.active_tab ? t.tab_active_bg : t.tab_bg);
            draw_frosted_sheen(cx, y()+3, tw-4, h()-4, t.border);
            std::string lbl = base_name(g.tabs[i]->path) + (g.tabs[i]->dirty ? " *" : "");
            fl_color(t.bar_fg); fl_font(FL_HELVETICA, 12); fl_draw(lbl.c_str(), cx+8, y()+3, tw-28, h()-4, FL_ALIGN_LEFT|FL_ALIGN_CLIP);
            fl_draw("x", cx+tw-24, y()+8, 16, 16, FL_ALIGN_CENTER); cx += tw;
        }
        int px = std::min(cx+4, x()+w()-30); fl_rectf(px, y()+4, 24, h()-6, t.btn_bg);
        fl_color(t.bar_fg); fl_font(FL_HELVETICA_BOLD, 14); fl_draw("+", px, y()+4, 24, h()-6, FL_ALIGN_CENTER);
    }
    int handle(int e) override {
        if (e == FL_PUSH && Fl::event_button() == FL_LEFT_MOUSE) {
            int mx = Fl::event_x(), my = Fl::event_y(), cx = x()+4, tw = 156;
            for (int i = 0; i < (int)g.tabs.size() && cx+tw <= x()+w()-36; ++i) {
                if (mx>=cx+tw-24 && mx<=cx+tw-6 && my>=y()+4 && my<=y()+h()-2) { close_tab(i); return 1; }
                if (mx>=cx && mx<cx+tw-4) { switch_tab(i); return 1; }
                cx += tw;
            }
            if (mx >= std::min(cx+4, x()+w()-30) && mx <= std::min(cx+28, x()+w()-6)) { add_tab(); switch_tab((int)g.tabs.size()-1); return 1; }
        }
        return Fl_Widget::handle(e);
    }
};

class ResizeGrip : public Fl_Widget {
public:
    ResizeGrip(int X,int Y,int W,int H,const char*L=nullptr):Fl_Widget(X,Y,W,H,L){}
    void draw() override {
        const auto& t = THEMES[g.theme]; fl_rectf(x(), y(), w(), h(), t.bar_bg);
        draw_frosted_sheen(x(), y(), w(), h(), t.border);
        fl_color(t.gutter_fg);
        for (int i = 0; i < 3; ++i) fl_line(x()+w()-4-i*4, y()+h()-2, x()+w()-2, y()+h()-4-i*4);
    }
    int handle(int e) override {
        if (e == FL_PUSH && Fl::event_button() == FL_LEFT_MOUSE) {
            g.maximized = false;
            wm_move_resize(4);
            g.resize_mode = 3; g.rx0 = Fl::event_x_root(); g.ry0 = Fl::event_y_root(); g.rw0 = g.win->w(); g.rh0 = g.win->h(); return 1;
        }
        if (e == FL_DRAG && g.resize_mode == 3) {
            int nw = std::max(520, g.rw0 + Fl::event_x_root() - g.rx0), nh = std::max(360, g.rh0 + Fl::event_y_root() - g.ry0);
            g.win->resize(g.win->x(), g.win->y(), nw, nh); layout_ui(nw, nh); g.win->init_sizes(); g.win->redraw(); return 1;
        }
        if (e == FL_RELEASE) g.resize_mode = 0;
        return Fl_Widget::handle(e);
    }
};

class TitleBar : public Fl_Group {
public:
    using Fl_Group::Fl_Group;
    void draw() override {
        const auto& t = THEMES[g.theme];
        fl_rectf(x(), y(), w(), h(), t.bar_bg);
        draw_frosted_sheen(x(), y(), w(), h(), t.border);
        draw_children();
    }
    int handle(int e) override {
        if (e == FL_PUSH && Fl::event_button() == FL_LEFT_MOUSE) {
            if ((g.btn_min && Fl::event_inside(g.btn_min)) || (g.btn_max && Fl::event_inside(g.btn_max)) || (g.btn_close && Fl::event_inside(g.btn_close)))
                return Fl_Group::handle(e);
            if (Fl::event_clicks() > 0) {
                g.dragging_win = false;
                toggle_maximize();
                return 1;
            }
            if (!g.maximized) wm_move_resize(8);
            g.dragging_win = true; g.drag_ox = Fl::event_x_root() - g.win->x(); g.drag_oy = Fl::event_y_root() - g.win->y(); return 1;
        }
        if (e == FL_DRAG && g.dragging_win && !g.maximized) {
            g.win->position(Fl::event_x_root() - g.drag_ox, Fl::event_y_root() - g.drag_oy); return 1;
        }
        if (e == FL_RELEASE) g.dragging_win = false;
        return Fl_Group::handle(e);
    }
};

class EditorWindow : public Fl_Double_Window {
public:
    using Fl_Double_Window::Fl_Double_Window;
    void resize(int X, int Y, int W, int H) override { Fl_Double_Window::resize(X, Y, W, H); layout_ui(W, H); init_sizes(); }
    int handle(int e) override {
        if (e == FL_PUSH && Fl::event_button() == FL_LEFT_MOUSE) {
            if (g.ed && Fl::event_inside(g.ed)) return Fl_Double_Window::handle(e);
            if (g.grip && Fl::event_inside(g.grip)) return Fl_Double_Window::handle(e);
            if (g.titlebar && Fl::event_inside(g.titlebar)) return Fl_Double_Window::handle(e);
            bool r = Fl::event_x() >= w()-4, b = Fl::event_y() >= h()-4;
            if ((r || b) && !g.maximized) {
                wm_move_resize(r && b ? 4 : (r ? 2 : 6));
                g.resize_mode = r&&b?3:(r?1:2); g.rx0=Fl::event_x_root(); g.ry0=Fl::event_y_root(); g.rw0=w(); g.rh0=h(); return 1;
            }
        }
        if (e == FL_DRAG && g.resize_mode) {
            int nw = (g.resize_mode&1) ? std::max(520, g.rw0+Fl::event_x_root()-g.rx0) : w();
            int nh = (g.resize_mode&2) ? std::max(360, g.rh0+Fl::event_y_root()-g.ry0) : h();
            resize(x(), y(), nw, nh); redraw(); return 1;
        }
        if (e == FL_RELEASE) g.resize_mode = 0;
        return Fl_Double_Window::handle(e);
    }
};

static void cb_quit(Fl_Widget*, void*) { for (auto* d : g.tabs) if (d->dirty && fl_choice("Unsaved tabs. Quit?", "Cancel", "Quit", nullptr)!=1) return; g.win->hide(); }
static void cb_undo(Fl_Widget*, void*) { TabDoc* d=cur_doc(); if (!d || d->undo_stack.size()<=1) return; d->redo_stack.push_back({buf_str(d->buf),g.ed->insert_position()}); d->undo_stack.pop_back(); auto p=d->undo_stack.back(); g.suppress_history=true; d->buf->text(p.text.c_str()); g.ed->insert_position(p.cursor); g.suppress_history=false; highlight_doc(d); d->dirty=true; update_title(); }
static void cb_redo(Fl_Widget*, void*) { TabDoc* d=cur_doc(); if (!d || d->redo_stack.empty()) return; auto n=d->redo_stack.back(); d->redo_stack.pop_back(); d->undo_stack.push_back(n); g.suppress_history=true; d->buf->text(n.text.c_str()); g.ed->insert_position(n.cursor); g.suppress_history=false; highlight_doc(d); d->dirty=true; update_title(); }
static void cb_save_as(Fl_Widget*, void*) { TabDoc* d=cur_doc(); if (!d) return; Fl_Native_File_Chooser fc; fc.type(Fl_Native_File_Chooser::BROWSE_SAVE_FILE); fc.options(Fl_Native_File_Chooser::SAVEAS_CONFIRM); if (fc.show()==0 && fc.filename() && d->buf->savefile(fc.filename())==0) { d->path=fc.filename(); d->dirty=false; update_title(); } }
static void cb_save(Fl_Widget*, void*) { TabDoc* d=cur_doc(); if (!d) return; if (d->path.empty()) cb_save_as(nullptr,nullptr); else if (d->buf->savefile(d->path.c_str())==0) { d->dirty=false; update_title(); } }
static void cb_open(Fl_Widget*, void*) { Fl_Native_File_Chooser fc; fc.type(Fl_Native_File_Chooser::BROWSE_FILE); if (fc.show()==0 && fc.filename()) { TabDoc* d=add_tab(fc.filename()); d->dirty=false; switch_tab((int)g.tabs.size()-1); } }

int main(int argc, char** argv) {
    Fl::scheme("gtk+");
    auto* win = new EditorWindow(980, 680, "Untitled"); g.win = win; win->border(0); win->xclass("code_editor"); win->callback(cb_quit);
    auto* tb = new TitleBar(0,0,980,34); g.titlebar = tb;
    g.title_lbl = new Fl_Box(12,0,818,34,"Untitled"); g.title_lbl->align(FL_ALIGN_LEFT|FL_ALIGN_INSIDE); g.title_lbl->labelfont(FL_HELVETICA_BOLD); g.title_lbl->labelsize(13);
    g.btn_min = new Fl_Button(840,4,42,26,"—"); g.btn_min->clear_visible_focus(); g.btn_min->callback([](Fl_Widget*,void*){g.win->iconize();});
    g.btn_max = new Fl_Button(886,4,42,26,"□"); g.btn_max->clear_visible_focus(); g.btn_max->callback([](Fl_Widget*,void*){toggle_maximize();});
    g.btn_close = new Fl_Button(932,4,42,26,"✕"); g.btn_close->clear_visible_focus(); g.btn_close->callback(cb_quit); tb->end();
    g.menu = new Fl_Menu_Bar(0,34,980,28);
    g.menu->add("&File/&New Tab", FL_COMMAND+'t', [](Fl_Widget*,void*){add_tab(); switch_tab((int)g.tabs.size()-1);});
    g.menu->add("&File/&Open in Tab...", FL_COMMAND+'o', cb_open);
    g.menu->add("&File/&Save", FL_COMMAND+'s', cb_save);
    g.menu->add("&File/Save &As...", FL_COMMAND+FL_SHIFT+'s', cb_save_as);
    g.menu->add("&File/&Close Tab", FL_COMMAND+'w', [](Fl_Widget*,void*){close_tab(g.active_tab);});
    g.menu->add("&File/&Quit", FL_COMMAND+'q', cb_quit);
    g.menu->add("&Edit/&Undo", FL_COMMAND+'z', cb_undo);
    g.menu->add("&Edit/&Redo", FL_COMMAND+'y', cb_redo);
    g.menu->add("&View/Zoom &In", FL_COMMAND+'=', [](Fl_Widget*,void*){g.font_size=std::min(40,g.font_size+2);apply_style();});
    g.menu->add("&View/Zoom In (+)", FL_COMMAND+'+', [](Fl_Widget*,void*){g.font_size=std::min(40,g.font_size+2);apply_style();});
    g.menu->add("&View/Zoom &Out", FL_COMMAND+'-', [](Fl_Widget*,void*){g.font_size=std::max(9,g.font_size-2);apply_style();});
    g.menu->add("&View/&Reset Zoom", FL_COMMAND+'0', [](Fl_Widget*,void*){g.font_size=14;apply_style();});
    g.menu->add("&View/Toggle &Maximize", FL_COMMAND+'m', [](Fl_Widget*,void*){toggle_maximize();});
    g.menu->add("&View/Toggle &Glass Blur", FL_COMMAND+'g', [](Fl_Widget*,void*){g.glass_enabled=!g.glass_enabled;apply_style();});
    g.menu->add("&View/Theme/Liquid Glass", 0, [](Fl_Widget*,void*){g.theme=THEME_FROST_GLASS;apply_style();});
    g.menu->add("&View/Theme/Gunmetal 808", 0, [](Fl_Widget*,void*){g.theme=THEME_GUNMETAL_808;apply_style();});
    g.menu->add("&View/Theme/Chrome Slate", 0, [](Fl_Widget*,void*){g.theme=THEME_CHROME_SLATE;apply_style();});
    g.menu->add("&View/Theme/Amber CRT",    0, [](Fl_Widget*,void*){g.theme=THEME_AMBER_CRT;apply_style();});
    g.menu->add("&View/Font/Courier", 0, [](Fl_Widget*,void*){g.font_face=FL_COURIER;apply_style();});
    g.menu->add("&View/Font/Screen Mono", 0, [](Fl_Widget*,void*){g.font_face=FL_SCREEN;apply_style();});
    g.menu->add("&View/Font/Screen Bold", 0, [](Fl_Widget*,void*){g.font_face=FL_SCREEN_BOLD;apply_style();});
    g.menu->add("&View/Font/Helvetica", 0, [](Fl_Widget*,void*){g.font_face=FL_HELVETICA;apply_style();});
    g.tabbar = new TabBar(0,62,980,30);
    g.ed = new CodeEditor(0,92,980,574);
    g.grip = new ResizeGrip(0,666,980,14);
    if (argc > 1) { for (int i=1; i<argc; ++i) add_tab(argv[i])->dirty=false; } else add_tab();
    switch_tab(0); layout_ui(980, 680); win->resizable(g.ed); win->end(); win->show(argc, argv); apply_x11_glass(); return Fl::run();
}
