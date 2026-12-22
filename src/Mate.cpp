#include "Mate.h"

#include "ConfigDialog.h"

#include <shellscalingapi.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cwchar>

#include <objidl.h>
namespace Gdiplus {
using std::max;
using std::min;
}
#include <gdiplus.h>

namespace {

constexpr UINT_PTR kTimerId = 1;
constexpr int kCanvasW = 56;
constexpr int kCanvasH = 60;
constexpr int kCrabX = 20;
constexpr int kCrabY = 38;
constexpr int kFeetRow = kCrabY + kCrabH;
constexpr int kFootLX = kCrabX + kCrabW / 2;
constexpr uint32_t kRain = 0x7FB2FF;
constexpr uint32_t kSnow = 0xFFFFFF;
constexpr uint32_t kBobber = 0xE8505B;
constexpr uint32_t kFishColor = 0x5FA8D3;
constexpr uint32_t kBootColor = 0x6B4A2B;
constexpr uint32_t kBalls[3] = {0xE8505B, 0xF2C14E, 0x3E7CD8};

constexpr uint32_t kWhite = 0xFFFFFF;
constexpr uint32_t kHeart = 0xE8505B;
constexpr uint32_t kNote = 0xF2C14E;
constexpr uint32_t kDrop = 0x6EC6FF;
constexpr uint32_t kBang = 0xFFD84A;
constexpr uint32_t kCode = 0xB8F5A0;

constexpr uint32_t kSteam = 0xF0F0F0;
constexpr uint32_t kCarrot = 0xF08A24;
constexpr uint32_t kPea = 0x5DBB4A;
constexpr uint32_t kTomato = 0xE23B3B;
constexpr uint32_t kSpellRed = 0xFF5A5A;
constexpr uint32_t kFireworks[4] = {0xE8505B, 0x4FC3E8, 0xF2C14E, 0x5DBB4A};
constexpr uint32_t kSmoke = 0xBDBDBD;
constexpr uint32_t kBoard = 0xB07A3B;
constexpr uint32_t kPetal = 0xE86FB0;
constexpr uint32_t kDust = 0xCFC6B0;
constexpr uint32_t kDustDark = 0xA89F8A;
constexpr uint32_t kMat = 0x8E6BBF;
constexpr uint32_t kMatLight = 0xB79BE0;
constexpr uint32_t kMatDark = 0x6A4C96;
constexpr int kMatWidth = 22;
constexpr double kPi = 3.14159265358979323846;

constexpr char kCodeGlyphs[] = "{};<>/=01";

bool IsWinter(const SYSTEMTIME& now)
{
    return now.wMonth == 12 || now.wMonth <= 2;
}

double Smooth(double t)
{
    t = std::clamp(t, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

double Lerp(double a, double b, double t)
{
    return a + (b - a) * t;
}

int Sign(double v)
{
    return (v > 0.0) - (v < 0.0);
}

}

bool Mate::Create(HINSTANCE instance)
{
    instance_ = instance;
    rng_.seed(std::random_device{}());
    Gdiplus::GdiplusStartupInput gdiplusInput;
    Gdiplus::GdiplusStartup(&gdiplusToken_, &gdiplusInput, nullptr);
    settings_.Load();
    icon_ = CreateCrabIcon(GetSystemMetrics(SM_CXSMICON));

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &Mate::WndProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_HAND);
    wc.hIcon = icon_;
    wc.hIconSm = icon_;
    wc.lpszClassName = kCrabClass;
    if (!RegisterClassExW(&wc)) {
        return false;
    }
    wc.lpszClassName = kTrayClass;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassExW(&wc)) {
        return false;
    }

    trayWnd_ = CreateWindowExW(0, kTrayClass, L"StrayClawd", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, instance, this);
    crab_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, kCrabClass, L"StrayClawd", WS_POPUP,
                            0, 0, 1, 1, nullptr, nullptr, instance, this);
    prop_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT, kCrabClass,
                            L"StrayClawd", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, instance, nullptr);
    if (!trayWnd_ || !crab_) {
        return false;
    }
    SetPropW(crab_, kDuoProp, reinterpret_cast<HANDLE>(1));

    POINT origin{0, 0};
    SetScale(ScaleAt(origin));
    taskbarCreated_ = RegisterWindowMessageW(L"TaskbarCreated");
    tray_.Add(trayWnd_, icon_, kMsgTray);

    QueryPerformanceFrequency(&qpcFreq_);
    QueryPerformanceCounter(&qpcLast_);
    hideNext_ = 3.0;
    SetTimer(crab_, kTimerId, 33, nullptr);
    UpdateKeyboardHook();
    return true;
}

Mate* Mate::hookOwner_ = nullptr;

void Mate::UpdateKeyboardHook()
{
    if (settings_.followTyping && !keyHook_) {
        hookOwner_ = this;
        keyHook_ = SetWindowsHookExW(WH_KEYBOARD_LL, &Mate::KeyboardProc, instance_, 0);
    } else if (!settings_.followTyping && keyHook_) {
        UnhookWindowsHookEx(keyHook_);
        keyHook_ = nullptr;
        hookOwner_ = nullptr;
    }
}

LRESULT CALLBACK Mate::KeyboardProc(int code, WPARAM wp, LPARAM lp)
{
    if (code == HC_ACTION && hookOwner_ && (wp == WM_KEYDOWN || wp == WM_SYSKEYDOWN)) {
        ++hookOwner_->keyPresses_;
        hookOwner_->keyRate_ += 1.0;
        hookOwner_->lastKeyT_ = hookOwner_->clock_;
    }
    return CallNextHookEx(nullptr, code, wp, lp);
}

void Mate::CheckTyping()
{
    if (!settings_.followTyping || keyRate_ < 2.5) {
        return;
    }
    if (act_ == Act::Sit || act_ == Act::Look || act_ == Act::Walk || act_ == Act::Think) {
        BeginAct(Act::Typing);
    }
}

void Mate::PickOutfit()
{
    SYSTEMTIME now{};
    GetLocalTime(&now);
    const unsigned long mmdd = now.wMonth * 100ul + now.wDay;
    const bool party = mmdd == 101 || (settings_.partyDate != 0 && settings_.partyDate == mmdd);
    const bool santa = now.wMonth == 12 && now.wDay >= 10 && now.wDay <= 26;
    const bool halloween = now.wMonth == 10 && now.wDay >= 24;
    const bool winter = IsWinter(now);
    outfit_ = Hat::None;
    snowing_ = winter && Rnd() < 0.5;
    if (party && Rnd() < 0.6) {
        outfit_ = Hat::Party;
    } else if (santa && Rnd() < (now.wDay == 24 || now.wDay == 25 ? 0.4 : 0.2)) {
        outfit_ = Hat::Santa;
    } else if (winter && Rnd() < 0.35) {
        outfit_ = Hat::Beanie;
    } else if (halloween && Rnd() < 0.35) {
        outfit_ = Hat::Witch;
    }
}

void Mate::ApplySeason(double dt)
{
    if (pose_.hat == Hat::None && outfit_ != Hat::None && state_ != State::Peek && state_ != State::SidePeek) {
        pose_.hat = outfit_;
        pose_.beard = outfit_ == Hat::Santa;
    }
    seasonT_ -= dt;
    if (seasonT_ > 0.0) {
        return;
    }
    if (outfit_ == Hat::Party) {
        seasonT_ = 0.3;
        static const uint32_t kConfetti[4] = {0xE86FB0, 0x4FC3E8, 0xF2C14E, 0x5DBB4A};
        Spawn('p', RndI(2, kCanvasW - 3), RndI(0, 8), Rnd(-6.0, 6.0), Rnd(8.0, 14.0), 3.0, kConfetti[RndI(0, 3)]);
    } else if (snowing_ || (state_ == State::Active && (act_ == Act::IceSkate || act_ == Act::Snowman))) {
        seasonT_ = 0.45;
        Spawn('p', RndI(2, kCanvasW - 3), RndI(0, 6), Rnd(-3.0, 3.0), Rnd(5.0, 9.0), 4.5, kSnow, 0.0, 0.9);
    } else {
        seasonT_ = 1.0;
    }
}

LRESULT CALLBACK Mate::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    }
    auto* self = reinterpret_cast<Mate*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (self) {
        return self->OnMessage(hwnd, msg, wp, lp);
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT Mate::OnMessage(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == taskbarCreated_ && taskbarCreated_ != 0) {
        if (hwnd == trayWnd_) {
            tray_.Add(trayWnd_, icon_, kMsgTray);
        }
        return 0;
    }

    switch (msg) {
    case WM_TIMER: {
        LARGE_INTEGER now{};
        QueryPerformanceCounter(&now);
        double dt = static_cast<double>(now.QuadPart - qpcLast_.QuadPart) / static_cast<double>(qpcFreq_.QuadPart);
        qpcLast_ = now;
        Tick(std::clamp(dt, 0.0, 0.1));
        return 0;
    }
    case kMsgTray:
        switch (LOWORD(lp)) {
        case WM_RBUTTONUP:
        case WM_CONTEXTMENU:
            tray_.ShowMenu(trayWnd_, settings_, state_ != State::Hidden);
            break;
        case WM_LBUTTONDBLCLK:
            ShowNow();
            break;
        default:
            break;
        }
        return 0;
    case kMsgShowNow:
        ShowNow();
        return 0;
    case kMsgReload:
        settings_.Load();
        UpdateKeyboardHook();
        return 0;
    case kMsgDuoAsk:
        OnDuoAsk(reinterpret_cast<HWND>(lp), wp);
        return 0;
    case kMsgDuoAccept:
        OnDuoAccept(reinterpret_cast<HWND>(lp), static_cast<int>(wp));
        return 0;
    case kMsgDuoDecline:
        OnDuoDecline(reinterpret_cast<HWND>(lp));
        return 0;
    case kMsgDuoEnd:
        OnDuoEnd(reinterpret_cast<HWND>(lp));
        return 0;
    case WM_COMMAND:
        OnCommand(LOWORD(wp));
        return 0;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_SETCURSOR:
        if (hwnd == crab_) {
            SetCursor(LoadCursorW(nullptr, IDC_HAND));
            return TRUE;
        }
        break;
    case WM_LBUTTONDOWN:
        if (hwnd == crab_ && state_ != State::Hidden) {
            SetCapture(crab_);
            mouseDown_ = true;
            dragging_ = false;
            GetCursorPos(&downPt_);
            lastMouse_ = downPt_;
            grabDx_ = downPt_.x - footX_;
            grabDy_ = downPt_.y - footY_;
        }
        return 0;
    case WM_MOUSEMOVE:
        if (mouseDown_ && !dragging_) {
            POINT c{};
            GetCursorPos(&c);
            if (std::abs(c.x - downPt_.x) > 4 || std::abs(c.y - downPt_.y) > 4) {
                dragging_ = true;
                bubble_ = -1;
                surface_ = Surface::None;
                surfHwnd_ = nullptr;
                side_ = 0;
                mouseVx_ = 0.0;
                mouseVy_ = 0.0;
                SetZ(ZMode::Free);
                Enter(State::Dragged);
            }
        }
        return 0;
    case WM_LBUTTONUP:
        if (mouseDown_) {
            const bool wasDrag = dragging_;
            mouseDown_ = false;
            dragging_ = false;
            ReleaseCapture();
            if (wasDrag) {
                StartFall(std::clamp(mouseVx_, -2000.0, 2000.0) * 0.5, std::clamp(mouseVy_ * 0.5, -1500.0, 0.0));
            } else {
                OnClick();
            }
        }
        return 0;
    case WM_CAPTURECHANGED:
        if (dragging_) {
            dragging_ = false;
            mouseDown_ = false;
            StartFall(0.0, 0.0);
        }
        mouseDown_ = false;
        return 0;
    case WM_RBUTTONUP:
        if (hwnd == crab_) {
            tray_.ShowMenu(trayWnd_, settings_, state_ != State::Hidden);
        }
        return 0;
    case WM_DESTROY:
        if (hwnd == trayWnd_) {
            PostQuitMessage(0);
        }
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void Mate::OnCommand(UINT id)
{
    switch (id) {
    case kCmdShow:
        ShowNow();
        break;
    case kCmdHide:
        HideNow();
        break;
    case kCmdRare:
    case kCmdNormal:
    case kCmdOften:
        settings_.frequency = static_cast<Frequency>(id - kCmdRare);
        settings_.Save();
        if (state_ == State::Hidden) {
            hideNext_ = std::min(hideNext_, NextDelay());
        }
        break;
    case kCmdPause:
        settings_.paused = !settings_.paused;
        settings_.Save();
        if (settings_.paused) {
            HideNow();
        }
        break;
    case kCmdAutostart:
        SetAutostart(!IsAutostart());
        break;
    case kCmdQuit:
        Shutdown();
        break;
    case kCmdFollowTyping:
        settings_.followTyping = !settings_.followTyping;
        settings_.Save();
        UpdateKeyboardHook();
        break;
    case kCmdConfigure:
        if (RunConfigDialog(instance_, settings_, [this](int id) { TestAnimation(id); })) {
            settings_.SaveAnimations();
            BroadcastReload();
        }
        break;
    case kCmdPartyToday: {
        SYSTEMTIME now{};
        GetLocalTime(&now);
        const unsigned long today = now.wMonth * 100ul + now.wDay;
        settings_.partyDate = settings_.partyDate == today ? 0 : today;
        settings_.Save();
        break;
    }
    default:
        break;
    }
}

void Mate::BroadcastReload()
{
    for (HWND h = FindWindowExW(nullptr, nullptr, kTrayClass, nullptr); h; h = FindWindowExW(nullptr, h, kTrayClass, nullptr)) {
        if (h != trayWnd_) {
            PostMessageW(h, kMsgReload, 0, 0);
        }
    }
}

void Mate::PlayAct(Act a)
{
    if (state_ == State::Active) {
        BeginAct(a);
    } else {
        pendingAct_ = static_cast<int>(a);
        if (state_ == State::Hidden) {
            Appear(false);
        }
    }
}

void Mate::Shutdown()
{
    KillTimer(crab_, kTimerId);
    if (keyHook_) {
        UnhookWindowsHookEx(keyHook_);
        keyHook_ = nullptr;
        hookOwner_ = nullptr;
    }
    tray_.Remove();
    RemovePropW(crab_, kDuoProp);
    DestroyWindow(crab_);
    crab_ = nullptr;
    if (prop_) {
        DestroyWindow(prop_);
        prop_ = nullptr;
    }
    if (memDc_) {
        SelectObject(memDc_, oldBmp_);
        DeleteObject(dib_);
        DeleteDC(memDc_);
        memDc_ = nullptr;
    }
    if (propDc_) {
        SelectObject(propDc_, propOldBmp_);
        DeleteObject(propDib_);
        DeleteDC(propDc_);
        propDc_ = nullptr;
    }
    if (icon_) {
        DestroyIcon(icon_);
        icon_ = nullptr;
    }
    if (gdiplusToken_) {
        Gdiplus::GdiplusShutdown(gdiplusToken_);
        gdiplusToken_ = 0;
    }
    DestroyWindow(trayWnd_);
}

void Mate::ShowNow()
{
    if (state_ == State::Hidden) {
        Appear(false);
    } else if (state_ == State::Active) {
        BeginReact(0);
    }
}

void Mate::HideNow()
{
    if (state_ == State::Active) {
        StartRetreat(true);
    } else if (state_ != State::Hidden && state_ != State::Retreat) {
        Hide();
    }
}

double Mate::NextDelay()
{
    switch (settings_.frequency) {
    case Frequency::Rare: return Rnd(300.0, 900.0);
    case Frequency::Often: return Rnd(20.0, 60.0);
    default: return Rnd(60.0, 300.0);
    }
}

double Mate::Rnd()
{
    return std::uniform_real_distribution<double>(0.0, 1.0)(rng_);
}

double Mate::Rnd(double a, double b)
{
    return a + (b - a) * Rnd();
}

int Mate::RndI(int a, int b)
{
    return std::uniform_int_distribution<int>(a, b)(rng_);
}

int Mate::ScaleAt(POINT pt) const
{
    HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    UINT dx = 96;
    UINT dy = 96;
    if (FAILED(GetDpiForMonitor(mon, MDT_EFFECTIVE_DPI, &dx, &dy))) {
        dx = 96;
    }
    return std::max(2, static_cast<int>(std::lround(4.0 * dx / 96.0)));
}

void Mate::SetScale(int scale)
{
    if (scale == scale_ && memDc_) {
        return;
    }
    scale_ = scale;
    canvas_.Resize(kCanvasW, kCanvasH, scale_);
    if (!memDc_) {
        memDc_ = CreateCompatibleDC(nullptr);
    } else {
        SelectObject(memDc_, oldBmp_);
        DeleteObject(dib_);
    }
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = canvas_.PixelWidth();
    bi.bmiHeader.biHeight = -canvas_.PixelHeight();
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    dib_ = CreateDIBSection(memDc_, &bi, DIB_RGB_COLORS, &bits_, nullptr, 0);
    oldBmp_ = SelectObject(memDc_, dib_);
}

void Mate::Spawn(char ch, double x, double y, double vx, double vy, double life, uint32_t color, double ay, double alpha)
{
    if (particles_.size() < 60) {
        particles_.push_back({ch, x, y, vx, vy, life, color, ay, alpha});
    }
}

void Mate::Puff(double x, double y, int count, uint32_t color)
{
    for (int i = 0; i < count; ++i) {
        const double a = 2.0 * kPi * i / count + Rnd(-0.3, 0.3);
        Spawn('*', x - 1, y - 1, std::cos(a) * 14.0, std::sin(a) * 9.0, 0.45, color);
    }
}

void Mate::Enter(State s)
{
    state_ = s;
    stateT_ = 0.0;
    stateFlag_ = 0;
    timerA_ = 0.0;
}

void Mate::Appear(bool allowSide)
{
    scanner_.Refresh();
    particles_.clear();
    bubble_ = -1;
    hop_ = 0.0;
    hopV_ = 0.0;
    fastRetreat_ = false;
    PickOutfit();
    if (allowSide && Rnd() * 100.0 < settings_.Weight(kAnimParachute)) {
        StartParachute();
        return;
    }
    if (allowSide && Rnd() * 100.0 < settings_.Weight(kAnimSidePeek) && PickSideSpot()) {
        Enter(State::SidePeek);
        Show();
        return;
    }
    if (!PickTopSpot(nullptr)) {
        PickGroundSpot();
    }
    shy_ = allowSide && Rnd() * 100.0 < settings_.Weight(kAnimShy);
    Enter(State::Peek);
    Show();
}

void Mate::Show()
{
    pose_ = Pose{};
    StepState(0.0);
    if (state_ == State::Hidden) {
        return;
    }
    zTopDone_ = false;
    UpdateZ(true);
    Render();
    ShowWindow(crab_, SW_SHOWNA);
    UpdateZ(true);
}

void Mate::Hide(double delay)
{
    ShowWindow(crab_, SW_HIDE);
    HideProp();
    if (mouseDown_) {
        mouseDown_ = false;
        dragging_ = false;
        ReleaseCapture();
    }
    state_ = State::Hidden;
    stateT_ = 0.0;
    particles_.clear();
    bubble_ = -1;
    surface_ = Surface::None;
    surfHwnd_ = nullptr;
    side_ = 0;
    zmode_ = ZMode::Free;
    fastRetreat_ = false;
    hideNext_ = delay > 0.0 ? delay : NextDelay();
}

void Mate::StartParachute()
{
    std::vector<HMONITOR> mons;
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR m, HDC, LPRECT, LPARAM lp) -> BOOL {
        reinterpret_cast<std::vector<HMONITOR>*>(lp)->push_back(m);
        return TRUE;
    }, reinterpret_cast<LPARAM>(&mons));
    if (mons.empty()) {
        return;
    }
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(mons[static_cast<size_t>(RndI(0, static_cast<int>(mons.size()) - 1))], &mi);
    const RECT wa = mi.rcWork;
    POINT center{(wa.left + wa.right) / 2, (wa.top + wa.bottom) / 2};
    SetScale(ScaleAt(center));
    const double s = scale_;
    particles_.clear();
    bubble_ = -1;
    hop_ = 0.0;
    hopV_ = 0.0;
    fastRetreat_ = false;
    surface_ = Surface::Ground;
    surfHwnd_ = nullptr;
    surfRect_ = wa;
    side_ = 0;
    chuteX0_ = Rnd(wa.left + 30.0 * s, std::max(wa.left + 30.0 * s, wa.right - 30.0 * s));
    footX_ = chuteX0_;
    footY_ = mi.rcMonitor.top - 2.0 * s;
    SetZ(ZMode::Free);
    Enter(State::Parachute);
    Show();
}

bool Mate::PickTopSpot(HWND only)
{
    const auto& wins = scanner_.Windows();
    std::vector<size_t> order;
    for (size_t i = 0; i < wins.size(); ++i) {
        if (wins[i].surface && (!only || wins[i].hwnd == only)) {
            order.push_back(i);
        }
    }
    std::shuffle(order.begin(), order.end(), rng_);
    if (!only && Rnd() < 0.6) {
        const HWND fg = GetAncestor(GetForegroundWindow(), GA_ROOT);
        for (size_t i = 0; i < order.size(); ++i) {
            if (wins[order[i]].hwnd == fg) {
                std::swap(order[0], order[i]);
                break;
            }
        }
    }
    for (size_t idx : order) {
        const RECT& r = wins[idx].rect;
        POINT center{(r.left + r.right) / 2, r.top};
        const int s = ScaleAt(center);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        GetMonitorInfoW(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST), &mi);
        if (r.top - 12 * s < mi.rcMonitor.top) {
            continue;
        }
        const int lo = r.left + 12 * s;
        const int hi = r.right - 12 * s;
        if (hi <= lo) {
            continue;
        }
        for (int attempt = 0; attempt < 8; ++attempt) {
            const int x = RndI(lo, hi);
            POINT edge{x, r.top + 3};
            POINT a{x - 8 * s, r.top - 6 * s};
            POINT b{x + 8 * s, r.top - 6 * s};
            if (scanner_.IsCovered(edge, idx) || scanner_.IsCovered(a, idx) || scanner_.IsCovered(b, idx)) {
                continue;
            }
            if (!Scanner::OnScreen(a) || !Scanner::OnScreen(b)) {
                continue;
            }
            SetScale(s);
            surface_ = Surface::Window;
            surfHwnd_ = wins[idx].hwnd;
            surfRect_ = r;
            side_ = 0;
            relX_ = x - r.left;
            edge_ = r.top;
            footX_ = x;
            footY_ = r.top + 11.0 * s;
            return true;
        }
    }
    return false;
}

bool Mate::PickSideSpot()
{
    const auto& wins = scanner_.Windows();
    std::vector<size_t> order;
    for (size_t i = 0; i < wins.size(); ++i) {
        if (wins[i].surface) {
            order.push_back(i);
        }
    }
    std::shuffle(order.begin(), order.end(), rng_);
    for (size_t idx : order) {
        const RECT& r = wins[idx].rect;
        POINT center{(r.left + r.right) / 2, (r.top + r.bottom) / 2};
        const int s = ScaleAt(center);
        int side = Rnd() < 0.5 ? -1 : 1;
        for (int attempt = 0; attempt < 2; ++attempt, side = -side) {
            const int y0 = r.top + 16 * s;
            const int y1 = r.bottom - 4 * s;
            if (y1 <= y0) {
                break;
            }
            const int fy = RndI(y0, y1);
            const int ex = side < 0 ? r.left : r.right;
            POINT out{ex + side * 4 * s, fy - 5 * s};
            POINT in{ex - side * 3, fy - 5 * s};
            if (scanner_.IsCovered(out, idx) || scanner_.IsCovered(in, idx) || !Scanner::OnScreen(out)) {
                continue;
            }
            SetScale(s);
            surface_ = Surface::Window;
            surfHwnd_ = wins[idx].hwnd;
            surfRect_ = r;
            side_ = side;
            relY_ = fy - r.top;
            footX_ = ex - side * 9.0 * s;
            footY_ = fy;
            return true;
        }
    }
    return false;
}

void Mate::PickGroundSpot()
{
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    POINT origin{0, 0};
    GetMonitorInfoW(MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY), &mi);
    const RECT wa = mi.rcWork;
    POINT corner{wa.left + 1, wa.bottom - 1};
    SetScale(ScaleAt(corner));
    surface_ = Surface::Ground;
    surfHwnd_ = nullptr;
    surfRect_ = wa;
    side_ = 0;
    relX_ = Rnd(20.0 * scale_, (wa.right - wa.left) - 20.0 * scale_);
    edge_ = wa.bottom;
    footX_ = wa.left + relX_;
    footY_ = wa.bottom + 11.0 * scale_;
}

bool Mate::FollowSurface()
{
    if (surface_ == Surface::Window) {
        if (!Scanner::IsAlive(surfHwnd_)) {
            return false;
        }
        RECT r{};
        if (!Scanner::GetFrame(surfHwnd_, &r)) {
            return false;
        }
        surfRect_ = r;
        if (side_ == 0) {
            MONITORINFO mi{};
            mi.cbSize = sizeof(mi);
            GetMonitorInfoW(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST), &mi);
            if (r.top - kCrabH * scale_ < mi.rcMonitor.top) {
                return false;
            }
        }
        edge_ = r.top;
    } else if (surface_ == Surface::Ground) {
        edge_ = surfRect_.bottom;
    } else {
        return false;
    }
    if (side_ == 0) {
        const double w = surfRect_.right - surfRect_.left;
        const double m = 10.0 * scale_;
        relX_ = std::clamp(relX_, m, std::max(m, w - m));
    }
    return true;
}

bool Mate::TryLand(double prevY)
{
    const double s = scale_;
    const auto& wins = scanner_.Windows();
    for (size_t i = 0; i < wins.size(); ++i) {
        if (!wins[i].surface) {
            continue;
        }
        const RECT& r = wins[i].rect;
        if (prevY > r.top || footY_ < r.top || footX_ < r.left + 4 * s || footX_ > r.right - 4 * s) {
            continue;
        }
        POINT p{static_cast<LONG>(footX_), r.top + 2};
        if (scanner_.IsCovered(p, i)) {
            continue;
        }
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        GetMonitorInfoW(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST), &mi);
        if (r.top - kCrabH * s < mi.rcMonitor.top) {
            continue;
        }
        surface_ = Surface::Window;
        surfHwnd_ = wins[i].hwnd;
        surfRect_ = r;
        side_ = 0;
        relX_ = footX_ - r.left;
        edge_ = r.top;
        footY_ = edge_;
        Enter(State::Land);
        return true;
    }

    POINT probe{static_cast<LONG>(footX_), static_cast<LONG>(prevY)};
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(MonitorFromPoint(probe, MONITOR_DEFAULTTONEAREST), &mi);
    if (footY_ >= mi.rcWork.bottom) {
        surface_ = Surface::Ground;
        surfHwnd_ = nullptr;
        surfRect_ = mi.rcWork;
        side_ = 0;
        relX_ = footX_ - mi.rcWork.left;
        edge_ = mi.rcWork.bottom;
        footY_ = edge_;
        Enter(State::Land);
        return true;
    }
    return false;
}

void Mate::StartActivities()
{
    actsLeft_ = RndI(4, 8);
    Enter(State::Active);
    if (pendingAct_ >= 0 || settings_.Weight(kAnimTyping) == 0) {
        NextActivity();
    } else {
        BeginAct(Act::Typing);
    }
}

void Mate::NextActivity()
{
    if (pendingAct_ >= 0) {
        const Act a = static_cast<Act>(pendingAct_);
        pendingAct_ = -1;
        BeginAct(a);
        return;
    }
    if (actsLeft_-- <= 0) {
        StartRetreat(false);
        return;
    }
    if (duoCooldown_ <= 0.0 && Rnd() * 100.0 < settings_.Weight(kAnimDuoChance) && TryDuo(-1)) {
        BeginAct(Act::Sit);
        actDur_ = std::max(actDur_, 1.5);
        return;
    }
    struct Weight {
        Act act;
        int weight;
    };
    SYSTEMTIME now{};
    GetLocalTime(&now);
    const int hour = now.wHour;
    const bool night = hour >= 21 || hour < 6;
    const bool evening = hour >= 18 || hour < 6 || (hour >= 13 && hour < 15);
    const bool morning = hour >= 6 && hour < 11;
    const bool winter = IsWinter(now);
    const Settings& c = settings_;
    const Weight kTable[] = {
        {Act::Typing, c.Weight(kAnimTyping)}, {Act::Walk, c.Weight(kAnimWalk)}, {Act::Wave, c.Weight(kAnimWave)},
        {Act::Look, c.Weight(kAnimLook)}, {Act::Dance, c.Weight(kAnimDance)},
        {Act::Sleep, c.Weight(kAnimSleep) * (night ? 4 : 1)}, {Act::Think, c.Weight(kAnimThink)},
        {Act::Sneeze, c.Weight(kAnimSneeze)}, {Act::Sit, c.Weight(kAnimSit)},
        {Act::Build, c.Weight(kAnimBuild)}, {Act::Paint, c.Weight(kAnimPaint)}, {Act::Magic, c.Weight(kAnimMagic)},
        {Act::Cook, c.Weight(kAnimCook)}, {Act::Wizard, c.Weight(kAnimWizard)},
        {Act::GreyWizard, c.Weight(kAnimGreyWizard)}, {Act::Rocket, c.Weight(kAnimRocket)},
        {Act::Dust, c.Weight(kAnimDust)}, {Act::Sweep, c.Weight(kAnimSweep)}, {Act::Yoga, c.Weight(kAnimYoga)},
        {Act::Fish, c.Weight(kAnimFish)}, {Act::Read, c.Weight(kAnimRead)}, {Act::Juggle, c.Weight(kAnimJuggle)},
        {Act::Water, c.Weight(kAnimWater)}, {Act::Fitness, c.Weight(kAnimFitness)},
        {Act::Skate, c.Weight(kAnimSkate)}, {Act::Umbrella, c.Weight(kAnimUmbrella)},
        {Act::Coffee, morning ? c.Weight(kAnimCoffee) : 0}, {Act::Yawn, evening ? c.Weight(kAnimYawn) : 0},
        {Act::Portal, c.Weight(kAnimPortal)}, {Act::Climb, c.Weight(kAnimClimb)},
        {Act::Duck, c.Weight(kAnimDuck)}, {Act::Stack, c.Weight(kAnimStack)},
        {Act::Spill, c.Weight(kAnimSpill)}, {Act::Merge, c.Weight(kAnimMerge)},
        {Act::IceSkate, winter ? c.Weight(kAnimIceSkate) : 0}, {Act::Snowman, winter ? c.Weight(kAnimSnowman) : 0},
    };
    int total = 0;
    for (const Weight& w : kTable) {
        total += w.weight;
    }
    Act pick = Act::Sit;
    if (total <= 0) {
        BeginAct(pick);
        return;
    }
    for (int attempt = 0; attempt < 3; ++attempt) {
        int r = RndI(0, total - 1);
        for (const Weight& w : kTable) {
            if (r < w.weight) {
                pick = w.act;
                break;
            }
            r -= w.weight;
        }
        if (pick != act_) {
            break;
        }
    }
    BeginAct(pick);
}

void Mate::BeginAct(Act a)
{
    act_ = a;
    actT_ = 0.0;
    actFlag_ = 0;
    counter_ = 0;
    timerA_ = 0.0;
    timerB_ = 0.0;
    bubble_ = -1;
    phase_ = 0;
    liftPos_ = 0.0;
    liftV_ = 0.0;
    flyY_ = 0.0;
    overX_ = 0.0;
    const double s = scale_;
    switch (a) {
    case Act::Build: actDur_ = 8.4; break;
    case Act::Paint: {
        actDur_ = 9.0;
        LoadWallpaperThumb();
        std::fill(std::begin(revealed_), std::end(revealed_), false);
        const double w = surfRect_.right - surfRect_.left;
        easelSide_ = (w - relX_) >= relX_ ? 1 : -1;
        break;
    }
    case Act::Magic: actDur_ = 6.2; break;
    case Act::Wizard: actDur_ = 7.0; break;
    case Act::GreyWizard: actDur_ = 7.2; break;
    case Act::Rocket:
        actDur_ = 20.0;
        propSide_ = SideWithRoom();
        break;
    case Act::Dust: actDur_ = 7.0; break;
    case Act::Yoga: actDur_ = 11.0; break;
    case Act::Sweep:
        actDur_ = 7.5;
        dir_ = SideWithRoom();
        break;
    case Act::Cook: actDur_ = 7.6; break;
    case Act::Stare: {
        actDur_ = Rnd(2.5, 4.0);
        farT_ = 0.0;
        spinAcc_ = 0.0;
        spinIdle_ = 0.0;
        POINT c{};
        GetCursorPos(&c);
        lastAngle_ = std::atan2(c.y - (footY_ - 5.0 * s), c.x - footX_);
        break;
    }
    case Act::Dizzy: actDur_ = 3.0; break;
    case Act::Sit: actDur_ = Rnd(2.0, 4.0); break;
    case Act::Typing:
        actDur_ = Rnd(5.0, 12.0);
        counter_ = RndI(15, 35);
        break;
    case Act::Walk: {
        actDur_ = 8.0;
        const double w = surfRect_.right - surfRect_.left;
        const double m = 10.0 * s;
        targetRel_ = Rnd(m, std::max(m, w - m));
        if (std::abs(targetRel_ - relX_) < 15.0 * s) {
            targetRel_ = std::clamp(relX_ + (Rnd() < 0.5 ? -1.0 : 1.0) * Rnd(20.0 * s, 60.0 * s), m, std::max(m, w - m));
        }
        dir_ = targetRel_ >= relX_ ? 1 : -1;
        break;
    }
    case Act::Wave: actDur_ = 2.5; break;
    case Act::Look: actDur_ = 4.0; break;
    case Act::Dance: actDur_ = Rnd(4.0, 6.0); break;
    case Act::Sleep: actDur_ = Rnd(6.0, 12.0); break;
    case Act::Think: actDur_ = 2.6; break;
    case Act::Sneeze: actDur_ = 2.0; break;
    case Act::React: actDur_ = 1.2; break;
    case Act::Fish:
        timerB_ = 0.9 + Rnd(2.0, 4.0);
        actDur_ = timerB_ + 3.2;
        catchKind_ = Rnd() < 0.7 ? 0 : 1;
        break;
    case Act::Read: actDur_ = 8.0; break;
    case Act::Juggle:
        actDur_ = 6.6;
        catchKind_ = Rnd() < 0.4 ? 1 : 0;
        juggleDrop_ = -1;
        break;
    case Act::Water: {
        actDur_ = 7.0;
        propSide_ = SideWithRoom();
        if (settings_.plantLevel > 5) {
            settings_.plantLevel = 0;
            settings_.Save();
        }
        break;
    }
    case Act::Fitness: actDur_ = 8.0; break;
    case Act::Skate:
        actDur_ = 8.0;
        dir_ = Rnd() < 0.5 ? -1 : 1;
        skatePos_ = relX_;
        targetRel_ = relX_ + dir_ * Rnd(150.0 * s, 320.0 * s);
        break;
    case Act::Umbrella: actDur_ = 9.0; break;
    case Act::Coffee: actDur_ = 6.0; break;
    case Act::Yawn: actDur_ = 3.5; break;
    case Act::Chase: actDur_ = 6.0; break;
    case Act::Duo: actDur_ = 1.0; break;
    case Act::Duck:
        actDur_ = 8.6;
        propSide_ = SideWithRoom();
        break;
    case Act::Stack:
        actDur_ = 9.0;
        propSide_ = SideWithRoom();
        break;
    case Act::Spill:
        actDur_ = 9.0;
        propSide_ = SideWithRoom();
        break;
    case Act::Merge: actDur_ = 8.6; break;
    case Act::IceSkate:
        actDur_ = 9.0;
        dir_ = SideWithRoom();
        break;
    case Act::Snowman:
        actDur_ = 11.0;
        propSide_ = SideWithRoom();
        break;
    case Act::Portal:
    case Act::Climb: {
        const bool ok = a == Act::Portal ? FindPortalTarget() : FindClimbTarget();
        if (!ok) {
            act_ = Act::Sit;
            actDur_ = Rnd(2.0, 4.0);
            if (forcedAct_) {
                Spawn('?', kCrabX + 6, kCrabY - 8, 0.0, -6.0, 1.0, kWhite);
            }
            break;
        }
        jumpFrom_ = relX_;
        if (a == Act::Portal) {
            jumpSide_ = SideWithRoom();
            actDur_ = 5.4;
        } else {
            jumpWalk_ = std::clamp(std::abs(jumpTo_ - relX_) / (30.0 * s), 0.2, 10.0);
            actDur_ = jumpWalk_ + 0.5 + 1.8 + 1.4;
        }
        break;
    }
    }
    forcedAct_ = false;
}

int Mate::SideWithRoom() const
{
    const double w = surfRect_.right - surfRect_.left;
    return (w - relX_) >= relX_ ? 1 : -1;
}

void Mate::BeginReact(int kind)
{
    BeginAct(Act::React);
    reactKind_ = kind;
    switch (kind) {
    case 0:
        hopV_ = 45.0;
        Spawn('h', kCrabX + 1, kCrabY - 6, -4.0, -10.0, 1.2, kHeart);
        Spawn('h', kCrabX + 10, kCrabY - 8, 4.0, -12.0, 1.2, kHeart);
        actDur_ = 1.2;
        break;
    case 1:
        Spawn('h', kCrabX + 5, kCrabY - 7, 0.0, -10.0, 1.0, kHeart);
        actDur_ = 1.0;
        break;
    default:
        hopV_ = 30.0;
        Spawn('!', kCrabX + 6, kCrabY - 7, 0.0, -8.0, 0.9, kBang);
        actDur_ = 0.9;
        break;
    }
}

void Mate::StartRetreat(bool fast)
{
    fastRetreat_ = fast;
    bubble_ = -1;
    Enter(State::Retreat);
}

void Mate::StartFall(double vx, double vy)
{
    scanner_.Refresh();
    fallScan_ = 0.25;
    surface_ = Surface::None;
    surfHwnd_ = nullptr;
    side_ = 0;
    bubble_ = -1;
    vx_ = vx;
    vy_ = vy;
    overX_ = 0.0;
    panicFall_ = false;
    SetZ(ZMode::Free);
    Enter(State::Falling);
}

void Mate::OnClick()
{
    if (state_ == State::Peek) {
        shy_ = true;
        stateT_ = std::max(stateT_, 2.3);
        return;
    }
    if (state_ != State::Active) {
        return;
    }
    if (act_ == Act::Sleep) {
        BeginReact(2);
        return;
    }
    const int k = RndI(0, 9);
    if (k < 4) {
        BeginReact(0);
    } else if (k < 7) {
        BeginReact(1);
    } else {
        StartRetreat(true);
    }
}

void Mate::SetZ(ZMode mode)
{
    if (mode != zmode_) {
        zmode_ = mode;
        zTopDone_ = false;
    }
}

void Mate::UpdateZ(bool force)
{
    constexpr UINT kFlags = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER;
    switch (zmode_) {
    case ZMode::Behind:
        if (surfHwnd_) {
            HWND next = GetWindow(surfHwnd_, GW_HWNDNEXT);
            while (next && next != crab_ && IsCrab(next)) {
                next = GetWindow(next, GW_HWNDNEXT);
            }
            if (force || next != crab_) {
                SetWindowPos(crab_, surfHwnd_, 0, 0, 0, 0, kFlags);
            }
        }
        break;
    case ZMode::Above:
        if (surfHwnd_) {
            HWND prev = GetWindow(surfHwnd_, GW_HWNDPREV);
            while (prev && prev != crab_ && IsCrab(prev)) {
                prev = GetWindow(prev, GW_HWNDPREV);
            }
            if (prev == crab_ && !force) {
                break;
            }
            HWND after = HWND_TOP;
            if (prev && prev != crab_ && !(GetWindowLongPtrW(prev, GWL_EXSTYLE) & WS_EX_TOPMOST)) {
                after = prev;
            }
            SetWindowPos(crab_, after, 0, 0, 0, 0, kFlags);
        }
        break;
    case ZMode::Free:
        if (force || !zTopDone_) {
            SetWindowPos(crab_, HWND_TOP, 0, 0, 0, 0, kFlags);
            zTopDone_ = true;
        }
        break;
    }
}

void Mate::Tick(double dt)
{
    clock_ += dt;
    blinkT_ -= dt;
    if (blinkT_ < -0.13) {
        blinkT_ = Rnd(2.0, 5.0);
    }

    for (Particle& p : particles_) {
        p.life -= dt;
        p.vy += p.ay * dt;
        p.x += p.vx * dt;
        p.y += p.vy * dt;
    }
    particles_.erase(std::remove_if(particles_.begin(), particles_.end(), [](const Particle& p) { return p.life <= 0.0; }),
                     particles_.end());

    if (hopV_ != 0.0 || hop_ > 0.0) {
        hopV_ -= 160.0 * dt;
        hop_ += hopV_ * dt;
        if (hop_ <= 0.0) {
            hop_ = 0.0;
            hopV_ = 0.0;
        }
    }

    if (state_ != State::Hidden) {
        stateT_ += dt;
    }
    pose_ = Pose{};
    shake_ = 0;
    lift_ = 0;
    ladderH_ = 0;
    rocketLevel_ = 0;
    rocketShift_ = 0;
    dustPile_ = 0;
    yogaMat_ = 0;
    rocketRide_ = false;
    rocketFlame_ = 0;
    easel_ = false;
    chuteFold_ = -1;
    stars_ = false;
    juggle_ = false;
    plantLevel_ = -1;
    rainbow_ = 0;
    bobberY_ = -1;
    speech_ = nullptr;
    speechChars_ = 1000;
    duoProp_ = 0;
    duoLevel_ = 0;
    duoFlame_ = 0;
    signDrop_ = -1;
    duoCount_ = 0;
    duoBalls_ = false;
    duoGone_ = false;
    sink_ = 0;
    portalX_ = -1;
    duoBig_ = false;
    rpsSign_ = -1;
    bugIcon_ = 0;
    ownProp_ = 0;
    duckDir_ = 0;
    duckBob_ = 0;
    duckQuack_ = false;
    plates_ = 0;
    plateLean_ = 0;
    flyPlateX_ = -1;
    bulb_ = false;
    mug_ = 0;
    spill_ = 0;
    sheetGap_ = -1;
    taped_ = false;
    devSpeech_ = nullptr;
    snowman_ = 0;
    snowmanWave_ = false;
    snowCarry_ = 0;
    keyRate_ *= std::exp(-dt);
    if (state_ == State::Active) {
        CheckTyping();
        duoCooldown_ -= dt;
    }
    StepState(dt);
    keyPresses_ = 0;
    if ((peer_ || peer2_) && !(state_ == State::Active && act_ == Act::Duo)) {
        if (!duoDetached_) {
            for (HWND h : {peer_, peer2_}) {
                if (h) {
                    PostMessageW(h, kMsgDuoEnd, 0, reinterpret_cast<LPARAM>(crab_));
                }
            }
        }
        peer_ = nullptr;
        peer2_ = nullptr;
    }
    if (askPeer_) {
        askT_ -= dt;
        if (askT_ <= 0.0) {
            EndAsk();
        }
    }
    if (state_ == State::Hidden) {
        return;
    }
    ApplySeason(dt);
    if (pose_.eyes == Eyes::Open && blinkT_ < 0.0) {
        pose_.eyes = Eyes::Closed;
    }
    UpdateZ(false);
    Render();
}

void Mate::StepState(double dt)
{
    const double s = scale_;
    const double t = stateT_;

    switch (state_) {
    case State::Hidden:
        if (!settings_.paused) {
            hideNext_ -= dt;
            if (hideNext_ <= 0.0) {
                Appear(true);
            }
        }
        return;

    case State::SidePeek: {
        if (!FollowSurface()) {
            Hide(Rnd(10.0, 30.0));
            return;
        }
        SetZ(ZMode::Behind);
        const double ex = side_ < 0 ? surfRect_.left : surfRect_.right;
        const double hidden = ex - side_ * 9.0 * s;
        const double out = ex - side_ * 1.0 * s;
        double k = 1.0;
        if (t < 0.5) {
            k = Smooth(t / 0.5);
        } else if (t >= 1.9) {
            k = 1.0 - Smooth((t - 1.9) / 0.4);
        }
        footX_ = Lerp(hidden, out, k);
        footY_ = surfRect_.top + relY_;
        pose_.lookX = side_;
        if (t > 1.2 && t < 1.32) {
            pose_.eyes = Eyes::Closed;
        }
        if (t >= 0.6 && stateFlag_ == 0) {
            stateFlag_ = 1;
            Spawn('?', kCrabX + (side_ < 0 ? 1 : 11), kCrabY - 7, 0.0, -6.0, 1.0, kWhite);
        }
        if (t >= 2.3) {
            const HWND w = surfHwnd_;
            scanner_.Refresh();
            side_ = 0;
            particles_.clear();
            if (!PickTopSpot(w) && !PickTopSpot(nullptr)) {
                PickGroundSpot();
            }
            shy_ = false;
            Enter(State::Peek);
        }
        return;
    }

    case State::Peek: {
        if (!FollowSurface()) {
            Hide(Rnd(10.0, 30.0));
            return;
        }
        SetZ(surface_ == Surface::Window ? ZMode::Behind : ZMode::Free);
        footX_ = surfRect_.left + relX_;
        const double down = edge_ + 11.0 * s;
        const double peek = edge_ + 5.0 * s;
        if (t < 0.5) {
            footY_ = Lerp(down, peek, Smooth(t / 0.5));
        } else if (t < 2.3) {
            footY_ = peek;
            pose_.lookX = t < 1.1 ? -1 : (t < 1.7 ? 1 : 0);
            if (t > 1.95 && t < 2.07) {
                pose_.eyes = Eyes::Closed;
            }
        } else if (shy_) {
            if (stateFlag_ == 0) {
                stateFlag_ = 1;
                Spawn('!', kCrabX + 6, kCrabY - 10, 0.0, -6.0, 0.8, kBang);
            }
            pose_.eyes = Eyes::Surprised;
            footY_ = Lerp(peek, down, Smooth((t - 2.3) / 0.3));
            if (t >= 2.7) {
                Hide(Rnd(8.0, 25.0));
            }
        } else {
            footY_ = peek;
            Enter(State::Emerge);
        }
        return;
    }

    case State::Emerge: {
        if (!FollowSurface()) {
            Hide(Rnd(10.0, 30.0));
            return;
        }
        footX_ = surfRect_.left + relX_;
        if (t < 0.25) {
            SetZ(surface_ == Surface::Window ? ZMode::Behind : ZMode::Free);
            footY_ = Lerp(edge_ + 5.0 * s, edge_, Smooth(t / 0.25));
        } else {
            SetZ(surface_ == Surface::Window ? ZMode::Above : ZMode::Free);
            footY_ = edge_;
            if (stateFlag_ == 0) {
                stateFlag_ = 1;
                hopV_ = 40.0;
            }
            pose_.eyes = Eyes::Happy;
            if (t >= 0.8) {
                StartActivities();
            }
        }
        return;
    }

    case State::Active:
        if (!FollowSurface()) {
            StartFall(0.0, 0.0);
            return;
        }
        SetZ(surface_ == Surface::Window && flyY_ <= 0.0 ? ZMode::Above : ZMode::Free);
        coverCheck_ -= dt;
        if (coverCheck_ <= 0.0) {
            coverCheck_ = 0.5;
            if (surface_ == Surface::Window) {
                scanner_.Refresh();
                bool covered = false;
                const auto& wins = scanner_.Windows();
                for (size_t i = 0; i < wins.size(); ++i) {
                    if (wins[i].hwnd == surfHwnd_) {
                        POINT head{static_cast<LONG>(footX_), static_cast<LONG>(footY_ - 5.0 * s)};
                        covered = scanner_.IsCovered(head, i);
                        break;
                    }
                }
                coveredT_ = covered ? coveredT_ + 0.5 : 0.0;
                if (coveredT_ >= 2.0) {
                    coveredT_ = 0.0;
                    Hide(Rnd(5.0, 15.0));
                    return;
                }
            } else if (static_cast<int>(clock_ / 0.5) % 4 == 0) {
                zTopDone_ = false;
            }
        }
        actT_ += dt;
        CheckStare(dt);
        StepActivity(dt);
        if (state_ == State::Active) {
            footX_ = surfRect_.left + relX_ + overX_;
            footY_ = edge_ - flyY_;
        }
        return;

    case State::Retreat: {
        if (!FollowSurface()) {
            Hide();
            return;
        }
        footX_ = surfRect_.left + relX_;
        const double start = fastRetreat_ ? 0.5 : 1.2;
        const double slide = fastRetreat_ ? 0.25 : 0.5;
        if (t < start) {
            SetZ(surface_ == Surface::Window ? ZMode::Above : ZMode::Free);
            footY_ = edge_;
            if (fastRetreat_) {
                pose_.eyes = Eyes::Surprised;
                if (stateFlag_ == 0) {
                    stateFlag_ = 1;
                    hopV_ = 30.0;
                    Spawn('!', kCrabX + 6, kCrabY - 8, 0.0, -8.0, 0.8, kBang);
                }
            } else {
                pose_.eyes = Eyes::Happy;
                pose_.right = (static_cast<int>(t / 0.2) % 2) ? Claw::High : Claw::Up;
            }
        } else {
            SetZ(surface_ == Surface::Window ? ZMode::Behind : ZMode::Free);
            footY_ = Lerp(edge_, edge_ + 11.0 * s, Smooth((t - start) / slide));
            if (t >= start + slide) {
                Hide();
            }
        }
        return;
    }

    case State::Falling: {
        const double prevY = footY_;
        vy_ = std::min(vy_ + 600.0 * s * dt, 400.0 * s);
        footY_ += vy_ * dt;
        footX_ += vx_ * dt;
        vx_ *= std::exp(-1.5 * dt);
        const double vl = GetSystemMetrics(SM_XVIRTUALSCREEN);
        const double vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
        footX_ = std::clamp(footX_, vl + 10.0 * s, vl + vw - 10.0 * s);
        pose_.legs = Legs::Spread;
        pose_.left = Claw::High;
        pose_.right = Claw::High;
        pose_.eyes = Eyes::Surprised;
        if (panicFall_) {
            const bool ph = static_cast<int>(t / 0.08) % 2 == 0;
            pose_.left = ph ? Claw::High : Claw::Up;
            pose_.right = ph ? Claw::Up : Claw::High;
            pose_.legs = ph ? Legs::LiftLeft : Legs::LiftRight;
            shake_ = ph ? 1 : -1;
            timerA_ -= dt;
            if (timerA_ <= 0.0) {
                timerA_ = 0.2;
                Spawn('d', ph ? kCrabX + 15 : kCrabX - 2, kCrabY - 3, ph ? 8.0 : -8.0, -10.0, 0.5, kDrop);
            }
        }
        SetZ(ZMode::Free);
        fallScan_ -= dt;
        if (fallScan_ <= 0.0) {
            scanner_.Refresh();
            fallScan_ = 0.25;
        }
        if (vy_ > 0.0 && TryLand(prevY)) {
            POINT foot{static_cast<LONG>(footX_), static_cast<LONG>(footY_)};
            SetScale(ScaleAt(foot));
            if (vy_ > 250.0 * s) {
                Spawn('*', kCrabX - 2, kCrabY + 2, -10.0, -8.0, 0.6, kBang);
                Spawn('*', kCrabX + 15, kCrabY + 2, 10.0, -8.0, 0.6, kBang);
            }
            return;
        }
        const double vt = GetSystemMetrics(SM_YVIRTUALSCREEN);
        const double vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
        if (footY_ > vt + vh + 100.0 * s) {
            Hide();
        }
        return;
    }

    case State::Dragged: {
        POINT c{};
        GetCursorPos(&c);
        if (dt > 0.0) {
            mouseVx_ = 0.6 * mouseVx_ + 0.4 * (c.x - lastMouse_.x) / dt;
            mouseVy_ = 0.6 * mouseVy_ + 0.4 * (c.y - lastMouse_.y) / dt;
        }
        lastMouse_ = c;
        footX_ = c.x - grabDx_;
        footY_ = c.y - grabDy_;
        SetZ(ZMode::Free);
        const int ph = static_cast<int>(t / 0.1) % 2;
        pose_.eyes = Eyes::Surprised;
        pose_.legs = ph ? Legs::Spread : Legs::Stand;
        pose_.left = ph ? Claw::High : Claw::Up;
        pose_.right = ph ? Claw::Up : Claw::High;
        timerA_ -= dt;
        if (timerA_ <= 0.0) {
            timerA_ = 0.7;
            Spawn('d', kCrabX + 14, kCrabY - 3, 2.0, 8.0, 0.6, kDrop);
        }
        return;
    }

    case State::Land:
        if (!FollowSurface()) {
            StartFall(0.0, 0.0);
            return;
        }
        SetZ(surface_ == Surface::Window ? ZMode::Above : ZMode::Free);
        footX_ = surfRect_.left + relX_;
        footY_ = edge_;
        pose_.body = Body::Squash;
        pose_.eyes = t < 0.12 ? Eyes::Closed : Eyes::Open;
        if (t > 0.3) {
            if (actsLeft_ < 2) {
                actsLeft_ = RndI(2, 4);
            }
            Enter(State::Active);
            act_ = Act::Sit;
            NextActivity();
        }
        return;

    case State::Parachute:
        if (stateFlag_ == 0) {
            footY_ += 45.0 * s * dt;
            footX_ = chuteX0_ + std::sin(t * 1.3) * 6.0 * s;
            chuteFold_ = 0;
            pose_.left = Claw::High;
            pose_.right = Claw::High;
            pose_.legs = (static_cast<int>(t / 0.5) % 2) ? Legs::LiftLeft : Legs::LiftRight;
            pose_.lookX = static_cast<int>(t / 1.4) % 3 - 1;
            pose_.lookY = (static_cast<int>(t / 2.1) % 2) ? 1 : 0;
            SetZ(ZMode::Free);
            if (footY_ >= surfRect_.bottom) {
                footY_ = surfRect_.bottom;
                relX_ = footX_ - surfRect_.left;
                edge_ = surfRect_.bottom;
                stateFlag_ = 1;
                landT_ = t;
            }
        } else {
            const double lt = t - landT_;
            footY_ = edge_;
            pose_.body = lt < 0.25 ? Body::Squash : Body::Normal;
            pose_.eyes = lt < 0.25 ? Eyes::Closed : Eyes::Happy;
            chuteFold_ = lt < 0.25 ? 1 : (lt < 0.6 ? 2 : -1);
            if (lt >= 0.6 && stateFlag_ == 1) {
                stateFlag_ = 2;
                Puff(kCrabX + 8, kCrabY + 8, 6, kWhite);
            }
            if (lt >= 1.0) {
                StartActivities();
            }
        }
        return;
    }
}

void Mate::CheckStare(double dt)
{
    stareCooldown_ -= dt;
    const double s = scale_;
    POINT c{};
    GetCursorPos(&c);
    const double dx = c.x - footX_;
    const double dy = c.y - (footY_ - 5.0 * s);
    const bool isNear = std::hypot(dx, dy) < 70.0 * s;
    const bool interruptible = act_ == Act::Sit || act_ == Act::Typing || act_ == Act::Walk || act_ == Act::Look;
    if (isNear && !cursorNear_ && interruptible && stareCooldown_ <= 0.0) {
        const double roll = Rnd() * 100.0;
        const double stare = settings_.Weight(kAnimStare);
        if (roll < stare) {
            BeginAct(Act::Stare);
            stareCooldown_ = Rnd(15.0, 30.0);
        } else if (roll < stare + settings_.Weight(kAnimChase) && dy < 0.0 && dy > -80.0 * s) {
            BeginAct(Act::Chase);
            stareCooldown_ = Rnd(15.0, 30.0);
        } else {
            stareCooldown_ = 3.0;
        }
    }
    cursorNear_ = isNear;
}

void Mate::LoadWallpaperThumb()
{
    wchar_t path[MAX_PATH] = {};
    if (SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, path, 0) && path[0] != L'\0') {
        Gdiplus::Bitmap src(path);
        if (src.GetLastStatus() == Gdiplus::Ok && src.GetWidth() > 0) {
            Gdiplus::Bitmap dst(7, 5, PixelFormat32bppARGB);
            Gdiplus::Graphics g(&dst);
            g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBilinear);
            g.DrawImage(&src, 0, 0, 7, 5);
            for (int y = 0; y < 5; ++y) {
                for (int x = 0; x < 7; ++x) {
                    Gdiplus::Color col;
                    dst.GetPixel(x, y, &col);
                    painting_[y * 7 + x] = (static_cast<uint32_t>(col.GetR()) << 16) |
                                           (static_cast<uint32_t>(col.GetG()) << 8) | col.GetB();
                }
            }
            return;
        }
    }
    const COLORREF d = GetSysColor(COLOR_DESKTOP);
    for (uint32_t& p : painting_) {
        const int v = RndI(-14, 14);
        const int r = std::clamp(static_cast<int>(GetRValue(d)) + v, 0, 255);
        const int g = std::clamp(static_cast<int>(GetGValue(d)) + v, 0, 255);
        const int b = std::clamp(static_cast<int>(GetBValue(d)) + v, 0, 255);
        p = (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(b);
    }
}

void Mate::StepActivity(double dt)
{
    const double s = scale_;
    POINT cur{};
    GetCursorPos(&cur);
    const double dx = cur.x - footX_;
    const double dy = cur.y - (footY_ - 5.0 * s);
    const double dist = std::hypot(dx, dy);
    const bool breathe = std::fmod(clock_, 1.8) < 0.18;
    bool done = actT_ >= actDur_;

    switch (act_) {
    case Act::Sit:
        if (breathe) {
            pose_.body = Body::Crouch;
        }
        pose_.lookX = static_cast<int>(actT_ / 1.3) % 3 - 1;
        break;

    case Act::Typing:
        pose_.keyboard = true;
        if (settings_.followTyping && clock_ - lastKeyT_ < 1.0) {
            actDur_ = std::max(actDur_, actT_ + 1.5);
            done = false;
            timerB_ = 0.0;
            timerA_ -= dt;
            if (keyPresses_ > 0) {
                keyPresses_ = 0;
                timerA_ = 0.12;
                actFlag_ = 1 - actFlag_;
                pressedKey_ = actFlag_ == 0 ? RndI(2, 7) : RndI(8, 13);
                if (Rnd() < 0.3) {
                    const char ch = kCodeGlyphs[RndI(0, static_cast<int>(sizeof(kCodeGlyphs)) - 2)];
                    Spawn(ch, kCrabX + pressedKey_ - 1, kCrabY - 6, Rnd(-4.0, 4.0), Rnd(-15.0, -9.0), Rnd(0.8, 1.3), kCode);
                }
            }
            const bool down = timerA_ > 0.0;
            pose_.left = (actFlag_ == 0 && down) ? Claw::Down : Claw::Mid;
            pose_.right = (actFlag_ == 1 && down) ? Claw::Down : Claw::Mid;
            pose_.pressedKey = down ? pressedKey_ : -1;
            pose_.lookY = 1;
        } else if (timerB_ > 0.0) {
            timerB_ -= dt;
            pose_.lookY = -1;
            if (std::fmod(timerB_, 0.5) < 0.2) {
                pose_.body = Body::Crouch;
            }
            if (timerB_ <= 0.0) {
                counter_ = RndI(15, 35);
            }
        } else {
            timerA_ -= dt;
            if (timerA_ <= 0.0) {
                timerA_ = Rnd(0.07, 0.16);
                actFlag_ = RndI(0, 1);
                pressedKey_ = actFlag_ == 0 ? RndI(2, 7) : RndI(8, 13);
                if (Rnd() < 0.35) {
                    const char ch = kCodeGlyphs[RndI(0, static_cast<int>(sizeof(kCodeGlyphs)) - 2)];
                    Spawn(ch, kCrabX + pressedKey_ - 1, kCrabY - 6, Rnd(-4.0, 4.0), Rnd(-15.0, -9.0), Rnd(0.8, 1.3), kCode);
                }
                if (--counter_ <= 0) {
                    timerB_ = Rnd(0.8, 1.6);
                }
            }
            const bool down = timerA_ > 0.04;
            pose_.left = (actFlag_ == 0 && down) ? Claw::Down : Claw::Mid;
            pose_.right = (actFlag_ == 1 && down) ? Claw::Down : Claw::Mid;
            pose_.pressedKey = down ? pressedKey_ : -1;
            pose_.lookY = 1;
        }
        break;

    case Act::Walk: {
        relX_ += 16.0 * s * dt * dir_;
        const bool reached = (dir_ > 0 && relX_ >= targetRel_) || (dir_ < 0 && relX_ <= targetRel_);
        const int ph = static_cast<int>(actT_ / 0.11) % 4;
        pose_.legs = ph == 1 ? Legs::LiftLeft : (ph == 3 ? Legs::LiftRight : Legs::Stand);
        pose_.lookX = dir_;
        done = reached || actT_ >= actDur_;
        break;
    }

    case Act::Wave: {
        const int side = Sign(dx) == 0 ? 1 : Sign(dx);
        pose_.eyes = Eyes::Happy;
        pose_.lookX = side;
        const Claw c = (static_cast<int>(actT_ / 0.18) % 2) ? Claw::High : Claw::Up;
        if (side > 0) {
            pose_.right = c;
        } else {
            pose_.left = c;
        }
        if (actFlag_ == 0) {
            actFlag_ = 1;
            if (Rnd() < 0.5) {
                Spawn('h', kCrabX + (side > 0 ? 13 : -2), kCrabY - 6, 0.0, -9.0, 1.2, kHeart);
            }
        }
        break;
    }

    case Act::Look:
        pose_.lookX = std::abs(dx) > 12.0 * s ? Sign(dx) : 0;
        pose_.lookY = dy < -30.0 * s ? -1 : (dy > 30.0 * s ? 1 : 0);
        if (dist < 25.0 * s) {
            pose_.eyes = Eyes::Happy;
        }
        if (breathe) {
            pose_.body = Body::Crouch;
        }
        break;

    case Act::Dance: {
        const int beat = static_cast<int>(actT_ / 0.28);
        const bool even = beat % 2 == 0;
        pose_.body = even ? Body::Crouch : Body::Normal;
        shake_ = even ? -1 : 1;
        pose_.left = even ? Claw::High : Claw::Mid;
        pose_.right = even ? Claw::Mid : Claw::High;
        pose_.legs = even ? Legs::LiftLeft : Legs::LiftRight;
        pose_.eyes = (beat / 2) % 2 ? Eyes::Happy : Eyes::Open;
        timerA_ -= dt;
        if (timerA_ <= 0.0) {
            timerA_ = 0.55;
            Spawn('n', kCrabX + RndI(-3, 14), kCrabY - 3, Rnd(-6.0, 6.0), -12.0, 1.2, kNote);
        }
        break;
    }

    case Act::Sleep: {
        SYSTEMTIME now{};
        GetLocalTime(&now);
        if (now.wHour >= 21 || now.wHour < 6) {
            pose_.hat = Hat::Nightcap;
        }
        pose_.eyes = Eyes::Closed;
        pose_.left = Claw::Down;
        pose_.right = Claw::Down;
        pose_.body = std::fmod(actT_, 2.0) < 1.0 ? Body::Crouch : Body::Normal;
        timerA_ -= dt;
        if (timerA_ <= 0.0) {
            timerA_ = 1.1;
            Spawn('Z', kCrabX + 12, kCrabY - 2, 5.0, -7.0, 2.2, kWhite);
        }
        if (actT_ > 1.5 && dist < 22.0 * s) {
            BeginReact(2);
            return;
        }
        break;
    }

    case Act::Fish: StepFish(dt); break;
    case Act::Read: StepRead(dt); break;
    case Act::Juggle: StepJuggle(dt); break;
    case Act::Water: StepWater(dt); break;
    case Act::Fitness: StepFitness(dt); break;
    case Act::Skate:
        StepSkate(dt);
        done = actT_ >= actDur_;
        break;
    case Act::Umbrella: StepUmbrella(dt); break;
    case Act::Coffee: StepCoffee(dt); break;
    case Act::Yawn: StepYawn(dt); break;
    case Act::Chase:
        StepChase(dt);
        done = actT_ >= actDur_;
        break;
    case Act::Duo:
        StepDuo(dt);
        if (state_ != State::Active || act_ != Act::Duo) {
            return;
        }
        done = actT_ >= actDur_;
        break;

    case Act::Think:
        if (actT_ < 1.8) {
            bubble_ = std::min(3, 1 + static_cast<int>(actT_ / 0.5));
            pose_.lookX = 1;
            pose_.lookY = -1;
            pose_.right = Claw::Up;
        } else {
            bubble_ = -1;
            if (actFlag_ == 0) {
                actFlag_ = 1;
                Spawn('!', kCrabX + 6, kCrabY - 8, 0.0, -10.0, 0.9, kBang);
                hopV_ = 35.0;
            }
            pose_.eyes = Eyes::Happy;
        }
        break;

    case Act::Sneeze:
        if (actT_ < 0.9) {
            pose_.lookY = -1;
            pose_.eyes = actT_ > 0.5 ? Eyes::Closed : Eyes::Open;
            pose_.body = std::fmod(actT_, 0.3) < 0.15 ? Body::Normal : Body::Crouch;
        } else if (actT_ < 1.4) {
            if (actFlag_ == 0) {
                actFlag_ = 1;
                for (int i = 0; i < 3; ++i) {
                    Spawn('*', kCrabX + 6 + RndI(-6, 6), kCrabY + 1, Rnd(-20.0, 20.0), Rnd(-15.0, -5.0), 0.7, kWhite);
                }
            }
            pose_.eyes = Eyes::Closed;
            pose_.body = Body::Squash;
            shake_ = (static_cast<int>(actT_ / 0.05) % 2) ? 1 : -1;
        }
        break;

    case Act::Build: StepBuild(dt); break;
    case Act::Paint: StepPaint(dt); break;
    case Act::Magic: StepMagic(dt); break;
    case Act::Wizard: StepWizard(dt); break;
    case Act::GreyWizard: StepGreyWizard(dt); break;
    case Act::Rocket: StepRocket(dt); break;
    case Act::Dust: StepDust(dt); break;
    case Act::Sweep: StepSweep(dt); break;
    case Act::Yoga: StepYoga(dt); break;
    case Act::Cook: StepCook(dt); break;
    case Act::Portal: StepPortal(dt); break;
    case Act::Climb: StepClimb(dt); break;
    case Act::Duck: StepDuck(dt); break;
    case Act::Stack: StepStack(dt); break;
    case Act::Spill: StepSpill(dt); break;
    case Act::Merge: StepMerge(dt); break;
    case Act::IceSkate: StepIceSkate(dt); break;
    case Act::Snowman: StepSnowman(dt); break;

    case Act::Stare: {
        pose_.lookX = std::abs(dx) > 8.0 * s ? Sign(dx) : 0;
        pose_.lookY = dy < -12.0 * s ? -1 : (dy > 12.0 * s ? 1 : 0);
        if (std::abs(dx) > 40.0 * s) {
            shake_ = Sign(dx);
        }
        farT_ = dist > 90.0 * s ? farT_ + dt : 0.0;
        if (farT_ > 1.0) {
            done = true;
        }
        if (dist < 110.0 * s && dist > 6.0 * s) {
            const double angle = std::atan2(dy, dx);
            double d = angle - lastAngle_;
            while (d > kPi) {
                d -= 2.0 * kPi;
            }
            while (d < -kPi) {
                d += 2.0 * kPi;
            }
            lastAngle_ = angle;
            if (std::abs(d) > 0.02) {
                if (spinAcc_ != 0.0 && Sign(d) != Sign(spinAcc_)) {
                    spinAcc_ = 0.0;
                }
                spinAcc_ += d;
                spinIdle_ = 0.0;
                actDur_ = std::max(actDur_, actT_ + 1.0);
                done = false;
            } else {
                spinIdle_ += dt;
            }
            if (spinIdle_ > 1.5) {
                spinAcc_ = 0.0;
            }
            if (std::abs(spinAcc_) >= 4.0 * kPi) {
                BeginAct(Act::Dizzy);
                return;
            }
        } else {
            spinAcc_ = 0.0;
        }
        break;
    }

    case Act::Dizzy:
        stars_ = actT_ < 2.6;
        if (actT_ < 2.6) {
            pose_.eyes = Eyes::Dizzy;
            pose_.frame = static_cast<int>(actT_ / 0.07);
            shake_ = static_cast<int>(std::lround(std::sin(actT_ * 5.0)));
            pose_.legs = (static_cast<int>(actT_ / 0.25) % 2) ? Legs::LiftLeft : Legs::LiftRight;
            pose_.body = (static_cast<int>(actT_ / 0.5) % 2) ? Body::Crouch : Body::Normal;
        } else {
            pose_.eyes = Eyes::Closed;
            shake_ = (static_cast<int>(actT_ / 0.05) % 2) ? 1 : -1;
        }
        break;

    case Act::React:
        if (reactKind_ == 1) {
            shake_ = (static_cast<int>(actT_ / 0.08) % 2) ? 1 : -1;
            pose_.legs = shake_ > 0 ? Legs::LiftLeft : Legs::LiftRight;
            pose_.eyes = Eyes::Happy;
        } else if (reactKind_ == 0) {
            pose_.eyes = Eyes::Happy;
            pose_.left = Claw::High;
            pose_.right = Claw::High;
        } else {
            pose_.eyes = actT_ < 0.6 ? Eyes::Surprised : Eyes::Open;
        }
        break;
    }

    if (done) {
        bubble_ = -1;
        NextActivity();
    }
}

void Mate::StepBuild(double dt)
{
    const double t = actT_;
    pose_.hat = Hat::HardHat;
    if (t < 0.6) {
        pose_.hatDrop = static_cast<int>(std::lround((1.0 - t / 0.6) * 12.0));
        pose_.lookY = -1;
        return;
    }
    if (t < 0.75) {
        pose_.body = Body::Crouch;
    }
    if (phase_ == 0) {
        phase_ = 1;
        Puff(kCrabX + 8, kCrabY - 2, 5, kWhite);
    }
    if (t < 6.0) {
        ladderH_ = 12;
    }
    if (t < 0.9) {
        return;
    }
    if (t < 3.3) {
        const int step = std::min(6, static_cast<int>((t - 0.9) / 0.4) + 1);
        lift_ = 2 * step;
        pose_.legs = step % 2 ? Legs::LiftLeft : Legs::LiftRight;
        pose_.left = step % 2 ? Claw::High : Claw::Up;
        pose_.right = step % 2 ? Claw::Up : Claw::High;
        pose_.lookY = -1;
    } else if (t < 6.0) {
        lift_ = 12;
        pose_.tool = Tool::Hammer;
        pose_.toolSide = 1;
        const int k = static_cast<int>((t - 3.3) / 0.3);
        const bool up = k % 2 == 0;
        pose_.right = up ? Claw::High : Claw::Up;
        pose_.lookX = 1;
        pose_.lookY = -1;
        if (!up && counter_ != k) {
            counter_ = k;
            const double hx = kCrabX + 17;
            const double hy = kCrabY - 12 - 3;
            Spawn('*', hx, hy - 2, Rnd(-12.0, 12.0), Rnd(-14.0, -5.0), 0.4, kBang);
            if (Rnd() < 0.5) {
                Spawn('s', hx + 1, hy - 3, Rnd(-6.0, 10.0), Rnd(-12.0, -6.0), 0.5, kWhite);
            }
        }
    } else {
        if (phase_ < 2) {
            phase_ = 2;
            Puff(kCrabX + 8, kCrabY + 3, 6, kWhite);
            liftPos_ = 12.0;
            liftV_ = 0.0;
        }
        if (t < 6.35) {
            lift_ = 12;
        } else if (phase_ == 2) {
            liftV_ -= 200.0 * dt;
            liftPos_ += liftV_ * dt;
            if (liftPos_ <= 0.0) {
                liftPos_ = 0.0;
                phase_ = 3;
                landT_ = t;
                Spawn('*', kCrabX - 2, kCrabY + 6, -10.0, -8.0, 0.5, kBang);
                Spawn('*', kCrabX + 16, kCrabY + 6, 10.0, -8.0, 0.5, kBang);
            }
            lift_ = static_cast<int>(std::lround(liftPos_));
        }
        if (phase_ < 3) {
            pose_.eyes = Eyes::Surprised;
            pose_.legs = Legs::Spread;
            pose_.left = Claw::High;
            pose_.right = Claw::High;
        } else {
            const double lt = t - landT_;
            pose_.body = lt < 0.25 ? Body::Squash : Body::Normal;
            pose_.eyes = Eyes::Dizzy;
            pose_.frame = static_cast<int>(lt / 0.07);
            stars_ = true;
        }
    }
}

void Mate::StepPaint(double dt)
{
    (void)dt;
    const double t = actT_;
    pose_.hat = Hat::Beret;
    if (t < 0.5) {
        pose_.hatDrop = static_cast<int>(std::lround((1.0 - t / 0.5) * 10.0));
    }
    const double puffX = easelSide_ > 0 ? kCrabX + 22 : kCrabX - 7;
    if (t >= 0.4 && t < 8.7) {
        easel_ = true;
        if (phase_ == 0) {
            phase_ = 1;
            Puff(puffX, kCrabY + 4, 5, kWhite);
        }
    }
    if (t < 0.5) {
        return;
    }
    pose_.tool = Tool::Brush;
    pose_.toolSide = easelSide_;
    pose_.brushColor = brushColor_;
    Claw& arm = easelSide_ > 0 ? pose_.right : pose_.left;
    if (t < 1.5) {
        pose_.lookX = -easelSide_;
        pose_.lookY = -1;
    } else if (t < 7.5) {
        const double c = std::fmod(t - 1.5, 1.2);
        if (c < 0.4) {
            pose_.lookX = -easelSide_;
            pose_.lookY = -1;
        } else {
            pose_.lookX = easelSide_;
            const int k = static_cast<int>((c - 0.4) / 0.15);
            const bool dab = k % 2 == 0;
            arm = dab ? Claw::Mid : Claw::Up;
            const int dabId = static_cast<int>((t - 1.5) / 1.2) * 10 + k + 1;
            if (dab && counter_ != dabId) {
                counter_ = dabId;
                for (int n = 0; n < 2; ++n) {
                    int hidden[35];
                    int count = 0;
                    for (int i = 0; i < 35; ++i) {
                        if (!revealed_[i]) {
                            hidden[count++] = i;
                        }
                    }
                    if (count == 0) {
                        break;
                    }
                    const int idx = hidden[RndI(0, count - 1)];
                    revealed_[idx] = true;
                    brushColor_ = painting_[idx];
                }
            }
        }
    } else {
        std::fill(std::begin(revealed_), std::end(revealed_), true);
        pose_.eyes = Eyes::Happy;
        if (phase_ == 1) {
            phase_ = 2;
            hopV_ = 35.0;
            Spawn('h', kCrabX + 5, kCrabY - 8, 0.0, -9.0, 1.2, kHeart);
        }
        if (t >= 8.7 && phase_ == 2) {
            phase_ = 3;
            Puff(puffX, kCrabY + 4, 6, kWhite);
        }
    }
}

void Mate::StepMagic(double dt)
{
    (void)dt;
    const double t = actT_;
    pose_.hat = Hat::TopHat;
    if (t < 0.5) {
        pose_.hatDrop = static_cast<int>(std::lround((1.0 - t / 0.5) * 12.0));
        return;
    }
    pose_.tool = Tool::Wand;
    pose_.toolSide = 1;
    const double tipX = kCrabX + 16;
    if (t < 5.0) {
        const double c = std::fmod(t - 0.5, 0.9);
        const int k = static_cast<int>((t - 0.5) / 0.9);
        const bool flick = c < 0.25;
        pose_.right = flick ? Claw::High : Claw::Up;
        const double tipY = kCrabY + (flick ? 0 : 2) - 5;
        if (counter_ != k + 1) {
            counter_ = k + 1;
            dir_ = Rnd() < 0.5 ? -1 : 1;
            const double vx = dir_ * Rnd(16.0, 24.0);
            const double vy = -Rnd(10.0, 16.0);
            Spawn('s', tipX - 1, kCrabY - 6, vx, vy, 1.1, kBang);
            for (int j = 1; j <= 3; ++j) {
                Spawn('p', tipX - vx * 0.05 * j, kCrabY - 5 - vy * 0.05 * j, vx, vy, 1.1, kBang, 0.0, 0.85 - 0.2 * j);
            }
        }
        pose_.eyes = flick ? Eyes::Happy : Eyes::Open;
        pose_.lookX = dir_;
        pose_.lookY = -1;
        if (Rnd() < 0.12) {
            Spawn('p', tipX, tipY, Rnd(-3.0, 3.0), 6.0, 0.6, kWhite, 0.0, 0.8);
        }
    } else {
        if (phase_ == 0) {
            phase_ = 1;
            for (int i = 0; i < 8; ++i) {
                const double a = 2.0 * kPi * i / 8.0;
                Spawn('s', tipX - 1, kCrabY - 6, std::cos(a) * 18.0, std::sin(a) * 14.0, 0.7, kBang);
            }
        }
        if (t > 5.3) {
            pose_.body = Body::Crouch;
            pose_.eyes = Eyes::Happy;
            pose_.right = Claw::Mid;
        } else {
            pose_.right = Claw::High;
        }
    }
}

void Mate::StepWizard(double dt)
{
    (void)dt;
    const double t = actT_;
    pose_.roundGlasses = true;
    pose_.scar = true;
    pose_.scarf = true;
    if (t < 3.8) {
        pose_.tool = Tool::Wand;
        pose_.woodWand = true;
        pose_.toolSide = 1;
        pose_.lookX = 1;
        if (t < 0.4) {
            return;
        }
        const double c = std::fmod(t - 0.4, 1.1);
        const int k = static_cast<int>((t - 0.4) / 1.1);
        const bool flick = c < 0.25;
        pose_.right = flick ? Claw::High : Claw::Mid;
        if (!flick && counter_ != k + 1) {
            counter_ = k + 1;
            const uint32_t col = k % 2 == 0 ? kSpellRed : kBang;
            const double tipX = kCrabX + 17;
            const double tipY = kCrabY - 1;
            Spawn('s', tipX, tipY - 1, 42.0, Rnd(-4.0, 4.0), 0.8, col);
            for (int j = 1; j <= 3; ++j) {
                Spawn('p', tipX - j, tipY, 42.0, 0.0, 0.8, col, 0.0, 0.9 - 0.25 * j);
            }
        }
        pose_.eyes = flick ? Eyes::Open : Eyes::Happy;
        return;
    }
    if (t < 6.2) {
        const double ride = (t - 3.8) / 2.4;
        pose_.broom = true;
        pose_.eyes = Eyes::Happy;
        pose_.legs = Legs::Spread;
        pose_.left = Claw::Mid;
        pose_.right = Claw::Mid;
        lift_ = static_cast<int>(std::lround(12.0 * std::sin(kPi * ride)));
        if (phase_ == 0) {
            phase_ = 1;
            Puff(kCrabX + 8, kCrabY + 8, 5, kWhite);
        }
        if (Rnd() < 0.25) {
            Spawn('p', kCrabX + 21, kCrabY + 8 - lift_, -6.0, Rnd(-2.0, 2.0), 0.6, kBang, 0.0, 0.8);
        }
        return;
    }
    pose_.eyes = Eyes::Happy;
    if (t > 6.4 && t < 6.8) {
        pose_.body = Body::Crouch;
    }
}

void Mate::StepGreyWizard(double dt)
{
    (void)dt;
    const double t = actT_;
    pose_.hat = Hat::Wizard;
    pose_.beard = true;
    pose_.tool = Tool::Staff;
    pose_.toolSide = 1;
    if (t < 0.6) {
        pose_.hatDrop = static_cast<int>(std::lround((1.0 - t / 0.6) * 12.0));
        return;
    }
    const double tipX = kCrabX + 16;
    if (t < 2.4) {
        pose_.right = Claw::High;
        pose_.lookX = 1;
        pose_.lookY = -1;
        pose_.glow = static_cast<int>(255.0 * (t - 0.6) / 1.8);
        if (Rnd() < 0.15) {
            Spawn('p', tipX + RndI(-3, 3), kCrabY - 8 + RndI(-3, 3), 0.0, -4.0, 0.5, kWhite, 0.0, 0.9);
        }
        return;
    }
    if (t < 2.8) {
        pose_.right = Claw::Mid;
        pose_.glow = 255;
        if (phase_ == 0) {
            phase_ = 1;
            for (int i = 0; i < 10; ++i) {
                const double a = 2.0 * kPi * i / 10.0;
                Spawn('s', tipX - 1, kCrabY - 5, std::cos(a) * 22.0, std::sin(a) * 15.0, 0.7, kWhite);
            }
            Spawn('*', kCrabX - 3, kFeetRow - 5, -10.0, -6.0, 0.5, kWhite);
            Spawn('*', kCrabX + 17, kFeetRow - 5, 10.0, -6.0, 0.5, kWhite);
        }
        shake_ = (static_cast<int>(t / 0.05) % 2) ? 1 : -1;
        return;
    }
    if (t < 6.0) {
        pose_.right = Claw::High;
        pose_.glow = 180;
        pose_.lookX = 1;
        pose_.lookY = -1;
        const int launch = static_cast<int>((t - 2.9) / 1.0);
        if (t >= 2.9 && launch < 3 && counter_ != launch + 1) {
            counter_ = launch + 1;
            Spawn('c', tipX, kCrabY - 10, 0.0, -32.0, 0.55, kBang);
        }
        const int burst = static_cast<int>((t - 3.45) / 1.0);
        if (t >= 3.45 && burst < 3 && actFlag_ != burst + 1) {
            actFlag_ = burst + 1;
            const uint32_t col = kFireworks[burst % 4];
            const uint32_t col2 = kFireworks[(burst + 2) % 4];
            for (int i = 0; i < 10; ++i) {
                const double a = 2.0 * kPi * i / 10.0;
                Spawn('s', tipX - 1, kCrabY - 28, std::cos(a) * 16.0, std::sin(a) * 12.0, 0.9, i % 2 ? col : col2, 15.0);
            }
        }
        if (t >= 3.45) {
            pose_.eyes = Eyes::Happy;
        }
        return;
    }
    pose_.eyes = Eyes::Happy;
    pose_.right = Claw::Mid;
    if (t > 6.2 && t < 6.6) {
        pose_.body = Body::Crouch;
    }
}

void Mate::StepRocket(double dt)
{
    const double t = actT_;
    const double s = scale_;
    const int side = propSide_;
    const double rocketX = side > 0 ? kCrabX + 26 : kCrabX - 10;
    pose_.lookX = side;
    if (t < 4.5) {
        if (phase_ == 0) {
            phase_ = 1;
            Puff(rocketX, kFeetRow - 4, 6, kWhite);
        }
        if (t < 0.5) {
            return;
        }
        const int level = std::min(4, 1 + static_cast<int>((t - 0.5) / 1.0));
        rocketLevel_ = level;
        if (actFlag_ != level) {
            actFlag_ = level;
            Puff(rocketX, kFeetRow - 4 * level - 2, 3, kWhite);
        }
        pose_.tool = Tool::Hammer;
        pose_.toolSide = side;
        Claw& arm = side > 0 ? pose_.right : pose_.left;
        const int k = static_cast<int>((t - 0.5) / 0.25);
        const bool up = k % 2 == 0;
        arm = up ? Claw::High : Claw::Up;
        if (!up && counter_ != k) {
            counter_ = k;
            Spawn('*', side > 0 ? kCrabX + 17 : kCrabX - 4, kCrabY - 6, side * Rnd(2.0, 10.0), Rnd(-12.0, -5.0), 0.4, kBang);
        }
        return;
    }
    if (t < 5.0) {
        rocketLevel_ = 4;
        pose_.eyes = Eyes::Happy;
        if (phase_ == 1) {
            phase_ = 2;
            hopV_ = 45.0;
            targetRel_ = relX_;
        }
        rocketShift_ = static_cast<int>(std::lround(18.0 * Smooth((t - 4.5) / 0.5)));
        relX_ = targetRel_ + side * rocketShift_ * s;
        return;
    }
    rocketRide_ = true;
    pose_.lookX = 0;
    pose_.eyes = Eyes::None;
    pose_.left = Claw::High;
    pose_.right = Claw::High;
    if (phase_ < 3) {
        if (phase_ < 2) {
            targetRel_ = relX_;
        }
        phase_ = 3;
        relX_ = targetRel_ + side * 18.0 * s;
        Puff(kCrabX + 8, kFeetRow - 1, 4, kWhite);
    }
    if (t < 6.5) {
        const int n = 3 - static_cast<int>((t - 5.0) / 0.5);
        if (counter_ != 100 + n) {
            counter_ = 100 + n;
            Spawn(static_cast<char>('0' + n), kCrabX + 6, kCrabY - 18, 0.0, -4.0, 0.5, kWhite);
        }
        pose_.lookY = -1;
        return;
    }
    rocketFlame_ = 1 + static_cast<int>(t / 0.06) % 2;
    const bool flying = t >= 7.0;
    timerA_ -= dt;
    if (timerA_ <= 0.0) {
        timerA_ = 0.05;
        Spawn(Rnd() < 0.5 ? 'p' : 't', kCrabX + 7 + RndI(-3, 3), kFeetRow + 3, Rnd(-14.0, 14.0),
              flying ? Rnd(30.0, 50.0) : Rnd(-6.0, -2.0), 0.7, kSmoke, 0.0, 0.8);
    }
    if (!flying) {
        shake_ = (static_cast<int>(t / 0.04) % 2) ? 1 : -1;
        return;
    }
    const double ft = t - 7.0;
    pose_.lookY = -1;
    flyY_ = 0.5 * 500.0 * ft * ft * s;
    const double windowBottom = edge_ - flyY_ + (kCanvasH - kFeetRow) * s;
    if (windowBottom < GetSystemMetrics(SM_YVIRTUALSCREEN)) {
        flyY_ = 0.0;
        Hide();
    }
}

void Mate::StepDust(double dt)
{
    const double t = actT_;
    if (phase_ == 0) {
        phase_ = 1;
        Puff(kCrabX + 17, kCrabY - 3, 3, kWhite);
    }
    if (t < 0.4) {
        return;
    }
    pose_.tool = Tool::Duster;
    if (t < 4.5) {
        const int side = static_cast<int>((t - 0.4) / 1.4) % 2 == 0 ? 1 : -1;
        pose_.toolSide = side;
        Claw& arm = side > 0 ? pose_.right : pose_.left;
        arm = static_cast<int>(t / 0.12) % 2 ? Claw::High : Claw::Up;
        pose_.lookX = side;
        pose_.eyes = Eyes::Happy;
        timerA_ -= dt;
        if (timerA_ <= 0.0) {
            timerA_ = 0.1;
            const double x = side > 0 ? kCrabX + 18 + RndI(0, 3) : kCrabX - 3 - RndI(0, 3);
            Spawn(Rnd() < 0.5 ? 'p' : 't', x, kCrabY - 5 + RndI(-2, 2), side * Rnd(4.0, 12.0), Rnd(-6.0, 4.0), 1.2,
                  kDust, 0.0, 0.8);
        }
        return;
    }
    pose_.toolSide = 1;
    if (t < 5.2) {
        pose_.eyes = Eyes::Closed;
        pose_.lookY = -1;
        pose_.body = std::fmod(t, 0.3) < 0.15 ? Body::Normal : Body::Crouch;
        return;
    }
    if (t < 5.7) {
        if (phase_ == 1) {
            phase_ = 2;
            for (int i = 0; i < 3; ++i) {
                Spawn('*', kCrabX + 6 + RndI(-6, 6), kCrabY + 1, Rnd(-20.0, 20.0), Rnd(-15.0, -5.0), 0.7, kWhite);
            }
            for (int i = 0; i < 8; ++i) {
                const double a = 2.0 * kPi * i / 8.0;
                Spawn('t', kCrabX + 17, kCrabY - 6, std::cos(a) * 14.0, std::sin(a) * 10.0, 1.0, kDust, 0.0, 0.8);
            }
        }
        pose_.eyes = Eyes::Closed;
        pose_.body = Body::Squash;
        shake_ = (static_cast<int>(t / 0.05) % 2) ? 1 : -1;
        return;
    }
    pose_.eyes = Eyes::Happy;
}

void Mate::StepSweep(double dt)
{
    const double t = actT_;
    const double s = scale_;
    if (phase_ == 0) {
        phase_ = 1;
        Puff(kCrabX + (dir_ > 0 ? 19 : -4), kFeetRow - 3, 4, kWhite);
    }
    if (t < 0.4) {
        return;
    }
    pose_.tool = Tool::Broom;
    pose_.toolSide = dir_;
    if (t < 5.0) {
        relX_ += 10.0 * s * dt * dir_;
        const int ph = static_cast<int>(t / 0.15) % 4;
        pose_.legs = ph == 1 ? Legs::LiftLeft : (ph == 3 ? Legs::LiftRight : Legs::Stand);
        pose_.toolLift = static_cast<int>(t / 0.18) % 2 ? 1 : -1;
        pose_.lookX = dir_;
        pose_.lookY = 1;
        dustPile_ = std::min(3, 1 + static_cast<int>((t - 0.4) / 1.3));
        timerA_ -= dt;
        if (timerA_ <= 0.0) {
            timerA_ = 0.15;
            Spawn('p', kCrabX + (dir_ > 0 ? 23 : -8), kFeetRow - 2, dir_ * Rnd(3.0, 8.0), Rnd(-6.0, -2.0), 0.6, kDust,
                  0.0, 0.8);
        }
        return;
    }
    if (t < 5.6) {
        pose_.toolLift = 2;
        pose_.lookX = dir_;
        pose_.lookY = 1;
        if (phase_ == 1) {
            phase_ = 2;
            for (int i = 0; i < 8; ++i) {
                Spawn(i % 2 ? 'p' : 't', kCrabX + (dir_ > 0 ? 25 : -10) + RndI(-2, 2), kFeetRow - 2,
                      dir_ * Rnd(4.0, 12.0), Rnd(2.0, 10.0), 0.9, kDust, 80.0, 0.9);
            }
        }
        return;
    }
    pose_.eyes = Eyes::Happy;
    if (t > 6.0 && t < 6.8) {
        Claw& other = dir_ > 0 ? pose_.left : pose_.right;
        other = Claw::High;
        if (phase_ == 2) {
            phase_ = 3;
            Spawn('d', kCrabX + (dir_ > 0 ? -1 : 14), kCrabY - 3, -dir_ * 3.0, 6.0, 0.6, kDrop);
        }
    }
}

void Mate::StepYoga(double dt)
{
    (void)dt;
    const double t = actT_;
    const double end = actDur_;
    const bool breatheIn = std::fmod(t, 2.4) < 1.2;
    if (t < 0.6) {
        yogaMat_ = std::max(1, static_cast<int>(kMatWidth * t / 0.6));
        pose_.lookY = 1;
        pose_.lookX = 1;
        return;
    }
    if (t > end - 0.6) {
        yogaMat_ = std::max(1, static_cast<int>(kMatWidth * (end - t) / 0.6));
        pose_.eyes = Eyes::Happy;
        pose_.lookY = 1;
        return;
    }
    yogaMat_ = kMatWidth;
    lift_ = 2;
    pose_.hat = Hat::Headband;
    if (phase_ == 0) {
        phase_ = 1;
        hopV_ = 25.0;
    }
    if (t < 1.0) {
        pose_.eyes = Eyes::Happy;
        return;
    }
    if (t < 3.0) {
        pose_.left = Claw::High;
        pose_.right = Claw::High;
        pose_.eyes = Eyes::Closed;
        pose_.body = breatheIn ? Body::Normal : Body::Crouch;
        return;
    }
    if (t < 5.0) {
        pose_.legs = Legs::LiftLeft;
        pose_.left = Claw::High;
        pose_.right = Claw::High;
        pose_.eyes = Eyes::Closed;
        if (t > 3.8 && t < 4.4) {
            pose_.eyes = Eyes::Surprised;
            shake_ = (static_cast<int>(t / 0.09) % 2) ? 1 : -1;
            if (counter_ != 1) {
                counter_ = 1;
                Spawn('!', kCrabX + 6, kCrabY - 9, 0.0, -8.0, 0.6, kBang);
            }
        }
        return;
    }
    if (t < 7.0) {
        pose_.legs = Legs::Spread;
        pose_.body = Body::Crouch;
        pose_.left = Claw::Mid;
        pose_.right = Claw::Mid;
        pose_.lookX = 1;
        return;
    }
    if (t < 9.6) {
        const double lt = t - 7.0;
        pose_.legs = Legs::Spread;
        pose_.body = Body::Crouch;
        pose_.left = Claw::Mid;
        pose_.right = Claw::Mid;
        pose_.eyes = Eyes::Closed;
        const double rise = std::min(1.0, lt / 0.8) * (lt > 1.8 ? std::max(0.0, (2.6 - lt) / 0.8) : 1.0);
        lift_ = 2 + static_cast<int>(std::lround(5.0 * rise + 0.6 * std::sin(lt * 3.0) * rise));
        if (rise > 0.5 && Rnd() < 0.12) {
            Spawn('s', kCrabX + RndI(-2, 15), kCrabY + RndI(-4, 6) - lift_, 0.0, -5.0, 0.8, kWhite, 0.0, 0.8);
        }
        return;
    }
    pose_.left = Claw::Up;
    pose_.right = Claw::Up;
    pose_.eyes = Eyes::Happy;
    if (counter_ != 2) {
        counter_ = 2;
        Spawn('h', kCrabX + 5, kCrabY - 9, 0.0, -9.0, 1.0, kHeart);
    }
}

void Mate::StepCook(double dt)
{
    const double t = actT_;
    pose_.hat = Hat::Toque;
    if (t < 0.5) {
        pose_.hatDrop = static_cast<int>(std::lround((1.0 - t / 0.5) * 12.0));
        return;
    }
    pose_.tool = Tool::Pan;
    pose_.toolSide = 1;
    pose_.right = Claw::Mid;
    pose_.lookX = 1;
    if (t < 6.0) {
        const double c = std::fmod(t - 0.5, 1.3);
        const int k = static_cast<int>((t - 0.5) / 1.3);
        if (c < 0.15) {
            pose_.toolLift = 2;
        }
        if (counter_ != k + 1) {
            counter_ = k + 1;
            const int n = RndI(2, 3);
            for (int i = 0; i < n; ++i) {
                const int kind = RndI(0, 2);
                const char ch = kind == 0 ? 'c' : (kind == 1 ? 'p' : 't');
                const uint32_t col = kind == 0 ? kCarrot : (kind == 1 ? kPea : kTomato);
                const double vy = -Rnd(26.0, 34.0);
                Spawn(ch, kCrabX + 20 + RndI(0, 3), kCrabY + 3, Rnd(-3.0, 3.0), vy, 2.0 * -vy / 70.0, col, 70.0);
            }
        }
        pose_.lookY = (c > 0.15 && c < 0.9) ? -1 : 0;
        if (c >= 0.9 && c < 1.1) {
            pose_.eyes = Eyes::Happy;
        }
        timerA_ -= dt;
        if (timerA_ <= 0.0) {
            timerA_ = 0.6;
            Spawn('~', kCrabX + 21 + RndI(-1, 1), kCrabY + 1, Rnd(-2.0, 2.0), -8.0, 1.0, kSteam, 0.0, 0.6);
        }
    } else {
        pose_.eyes = Eyes::Happy;
        pose_.lookX = 0;
        if (t > 6.2 && t < 6.5) {
            pose_.body = Body::Crouch;
        }
        if (phase_ == 0) {
            phase_ = 1;
            Spawn('h', kCrabX + 6, kCrabY - 9, 0.0, -9.0, 1.2, kHeart);
        }
    }
}

void Mate::StepFish(double dt)
{
    (void)dt;
    const double t = actT_;
    const double bite = timerB_;
    const int water = kFeetRow + 7;
    pose_.tool = Tool::Rod;
    pose_.toolSide = 1;
    pose_.right = Claw::Up;
    rodX_ = 20;
    rodY_ = -2;
    if (t < 0.3) {
        pose_.right = Claw::High;
        rodY_ = -4;
        return;
    }
    if (t < 0.9) {
        bobberY_ = static_cast<int>(std::lround(Lerp(kCrabY - 2, water, Smooth((t - 0.3) / 0.6))));
        pose_.lookX = 1;
        pose_.lookY = 1;
        return;
    }
    if (t < bite) {
        bobberY_ = water + (static_cast<int>(t / 0.6) % 2);
        pose_.lookX = 1;
        pose_.lookY = 1;
        if (std::fmod(t, 2.2) < 0.2) {
            pose_.body = Body::Crouch;
        }
        return;
    }
    if (t < bite + 0.5) {
        bobberY_ = water + 2;
        pose_.eyes = Eyes::Surprised;
        pose_.lookX = 1;
        pose_.lookY = 1;
        shake_ = (static_cast<int>(t / 0.06) % 2) ? 1 : 0;
        if (phase_ == 0) {
            phase_ = 1;
            Spawn('!', kCrabX + 10, kCrabY - 8, 0.0, -8.0, 0.7, kBang);
        }
        return;
    }
    if (t < bite + 0.8) {
        pose_.right = Claw::High;
        rodY_ = -4;
        shake_ = -1;
        bobberY_ = static_cast<int>(std::lround(Lerp(water, kCrabY, (t - bite - 0.5) / 0.3)));
        if (phase_ == 1) {
            phase_ = 2;
            Spawn(catchKind_ == 0 ? 'f' : 'b', kCrabX + (catchKind_ == 0 ? 16 : 18), kFeetRow, -14.0, -34.0, 1.3,
                  catchKind_ == 0 ? kFishColor : kBootColor, 50.0);
        }
        return;
    }
    const double ct = t - bite - 0.8;
    pose_.lookX = ct < 1.2 ? -1 : 0;
    pose_.lookY = ct < 0.6 ? -1 : 0;
    if (ct > 1.2) {
        if (catchKind_ == 0) {
            pose_.eyes = Eyes::Happy;
            if (phase_ == 2) {
                phase_ = 3;
                hopV_ = 30.0;
                Spawn('h', kCrabX + 5, kCrabY - 8, 0.0, -9.0, 1.2, kHeart);
            }
        } else {
            pose_.eyes = ct < 1.7 ? Eyes::Surprised : Eyes::Closed;
            if (phase_ == 2) {
                phase_ = 3;
                Spawn('?', kCrabX + 6, kCrabY - 8, 0.0, -6.0, 1.2, kWhite);
            }
        }
    }
}

void Mate::StepRead(double dt)
{
    (void)dt;
    const double t = actT_;
    pose_.glasses = true;
    pose_.left = Claw::Mid;
    pose_.right = Claw::Mid;
    if (t < 7.0) {
        const double c = std::fmod(t, 2.0);
        pose_.book = c < 0.4 ? std::min(3, static_cast<int>(c / 0.13) + 1) : 0;
        pose_.lookY = 1;
        pose_.lookX = static_cast<int>(t / 0.5) % 3 - 1;
    } else {
        pose_.book = 0;
        pose_.eyes = Eyes::Happy;
    }
}

void Mate::StepJuggle(double dt)
{
    (void)dt;
    const double t = actT_;
    pose_.lookY = -1;
    if (catchKind_ == 1 && t >= 4.4 && juggleDrop_ < 0) {
        juggleDrop_ = 0;
        Spawn('t', kCrabX + 7, kCrabY - 14, 0.0, 0.0, 0.45, kBalls[0], 120.0);
    }
    const bool bonked = juggleDrop_ == 0 && t >= 4.85;
    if (bonked) {
        pose_.eyes = Eyes::Dizzy;
        pose_.frame = static_cast<int>(t / 0.07);
        stars_ = true;
        if (phase_ == 0) {
            phase_ = 1;
            Spawn('*', kCrabX + 6, kCrabY - 4, 0.0, -10.0, 0.5, kBang);
            Spawn('t', kCrabX - 1, kCrabY - 8, -8.0, -6.0, 0.8, kBalls[1], 60.0);
            Spawn('t', kCrabX + 15, kCrabY - 8, 8.0, -6.0, 0.8, kBalls[2], 60.0);
        }
    } else if (t < 5.0) {
        juggle_ = true;
        const bool a = static_cast<int>(t / 0.18) % 2 == 0;
        pose_.left = a ? Claw::Up : Claw::Mid;
        pose_.right = a ? Claw::Mid : Claw::Up;
        pose_.lookX = static_cast<int>(std::lround(std::cos(2.0 * kPi * std::fmod(t * 0.9, 1.0))));
    } else {
        pose_.eyes = Eyes::Happy;
        pose_.lookY = 0;
        pose_.body = t < 5.6 ? Body::Crouch : Body::Normal;
        if (t < 5.4) {
            pose_.left = Claw::High;
            pose_.right = Claw::High;
        }
    }
}

void Mate::StepWater(double dt)
{
    const double t = actT_;
    const int side = propSide_;
    const double plantX = side > 0 ? kCrabX + 22 : kCrabX - 7;
    if (t < 6.5) {
        plantLevel_ = static_cast<int>(settings_.plantLevel);
    }
    if (phase_ == 0) {
        phase_ = 1;
        Puff(plantX, kFeetRow - 3, 5, kWhite);
    }
    if (t < 0.4) {
        return;
    }
    pose_.tool = Tool::Can;
    pose_.toolSide = side;
    Claw& arm = side > 0 ? pose_.right : pose_.left;
    arm = Claw::Up;
    pose_.lookX = side;
    pose_.lookY = 1;
    if (t >= 1.0 && t < 4.0) {
        timerA_ -= dt;
        if (timerA_ <= 0.0) {
            timerA_ = 0.08;
            Spawn('c', plantX + RndI(-1, 0), kCrabY + 1, Rnd(-1.0, 1.0), 10.0, 0.25, kRain, 60.0);
        }
    }
    if (t >= 4.0) {
        arm = Claw::Mid;
        pose_.eyes = Eyes::Happy;
        pose_.lookY = 0;
        if (phase_ == 1) {
            phase_ = 2;
            if (settings_.plantLevel < 5) {
                ++settings_.plantLevel;
                settings_.Save();
                const int top = kFeetRow - 5 - static_cast<int>(settings_.plantLevel) * 2;
                Spawn('s', plantX - 1, top - 3, 0.0, -8.0, 0.8, kBang);
            } else {
                settings_.plantLevel = 0;
                settings_.Save();
                actFlag_ = 1;
                const double fy = kFeetRow - 15;
                for (int i = 0; i < 14; ++i) {
                    const double a = 2.0 * kPi * i / 14.0;
                    Spawn('p', plantX, fy, std::cos(a) * Rnd(18.0, 30.0), std::sin(a) * Rnd(14.0, 24.0) - 8.0, 1.1,
                          i % 3 == 0 ? kNote : kPetal, 45.0);
                }
                for (int i = 0; i < 3; ++i) {
                    Spawn('*', plantX - 1 + RndI(-3, 3), fy - 1 + RndI(-3, 2), Rnd(-8.0, 8.0), Rnd(-10.0, -4.0), 0.5, kBang);
                }
                for (int i = 0; i < 4; ++i) {
                    Spawn('t', plantX + RndI(-3, 2), fy + RndI(-2, 4), Rnd(-4.0, 4.0), Rnd(-7.0, -3.0), 1.4, kSmoke, 0.0, 0.8);
                }
            }
        }
        if (actFlag_ == 1) {
            const double et = t - 4.0;
            if (et < 0.8) {
                pose_.eyes = Eyes::Surprised;
                pose_.body = et < 0.2 ? Body::Squash : Body::Normal;
                pose_.left = Claw::High;
                pose_.right = Claw::High;
                shake_ = (static_cast<int>(et / 0.05) % 2) ? 1 : -1;
            } else {
                pose_.eyes = Eyes::Dizzy;
                pose_.frame = static_cast<int>(et / 0.07);
                stars_ = true;
            }
        }
    }
    if (t >= 6.5 && phase_ == 2) {
        phase_ = 3;
        Puff(plantX, kFeetRow - 3, 6, kWhite);
    }
}

void Mate::StepFitness(double dt)
{
    (void)dt;
    const double t = actT_;
    if (t < 4.0) {
        const int rep = static_cast<int>(t / 0.8);
        const bool down = std::fmod(t, 0.8) < 0.4;
        pose_.left = Claw::Down;
        pose_.right = Claw::Down;
        pose_.body = down ? Body::Squash : Body::Normal;
        pose_.eyes = down ? Eyes::Closed : Eyes::Open;
        if (counter_ != rep + 1) {
            counter_ = rep + 1;
            if (rep % 2 == 1) {
                Spawn('d', kCrabX + 14, kCrabY - 1, 3.0, 6.0, 0.6, kDrop);
            }
        }
    } else if (t < 7.4) {
        const bool up = std::fmod(t - 4.0, 1.0) > 0.5;
        pose_.left = up ? Claw::High : Claw::Mid;
        pose_.right = pose_.left;
        pose_.barbell = up ? -1 : 4;
        pose_.eyes = up ? Eyes::Closed : Eyes::Open;
        shake_ = (up && static_cast<int>(t / 0.05) % 2) ? 1 : 0;
        const int rep = static_cast<int>(t - 4.0) + 10;
        if (counter_ != rep) {
            counter_ = rep;
            Spawn('d', kCrabX + 15, kCrabY - 2, 3.0, 6.0, 0.6, kDrop);
        }
    } else {
        pose_.eyes = Eyes::Happy;
        pose_.left = Claw::High;
        pose_.right = Claw::High;
    }
}

void Mate::StepSkate(double dt)
{
    const double t = actT_;
    const double s = scale_;
    pose_.skate = true;
    lift_ = 2;
    if (phase_ == 0) {
        const double w = surfRect_.right - surfRect_.left;
        const double m = 10.0 * s;
        skatePos_ += 70.0 * s * dt * dir_;
        if (surface_ != Surface::Window) {
            skatePos_ = std::clamp(skatePos_, m, std::max(m, w - m));
        }
        relX_ = std::clamp(skatePos_, m, std::max(m, w - m));
        overX_ = skatePos_ - relX_;
        pose_.lookX = dir_;
        pose_.left = Claw::Up;
        pose_.right = Claw::Up;
        pose_.eyes = Eyes::Happy;
        if (std::abs(overX_) > 40.0 * s) {
            phase_ = 3;
            timerA_ = t;
            actDur_ = 1000.0;
            Spawn('k', kCrabX + 2, kFeetRow, dir_ * 45.0, 0.0, 1.5, kBoard, 150.0);
            return;
        }
        const bool reached = (dir_ > 0 && skatePos_ >= targetRel_) || (dir_ < 0 && skatePos_ <= targetRel_)
                             || (overX_ == 0.0 && (relX_ <= m || relX_ >= w - m));
        if (overX_ == 0.0 && (reached || t > 6.0)) {
            phase_ = 1;
            hopV_ = 50.0;
            timerA_ = t;
        }
    } else if (phase_ == 3) {
        pose_.skate = false;
        const double ct = t - timerA_;
        if (ct < 0.5) {
            pose_.lookX = dir_;
        } else if (ct < 1.1) {
            pose_.lookY = 1;
        } else if (ct < 1.7) {
            pose_.eyes = Eyes::Surprised;
            if (counter_ != 1) {
                counter_ = 1;
                Spawn('!', kCrabX + 6, kCrabY - 9, 0.0, -8.0, 0.8, kBang);
            }
            shake_ = (static_cast<int>(ct / 0.05) % 2) ? 1 : -1;
        } else if (ct < 2.1) {
            pose_.eyes = Eyes::Closed;
            pose_.left = Claw::Up;
            pose_.right = Claw::Up;
            if (counter_ != 2) {
                counter_ = 2;
                Spawn('d', kCrabX + 14, kCrabY - 2, 3.0, 6.0, 0.6, kDrop);
            }
        } else {
            StartFall(0.0, 0.0);
            panicFall_ = true;
            timerA_ = 0.0;
        }
    } else {
        pose_.left = Claw::High;
        pose_.right = Claw::High;
        pose_.eyes = Eyes::Happy;
        if (phase_ == 1 && t - timerA_ > 0.2 && hop_ <= 0.0) {
            phase_ = 2;
            Spawn('*', kCrabX - 1, kFeetRow - 3, -10.0, -6.0, 0.4, kWhite);
            Spawn('*', kCrabX + 15, kFeetRow - 3, 10.0, -6.0, 0.4, kWhite);
            actDur_ = t + 1.0;
        }
        if (phase_ == 2) {
            pose_.left = Claw::Mid;
            pose_.right = Claw::Mid;
        }
    }
}

void Mate::StepUmbrella(double dt)
{
    const double t = actT_;
    if (t < 4.4) {
        timerA_ -= dt;
        while (timerA_ <= 0.0) {
            timerA_ += 0.04;
            Spawn('c', RndI(2, kCanvasW - 3), RndI(0, 6), 0.0, 45.0, 1.0, kRain, 0.0, 0.8);
        }
    }
    if (t >= 0.9 && t < 5.2) {
        const int center = kCrabX + 12;
        for (size_t i = 0; i < particles_.size(); ++i) {
            const Particle p = particles_[i];
            const int dx = static_cast<int>(std::lround(p.x)) - center;
            if (p.ch != 'c' || p.color != kRain || p.life <= 0.0 || std::abs(dx) > 12) {
                continue;
            }
            const int roof = kCrabY - 7 + (std::abs(dx) > 8 ? 1 : 0) + (std::abs(dx) > 10 ? 1 : 0);
            if (p.y + 1.0 < roof || p.y > roof + 4) {
                continue;
            }
            particles_[i].life = 0.0;
            const double r = Rnd();
            if (r < 0.35) {
                const int side = dx < 0 ? -1 : 1;
                Spawn('c', center + side * 13, kCrabY - 4, side * 2.0, 40.0, 0.4, kRain, 0.0, 0.8);
            } else if (r < 0.7) {
                Spawn('p', p.x, roof - 1, Rnd(-10.0, 10.0), Rnd(-9.0, -4.0), 0.25, kRain, 60.0, 0.8);
            }
        }
    }
    if (t < 0.9) {
        pose_.eyes = Eyes::Closed;
        pose_.left = Claw::High;
        pose_.right = Claw::High;
        pose_.body = Body::Crouch;
    } else if (t < 5.2) {
        pose_.tool = Tool::Umbrella;
        pose_.toolSide = 1;
        pose_.right = Claw::Up;
        pose_.lookY = -1;
        pose_.lookX = static_cast<int>(t / 1.1) % 3 - 1;
    } else {
        double a = std::min(1.0, (t - 5.2) / 0.8);
        if (t > 8.2) {
            a = std::max(0.0, (9.0 - t) / 0.8);
        }
        rainbow_ = static_cast<int>(220.0 * a);
        pose_.eyes = Eyes::Happy;
        pose_.lookY = -1;
        if (phase_ == 0) {
            phase_ = 1;
            hopV_ = 35.0;
        }
        if (t < 6.0) {
            pose_.left = Claw::High;
            pose_.right = Claw::High;
        }
    }
}

void Mate::StepCoffee(double dt)
{
    const double t = actT_;
    pose_.tool = Tool::Mug;
    pose_.toolSide = 1;
    pose_.right = Claw::Mid;
    const double c = std::fmod(t, 2.0);
    if (t < 4.0 && c > 1.0 && c < 1.8) {
        pose_.right = Claw::Up;
        pose_.eyes = Eyes::Closed;
    }
    timerA_ -= dt;
    if (timerA_ <= 0.0) {
        timerA_ = 0.7;
        Spawn('~', kCrabX + 17, kCrabY - 1, Rnd(-2.0, 2.0), -7.0, 1.0, kSteam, 0.0, 0.6);
    }
    if (t >= 4.0) {
        if (phase_ == 0) {
            phase_ = 1;
            hopV_ = 35.0;
            Spawn('!', kCrabX + 6, kCrabY - 8, 0.0, -8.0, 0.8, kBang);
        }
        pose_.eyes = t < 4.6 ? Eyes::Surprised : Eyes::Happy;
        if (t < 4.6) {
            shake_ = (static_cast<int>(t / 0.05) % 2) ? 1 : -1;
        }
    }
}

void Mate::StepYawn(double dt)
{
    (void)dt;
    const double t = actT_;
    if (t < 0.6) {
        pose_.left = Claw::Up;
        pose_.right = Claw::Up;
        pose_.eyes = Eyes::Closed;
        pose_.mouth = t > 0.3;
    } else if (t < 2.0) {
        pose_.left = Claw::High;
        pose_.right = Claw::High;
        pose_.eyes = Eyes::Closed;
        pose_.mouth = true;
    } else if (t < 2.6) {
        pose_.eyes = Eyes::Closed;
        pose_.body = Body::Crouch;
    } else if (t < 3.0) {
        pose_.eyes = Eyes::Closed;
    }
}

void Mate::StepChase(double dt)
{
    const double s = scale_;
    POINT c{};
    GetCursorPos(&c);
    if (std::abs(c.x - footX_) > 250.0 * s || c.y > footY_ + 40.0 * s || c.y < footY_ - 200.0 * s) {
        actDur_ = actT_;
        return;
    }
    const double w = surfRect_.right - surfRect_.left;
    const double m = 10.0 * s;
    const double target = std::clamp(c.x - static_cast<double>(surfRect_.left), m, std::max(m, w - m));
    const double diff = target - relX_;
    const bool above = c.y < footY_ && c.y > footY_ - 80.0 * s;
    if (phase_ == 0) {
        pose_.lookY = -1;
        if (std::abs(diff) > 3.0 * s) {
            relX_ += Sign(diff) * std::min(std::abs(diff), 40.0 * s * dt);
            const int ph = static_cast<int>(actT_ / 0.07) % 4;
            pose_.legs = ph == 1 ? Legs::LiftLeft : (ph == 3 ? Legs::LiftRight : Legs::Stand);
            pose_.lookX = Sign(diff);
        } else {
            pose_.left = Claw::Up;
            pose_.right = Claw::Up;
        }
        if (std::abs(c.x - footX_) < 8.0 * s && above && actT_ > 0.5) {
            phase_ = 1;
            hopV_ = 55.0;
        }
    } else if (phase_ == 1) {
        pose_.left = Claw::High;
        pose_.right = Claw::High;
        pose_.eyes = Eyes::Happy;
        if (hop_ <= 0.0 && hopV_ == 0.0) {
            phase_ = 2;
            Spawn('h', kCrabX + 5, kCrabY - 8, 0.0, -9.0, 1.2, kHeart);
            actDur_ = actT_ + 0.8;
        }
    } else {
        pose_.eyes = Eyes::Happy;
    }
}

void Mate::TypeFast(double dt)
{
    pose_.keyboard = true;
    pose_.lookY = 1;
    timerA_ -= dt;
    if (timerA_ <= 0.0) {
        timerA_ = Rnd(0.06, 0.12);
        actFlag_ = RndI(0, 1);
        pressedKey_ = actFlag_ == 0 ? RndI(2, 7) : RndI(8, 13);
        if (Rnd() < 0.5) {
            const char ch = kCodeGlyphs[RndI(0, static_cast<int>(sizeof(kCodeGlyphs)) - 2)];
            Spawn(ch, kCrabX + pressedKey_ - 1, kCrabY - 6, Rnd(-4.0, 4.0), Rnd(-15.0, -9.0), Rnd(0.8, 1.3), kCode);
        }
    }
    const bool down = timerA_ > 0.03;
    pose_.left = (actFlag_ == 0 && down) ? Claw::Down : Claw::Mid;
    pose_.right = (actFlag_ == 1 && down) ? Claw::Down : Claw::Mid;
    pose_.pressedKey = down ? pressedKey_ : -1;
}

void Mate::StepDuck(double dt)
{
    const double t = actT_;
    const int side = propSide_;
    const int duckX = side > 0 ? kCrabX + 19 : kCrabX - 10;
    if (phase_ == 0) {
        phase_ = 1;
        Puff(duckX + 3, kFeetRow - 4, 4, kWhite);
    }
    if (t < 0.2) {
        return;
    }
    duckDir_ = -side;
    if (t > actDur_ - 0.4) {
        if (phase_ < 5) {
            phase_ = 5;
            Puff(duckX + 3, kFeetRow - 4, 4, kWhite);
        }
        duckDir_ = 0;
        pose_.eyes = Eyes::Happy;
        return;
    }
    if (t < 4.4) {
        pose_.lookX = side;
        bubble_ = 1 + static_cast<int>(t / 0.4) % 3;
        Claw& arm = side > 0 ? pose_.right : pose_.left;
        arm = static_cast<int>(t / 0.35) % 2 ? Claw::Up : Claw::Mid;
        pose_.mouth = static_cast<int>(t / 0.2) % 2 == 0;
        duckBob_ = std::fmod(t, 1.4) < 0.15 ? 1 : 0;
        return;
    }
    if (t < 5.0) {
        pose_.lookX = side;
        duckQuack_ = t < 4.75;
        if (phase_ == 1) {
            phase_ = 2;
            Spawn('~', side > 0 ? duckX - 3 : duckX + 7, kFeetRow - 7, -side * 5.0, -5.0, 0.7, kWhite);
        }
        if (t > 4.7) {
            pose_.eyes = Eyes::Surprised;
        }
        return;
    }
    if (t < 5.9) {
        bulb_ = true;
        pose_.left = Claw::High;
        pose_.right = Claw::High;
        pose_.eyes = Eyes::Happy;
        if (phase_ == 2) {
            phase_ = 3;
            hopV_ = 40.0;
        }
        return;
    }
    if (t < 7.8) {
        TypeFast(dt);
        duckBob_ = static_cast<int>(t / 0.3) % 2;
        return;
    }
    pose_.lookX = side;
    pose_.eyes = Eyes::Happy;
    if (phase_ == 3) {
        phase_ = 4;
        Spawn('h', duckX + 1, kFeetRow - 13, 0.0, -9.0, 1.0, kHeart);
    }
}

void Mate::StepStack(double dt)
{
    (void)dt;
    constexpr int kMaxPlates = 12;
    constexpr double kCycle = 0.45;
    const double t = actT_;
    const int side = propSide_;
    const int x0 = side > 0 ? kCrabX + 18 : kCrabX - 9;
    if (phase_ == 0) {
        phase_ = 1;
        Puff(x0 + 3, kFeetRow - 3, 3, kWhite);
    }
    if (t < 0.4) {
        pose_.lookX = side;
        return;
    }
    if (t < 0.4 + kMaxPlates * kCycle) {
        const int k = static_cast<int>((t - 0.4) / kCycle);
        const double f = std::fmod(t - 0.4, kCycle) / kCycle;
        plates_ = std::min(k, kMaxPlates);
        plateLean_ = plates_ >= 6 ? static_cast<int>(std::lround(std::sin(t * 6.0) * (plates_ - 5) * 0.5)) : 0;
        const double sx = kCrabX + 8 + side * 9 - 3;
        const double sy = kCrabY - 2;
        const double ex = x0 + plateLean_;
        const double ey = kFeetRow - 2 - 2 * plates_;
        if (f < 0.6) {
            const double q = f / 0.6;
            flyPlateX_ = static_cast<int>(std::lround(Lerp(sx, ex, q)));
            flyPlateY_ = static_cast<int>(std::lround(Lerp(sy, ey, q) - 6.0 * std::sin(kPi * q)));
        }
        Claw& arm = side > 0 ? pose_.right : pose_.left;
        arm = f < 0.3 ? Claw::High : Claw::Mid;
        pose_.lookX = side;
        pose_.lookY = plates_ >= 6 ? -1 : 0;
        pose_.eyes = plates_ >= 9 ? Eyes::Surprised : Eyes::Open;
        return;
    }
    const double crash = 0.4 + kMaxPlates * kCycle + 0.7;
    if (t < crash) {
        plates_ = kMaxPlates;
        plateLean_ = static_cast<int>(std::lround(std::sin(t * 14.0) * 3.0));
        pose_.left = Claw::High;
        pose_.right = Claw::High;
        pose_.eyes = Eyes::Surprised;
        pose_.lookX = side;
        pose_.lookY = -1;
        shake_ = (static_cast<int>(t / 0.06) % 2) ? 1 : -1;
        return;
    }
    if (phase_ == 1) {
        phase_ = 2;
        for (int i = 0; i < kMaxPlates; ++i) {
            Spawn('w', x0 + 1 + RndI(-1, 1), kFeetRow - 2 - 2 * i, side * Rnd(4.0, 26.0) + Rnd(-6.0, 6.0),
                  Rnd(-28.0, -6.0), Rnd(1.0, 1.6), kWhite, 120.0);
        }
        for (int i = 0; i < 5; ++i) {
            Spawn('*', x0 + RndI(0, 6), kFeetRow - 4 - RndI(0, 8), Rnd(-12.0, 12.0), Rnd(-14.0, -4.0), 0.6, kBang);
        }
        hopV_ = 30.0;
    }
    if (t < crash + 1.4) {
        stars_ = true;
        pose_.eyes = Eyes::Dizzy;
        pose_.frame = static_cast<int>(t / 0.07);
        pose_.body = t < crash + 0.3 ? Body::Squash : Body::Normal;
        return;
    }
    pose_.left = Claw::Up;
    pose_.right = Claw::Up;
    pose_.eyes = Eyes::Happy;
    if (phase_ == 2) {
        phase_ = 3;
        Spawn('d', kCrabX + (side > 0 ? -1 : 14), kCrabY - 3, -side * 3.0, 6.0, 0.6, kDrop);
    }
}

void Mate::StepSpill(double dt)
{
    constexpr uint32_t kCoffeeDrop = 0x6B3E1F;
    const double t = actT_;
    const int side = propSide_;
    const int mugX = side > 0 ? kCrabX + 17 : kCrabX - 7;
    if (t < 1.2) {
        pose_.tool = Tool::Mug;
        pose_.toolSide = side;
        Claw& arm = side > 0 ? pose_.right : pose_.left;
        arm = t > 0.3 && t < 0.9 ? Claw::Up : Claw::Mid;
        pose_.eyes = t > 0.3 && t < 0.9 ? Eyes::Closed : Eyes::Open;
        return;
    }
    if (t < 3.4) {
        mug_ = 1;
        TypeFast(dt);
        timerB_ -= dt;
        if (timerB_ <= 0.0) {
            timerB_ = 0.7;
            Spawn('~', mugX + 1, kFeetRow - 7, Rnd(-2.0, 2.0), -7.0, 1.0, kSteam, 0.0, 0.6);
        }
        return;
    }
    pose_.keyboard = true;
    if (t < 5.0) {
        mug_ = 2;
        spill_ = std::min(6, static_cast<int>((t - 3.4) / 0.08));
        if (phase_ == 0) {
            phase_ = 1;
            Spawn('!', kCrabX + 6, kCrabY - 8, 0.0, -8.0, 0.8, kBang);
            for (int i = 0; i < 5; ++i) {
                Spawn('d', mugX + (side > 0 ? -1 : 5), kFeetRow - 3, -side * Rnd(8.0, 22.0), Rnd(-14.0, -4.0), 0.6,
                      kCoffeeDrop, 120.0);
            }
        }
        if (t > 3.6) {
            timerA_ -= dt;
            if (timerA_ <= 0.0) {
                timerA_ = 0.1;
                Spawn('*', kCrabX + RndI(1, 14), kCrabY + 5, Rnd(-10.0, 10.0), Rnd(-16.0, -6.0), 0.5, kBang);
            }
            pose_.pressedKey = RndI(2, 13);
            devSpeech_ = t < 4.7 ? "OOPS" : nullptr;
        }
        pose_.eyes = Eyes::Surprised;
        pose_.left = Claw::High;
        pose_.right = Claw::High;
        shake_ = (static_cast<int>(t / 0.05) % 2) ? 1 : -1;
        return;
    }
    mug_ = 1;
    if (t < 7.4) {
        spill_ = std::max(0, 6 - static_cast<int>((t - 5.0) / 0.33));
        pose_.tool = Tool::Dryer;
        pose_.toolSide = -side;
        pose_.eyes = Eyes::Closed;
        pose_.lookY = 1;
        timerA_ -= dt;
        if (timerA_ <= 0.0) {
            timerA_ = 0.12;
            const double nx = side > 0 ? kCrabX - 2 : kCrabX + 17;
            Spawn('~', nx, kCrabY + 4 + RndI(0, 1), side * Rnd(10.0, 16.0), Rnd(-1.0, 1.0), 0.8, kSteam, 0.0, 0.5);
            if (spill_ > 0 && Rnd() < 0.5) {
                Spawn('~', kCrabX + RndI(2, 13), kCrabY + 5, 0.0, -8.0, 0.9, kSteam, 0.0, 0.6);
            }
        }
        return;
    }
    if (t < 8.0) {
        const bool down = t > 7.6 && t < 7.8;
        Claw& arm = side > 0 ? pose_.right : pose_.left;
        arm = down ? Claw::Down : Claw::Mid;
        pose_.pressedKey = down ? (side > 0 ? 10 : 5) : -1;
        pose_.lookY = 1;
        if (down && phase_ == 1) {
            phase_ = 2;
            Spawn('1', kCrabX + (side > 0 ? 9 : 4), kCrabY - 6, 0.0, -12.0, 1.0, kCode);
        }
        return;
    }
    pose_.keyboard = false;
    pose_.left = Claw::High;
    pose_.right = Claw::High;
    pose_.eyes = Eyes::Happy;
    if (phase_ == 2) {
        phase_ = 3;
        Spawn('h', kCrabX + 5, kCrabY - 9, 0.0, -9.0, 1.0, kHeart);
    }
}

void Mate::StepIceSkate(double dt)
{
    const double t = actT_;
    const double s = scale_;
    pose_.iceSkates = true;
    pose_.hat = outfit_ == Hat::None ? Hat::Beanie : outfit_;
    pose_.beard = outfit_ == Hat::Santa;
    pose_.eyes = Eyes::Happy;
    lift_ = 1;
    if (phase_ == 1) {
        const double ct = t - timerA_;
        static const int kLook[4] = {1, 0, -1, 0};
        pose_.lookX = kLook[static_cast<int>(ct / 0.08) % 4];
        pose_.left = Claw::High;
        pose_.right = Claw::High;
        pose_.legs = Legs::LiftRight;
        if (ct > 1.2) {
            phase_ = 2;
            dir_ = -dir_;
        }
        return;
    }
    if (t > actDur_ - 0.8) {
        pose_.left = Claw::Up;
        pose_.right = Claw::Up;
        if (phase_ != 3) {
            phase_ = 3;
            Spawn('*', kCrabX - 1, kCrabY - 4, -8.0, -8.0, 0.5, kWhite);
            Spawn('*', kCrabX + 15, kCrabY - 4, 8.0, -8.0, 0.5, kWhite);
        }
        return;
    }
    const double w = surfRect_.right - surfRect_.left;
    const double m = 10.0 * s;
    const double stride = std::fmod(t, 0.9) / 0.9;
    relX_ += 34.0 * s * (0.6 + 0.8 * (1.0 - stride)) * dt * dir_;
    const bool wall = relX_ <= m || relX_ >= w - m;
    relX_ = std::clamp(relX_, m, std::max(m, w - m));
    const int k = static_cast<int>(t / 0.9);
    pose_.lookX = dir_;
    pose_.left = Claw::Up;
    pose_.right = Claw::Up;
    pose_.legs = stride < 0.55 ? (k % 2 ? Legs::LiftLeft : Legs::LiftRight) : Legs::Stand;
    if (counter_ != k) {
        counter_ = k;
        const double bx = dir_ > 0 ? kCrabX + 1 : kCrabX + 14;
        for (int i = 0; i < 3; ++i) {
            Spawn('p', bx, kFeetRow - 1 - i % 2, -dir_ * Rnd(8.0, 16.0), Rnd(-6.0, -2.0), 0.5, kWhite, 20.0);
        }
    }
    if (phase_ == 0 && (t > 3.6 || wall)) {
        phase_ = 1;
        timerA_ = t;
        hopV_ = 30.0;
        Spawn('*', kCrabX - 2, kCrabY - 2, -10.0, -6.0, 0.5, kWhite);
        Spawn('*', kCrabX + 16, kCrabY - 2, 10.0, -6.0, 0.5, kWhite);
    } else if (phase_ == 2 && wall && (dir_ > 0) == (relX_ >= w - m)) {
        dir_ = -dir_;
    }
}

void Mate::StepSnowman(double dt)
{
    (void)dt;
    const double t = actT_;
    const int side = propSide_;
    const int cx = side > 0 ? kCrabX + 24 : kCrabX - 9;
    Claw& arm = side > 0 ? pose_.right : pose_.left;
    pose_.hat = outfit_ == Hat::None ? Hat::Beanie : outfit_;
    pose_.beard = outfit_ == Hat::Santa;
    pose_.lookX = side;
    auto once = [&](int step) {
        if (phase_ >= step) {
            return false;
        }
        phase_ = step;
        return true;
    };
    if (t < 0.4) {
        return;
    }
    if (t < 3.0) {
        const int stage = 1 + static_cast<int>((t - 0.4) / 0.65);
        snowman_ = std::min(stage, 4);
        pose_.lookY = 1;
        arm = static_cast<int>(t / 0.15) % 2 ? Claw::Down : Claw::Mid;
        if (once(snowman_)) {
            Spawn('p', cx - side * 5, kFeetRow - 3, -side * 6.0, -8.0, 0.6, kWhite, 25.0);
            Spawn('p', cx, kFeetRow - 2 * snowman_ - 2, Rnd(-5.0, 5.0), -9.0, 0.6, kWhite, 25.0);
        }
        return;
    }
    snowman_ = 4;
    if (t < 3.8) {
        snowCarry_ = 3;
        pose_.left = Claw::High;
        pose_.right = Claw::High;
        pose_.lookX = 0;
        pose_.lookY = -1;
        return;
    }
    snowman_ = 5;
    if (once(5)) {
        Puff(cx, kFeetRow - 14, 4, kWhite);
    }
    if (t < 4.4) {
        pose_.eyes = Eyes::Happy;
        return;
    }
    if (t < 5.2) {
        snowCarry_ = 2;
        pose_.left = Claw::High;
        pose_.right = Claw::High;
        pose_.lookX = 0;
        pose_.lookY = -1;
        return;
    }
    snowman_ = 6;
    if (once(6)) {
        Puff(cx, kFeetRow - 20, 4, kWhite);
    }
    if (t < 6.2) {
        arm = static_cast<int>(t / 0.2) % 2 ? Claw::Up : Claw::Mid;
        if (t > 5.7) {
            snowman_ = 7;
        }
        return;
    }
    snowman_ = 7;
    if (t < 7.0) {
        arm = static_cast<int>(t / 0.2) % 2 ? Claw::Up : Claw::Mid;
        if (t > 6.6) {
            snowman_ = 8;
        }
        return;
    }
    snowman_ = 8;
    if (t < 7.6) {
        arm = Claw::High;
        if (t > 7.3) {
            snowman_ = 9;
            if (once(9)) {
                Spawn('*', cx - 5, kFeetRow - 27, -6.0, -6.0, 0.5, kBang);
                Spawn('*', cx + 3, kFeetRow - 28, 6.0, -6.0, 0.5, kBang);
            }
        }
        return;
    }
    snowman_ = 9;
    if (t < actDur_ - 0.6) {
        pose_.eyes = Eyes::Happy;
        const bool beat = static_cast<int>(t / 0.3) % 2 != 0;
        arm = beat ? Claw::High : Claw::Up;
        snowmanWave_ = !beat;
        if (once(10)) {
            Spawn('h', (kCrabX + 8 + cx) / 2 - 2, kFeetRow - 24, 0.0, -9.0, 1.2, kHeart);
        }
        return;
    }
    snowman_ = 0;
    pose_.eyes = Eyes::Happy;
    if (once(11)) {
        Puff(cx, kFeetRow - 14, 6, kWhite);
        Puff(cx, kFeetRow - 6, 5, kWhite);
    }
}

void Mate::StepMerge(double dt)
{
    const double t = actT_;
    if (phase_ == 0) {
        phase_ = 1;
        Puff(kCrabX - 5, kCrabY + 4, 3, kWhite);
        Puff(kCrabX + 21, kCrabY + 4, 3, kWhite);
    }
    if (t < 0.3) {
        return;
    }
    sheetGap_ = 10;
    sheetY_ = 1;
    pose_.left = Claw::Up;
    pose_.right = Claw::Up;
    if (t < 2.6) {
        pose_.lookX = static_cast<int>((t - 0.3) / 0.55) % 2 ? 1 : -1;
        if (counter_ == 0 && t > 0.8) {
            counter_ = 1;
            Spawn('<', kCrabX - 4, kCrabY - 6, 0.0, -8.0, 1.0, kPea);
        }
        if (counter_ == 1 && t > 1.4) {
            counter_ = 2;
            Spawn('>', kCrabX + 21, kCrabY - 6, 0.0, -8.0, 1.0, kTomato);
        }
        if (counter_ == 2 && t > 2.0) {
            counter_ = 3;
            Spawn('=', kCrabX + 7, kCrabY - 9, 0.0, -8.0, 1.0, kWhite);
        }
        return;
    }
    if (t < 3.6) {
        pose_.lookY = -1;
        pose_.left = static_cast<int>(t / 0.15) % 2 ? Claw::High : Claw::Up;
        if (counter_ == 3) {
            counter_ = 4;
            Spawn('?', kCrabX + 6, kCrabY - 9, 0.0, -6.0, 1.0, kWhite);
        }
        return;
    }
    if (t < 5.0) {
        sheetGap_ = static_cast<int>(std::lround(10.0 * (1.0 - Smooth((t - 3.6) / 0.9))));
        pose_.left = Claw::Mid;
        pose_.right = Claw::Mid;
        pose_.lookY = 1;
        if (t > 4.6) {
            pose_.eyes = Eyes::Surprised;
            shake_ = (static_cast<int>(t / 0.06) % 2) ? 1 : -1;
            if (counter_ == 4) {
                counter_ = 5;
                Spawn('!', kCrabX + 6, kCrabY - 9, 0.0, -8.0, 0.8, kBang);
            }
        }
        return;
    }
    sheetGap_ = 0;
    if (t < 6.6) {
        taped_ = true;
        timerB_ = std::min(8.0, (t - 5.0) / 0.1);
        const bool a = static_cast<int>(t / 0.12) % 2 == 0;
        pose_.left = a ? Claw::Up : Claw::Mid;
        pose_.right = a ? Claw::Mid : Claw::Up;
        pose_.lookY = 1;
        timerA_ -= dt;
        if (timerA_ <= 0.0) {
            timerA_ = 0.15;
            Spawn('p', kCrabX + 8 + RndI(-1, 1), kCrabY + 1 + RndI(0, 6), Rnd(-6.0, 6.0), Rnd(-6.0, -2.0), 0.4, kWhite);
        }
        return;
    }
    taped_ = true;
    timerB_ = 8.0;
    sheetY_ = -6;
    pose_.left = Claw::High;
    pose_.right = Claw::High;
    pose_.eyes = Eyes::Happy;
    if (counter_ == 5) {
        counter_ = 6;
        hopV_ = 40.0;
    }
    devSpeech_ = t > 6.8 && t < 8.3 ? "MERGED" : nullptr;
}

void Mate::RenderDev(int ox, int oy, bool front)
{
    constexpr uint32_t kCoffeeSpill = 0x6B3E1F;
    const int side = propSide_;
    if (!front) {
        if (duckDir_ != 0) {
            canvas_.DrawDuck(side > 0 ? kCrabX + 19 : kCrabX - 10, kFeetRow - 1 - duckBob_, duckDir_, duckQuack_);
        }
        if (plates_ > 0) {
            canvas_.DrawPlates(side > 0 ? kCrabX + 18 : kCrabX - 9, kFeetRow - 1, plates_, plateLean_);
        }
        if (mug_ > 0) {
            canvas_.DrawMug(side > 0 ? kCrabX + 17 : kCrabX - 7, kFeetRow - 1, side, mug_ == 2);
        }
        if (snowman_ > 0) {
            canvas_.DrawSnowman(side > 0 ? kCrabX + 24 : kCrabX - 9, kFeetRow - 1, snowman_, snowmanWave_, -side);
        }
        return;
    }
    if (snowCarry_ > 0) {
        canvas_.DrawSnowman(ox + 8, oy - (pose_.hat != Hat::None ? 8 : 1), snowCarry_, false, 1);
    }
    if (flyPlateX_ >= 0) {
        canvas_.DrawPlate(flyPlateX_, flyPlateY_);
    }
    if (spill_ > 0) {
        for (int k = 0; k < spill_; ++k) {
            const int x = side > 0 ? ox + 14 - k : ox + 1 + k;
            canvas_.Put(x, oy + 8, kCoffeeSpill);
            if (k % 2 == 0) {
                canvas_.Put(x, oy + 9, kCoffeeSpill);
            }
        }
    }
    if (sheetGap_ >= 0) {
        const int top = oy + sheetY_;
        const int misaligned = sheetGap_ < 3 ? 1 : 0;
        canvas_.DrawSheet(ox + 2 - sheetGap_, top, kPea, 1);
        canvas_.DrawSheet(ox + 8 + sheetGap_, top + misaligned, kTomato, 2);
        if (taped_) {
            canvas_.DrawTape(ox + 7, top, static_cast<int>(timerB_) + misaligned);
        }
    }
    if (bulb_) {
        canvas_.DrawBulb(ox + 8, oy - 12);
    }
    if (devSpeech_) {
        canvas_.DrawSpeech(ox + 8, sheetGap_ >= 0 ? oy + sheetY_ - 1 : oy - 1, devSpeech_, 1000);
    }
}

void Mate::Render()
{
    if (!bits_) {
        return;
    }
    canvas_.Clear();
    const int ox = kCrabX + shake_;
    const int oy = kCrabY - static_cast<int>(std::lround(hop_)) - lift_ + sink_;
    if (ladderH_ > 0) {
        canvas_.DrawLadder(kCrabX + 5, kCrabY + kCrabH - 1, ladderH_);
    }
    if (yogaMat_ > 0) {
        const int x0 = kCrabX - 3;
        for (int x = x0; x < x0 + yogaMat_; ++x) {
            canvas_.Put(x, kFeetRow - 2, (x - x0) % 5 == 0 ? kMatLight : kMat);
            canvas_.Put(x, kFeetRow - 1, kMatDark);
        }
        if (yogaMat_ < kMatWidth) {
            const int rx = x0 + yogaMat_;
            for (int y = kFeetRow - 3; y <= kFeetRow - 1; ++y) {
                canvas_.Put(rx, y, kMatDark);
                canvas_.Put(rx + 1, y, kMat);
            }
        }
    }
    if (dustPile_ > 0) {
        const int cx = dir_ > 0 ? ox + 25 : ox - 10;
        for (int j = 0; j < dustPile_; ++j) {
            const int half = dustPile_ - j;
            for (int x = cx - half; x <= cx + half; ++x) {
                canvas_.Put(x, kFeetRow - 1 - j, (x + j) % 3 == 0 ? kDustDark : kDust);
            }
        }
    }
    if (rocketRide_) {
        canvas_.DrawRocket(ox + 1, oy - 10, 4, rocketFlame_);
    } else if (rocketLevel_ > 0) {
        canvas_.DrawRocket((propSide_ > 0 ? kCrabX + 19 : kCrabX - 17) - propSide_ * rocketShift_, kFeetRow - 20, rocketLevel_, 0);
    }
    if (easel_) {
        canvas_.DrawEasel(easelSide_ > 0 ? kCrabX + 18 : kCrabX - 11, kCrabY - 1, painting_, revealed_);
    }
    if (rainbow_ > 0) {
        canvas_.DrawRainbow(kCrabX + 8, kCrabY + 6, rainbow_);
    }
    if (plantLevel_ >= 0) {
        canvas_.DrawPlant(propSide_ > 0 ? kCrabX + 20 : kCrabX - 9, kFeetRow - 1, plantLevel_);
    }
    if (bobberY_ >= 0) {
        canvas_.DrawLine(ox + rodX_, oy + rodY_, ox + rodX_ + 2, bobberY_, 0xDDDDDD, 200);
        canvas_.Put(ox + rodX_ + 2, bobberY_, kBobber);
        canvas_.Put(ox + rodX_ + 2, bobberY_ + 1, kWhite);
    }
    if (chuteFold_ == 2) {
        canvas_.DrawParachute(ox + 8, oy - 14, 2);
    }
    RenderDuo(ox, oy, false);
    RenderDev(ox, oy, false);
    if (!duoGone_) {
        canvas_.DrawCrab(pose_, ox, oy);
        RenderDuo(ox, oy, true);
    }
    RenderDev(ox, oy, true);
    if (sink_ > 0) {
        canvas_.Erase(ox - 6, kFeetRow, ox + kCrabW + 6, kCanvasH - 1);
    }
    if (portalX_ >= 0) {
        canvas_.DrawPortal(portalX_, kFeetRow, portalOpen_, portalKind_, static_cast<int>(clock_ / 0.05));
    }
    if (chuteFold_ == 0 || chuteFold_ == 1) {
        canvas_.DrawParachute(ox + 8, oy - 14, chuteFold_);
    }
    if (juggle_) {
        for (int k = 0; k < 3; ++k) {
            if (k == juggleDrop_) {
                continue;
            }
            const double ph = 2.0 * std::fmod(actT_ * 0.9 + k / 3.0, 1.0);
            double x = 0.0;
            double y = 0.0;
            if (ph < 1.0) {
                x = ox + 0.5 + 14.0 * ph;
                y = oy - 1.0 - 12.0 * std::sin(kPi * ph);
            } else {
                x = ox + 14.5 - 14.0 * (ph - 1.0);
                y = oy - 1.0 - 4.0 * std::sin(kPi * (ph - 1.0));
            }
            canvas_.DrawGlyph('t', static_cast<int>(std::lround(x)), static_cast<int>(std::lround(y)), kBalls[k], 255);
        }
    }
    if (stars_) {
        const int sy = pose_.hat != Hat::None ? oy - 6 : oy - 3;
        for (int k = 0; k < 3; ++k) {
            const double a = clock_ * 5.0 + k * 2.0 * kPi / 3.0;
            const int x = ox + 7 + static_cast<int>(std::lround(8.0 * std::cos(a)));
            const int y = sy + static_cast<int>(std::lround(2.0 * std::sin(a)));
            canvas_.DrawGlyph('s', x - 1, y - 1, kBang, 255);
        }
    }
    if (bubble_ >= 0) {
        canvas_.DrawBubble(ox + 9, oy - 11, bubble_);
    }
    for (const Particle& p : particles_) {
        const int alpha = static_cast<int>(255.0 * std::min(1.0, p.life / 0.35) * p.alpha);
        canvas_.DrawGlyph(p.ch, static_cast<int>(std::lround(p.x)), static_cast<int>(std::lround(p.y)), p.color, alpha);
    }
    const int w = canvas_.PixelWidth();
    const int h = canvas_.PixelHeight();
    std::memcpy(bits_, canvas_.Data(), static_cast<size_t>(w) * h * 4);

    SIZE size{w, h};
    POINT src{0, 0};
    POINT dst{static_cast<LONG>(std::lround(footX_)) - kFootLX * scale_,
              static_cast<LONG>(std::lround(footY_)) - kFeetRow * scale_};
    BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(crab_, nullptr, &dst, &size, memDc_, &src, 0, &bf, ULW_ALPHA);
    RenderProp(dst);
}

namespace {

constexpr double kWalkSpeed = 30.0;
constexpr int kPropW = 80;
constexpr int kPropH = 74;
constexpr int kPropCX = 40;
constexpr int kPropBottom = 64;
constexpr uint32_t kNeon = 0x39FF14;
constexpr uint32_t kChant = 0xB98CFF;
constexpr uint32_t kSaberBlue = 0x4FC3E8;
constexpr uint32_t kSaberRed = 0xFF4A4A;
constexpr char kFine[] = "THIS IS FINE.";
constexpr char kDots[] = "...";

static_assert(sizeof(WPARAM) >= 8, "the duo request packs the meeting point in the high bits of WPARAM");

double DuoGap(int kind)
{
    static const double kGaps[kDuoCount] = {26, 30, 26, 30, 34, 38, 54, 28, 20, 34, 18, 28, 34, 24,
                                            40, 44, 24, 18, 22, 22, 18, 26, 44, 30, 46, 34,
                                            8, 22, 22, 26, 20, 15};
    return kGaps[kind];
}

double DuoLength(int kind)
{
    static const double kLengths[kDuoCount] = {4.0, 3.0, 7.2, 7.0, 8.0, 30.0, 12.6, 5.0, 7.0, 8.0, 4.5, 7.2, 9.0, 3.6,
                                               7.0, 8.6, 5.6, 5.2, 9.0, 7.5, 6.4, 7.2, 10.5, 9.5, 9.0, 9.0,
                                               8.0, 9.0, 10.0, 9.5, 8.5, 9.5};
    return kLengths[kind];
}

double DuoReach(int kind)
{
    switch (kind) {
    case kAnimDuoLeapfrog - kAnimDuoLook: return 36.0;
    case kAnimTrioConga - kAnimDuoLook: return 26.0;
    default: return 0.0;
    }
}

double DuoHalf(int kind)
{
    const double g = DuoGap(kind);
    return (kind >= kFirstTrio ? g : g / 2.0) + DuoReach(kind);
}

}

bool Mate::IsCrab(HWND hwnd)
{
    wchar_t cls[32] = {};
    return hwnd && GetClassNameW(hwnd, cls, 32) > 0 && std::wcscmp(cls, kCrabClass) == 0;
}

bool Mate::PeerFoot(HWND peer, double* x, double* y) const
{
    RECT r{};
    if (!peer || !IsWindow(peer) || !IsWindowVisible(peer) || !GetWindowRect(peer, &r)) {
        return false;
    }
    if (r.right - r.left != canvas_.PixelWidth()) {
        return false;
    }
    *x = r.left + static_cast<double>(kFootLX) * scale_;
    *y = r.top + static_cast<double>(kFeetRow) * scale_;
    return true;
}

HWND Mate::FindPeer(double maxDx, double* x, double* y) const
{
    HWND best = nullptr;
    double bestDist = maxDx;
    for (HWND h = FindWindowExW(nullptr, nullptr, kCrabClass, nullptr); h; h = FindWindowExW(nullptr, h, kCrabClass, nullptr)) {
        double px = 0.0;
        double py = 0.0;
        if (h == crab_ || !GetPropW(h, kDuoProp) || !PeerFoot(h, &px, &py) || std::abs(py - footY_) > 3.0 * scale_) {
            continue;
        }
        const double dist = std::abs(px - footX_);
        if (dist <= bestDist) {
            best = h;
            bestDist = dist;
            *x = px;
            *y = py;
        }
    }
    return best;
}

bool Mate::FindBoostTarget(double x, double footY, double* top)
{
    const double s = scale_;
    scanner_.Refresh();
    const auto& wins = scanner_.Windows();
    bool found = false;
    for (size_t i = 0; i < wins.size(); ++i) {
        const RECT& r = wins[i].rect;
        if (!wins[i].surface || wins[i].hwnd == surfHwnd_) {
            continue;
        }
        if (r.top > footY - 30.0 * s || r.top < footY - 170.0 * s || x < r.left + 14.0 * s || x > r.right - 14.0 * s) {
            continue;
        }
        POINT p{static_cast<LONG>(x), r.top + 2};
        if (scanner_.IsCovered(p, i)) {
            continue;
        }
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        GetMonitorInfoW(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST), &mi);
        if (r.top - kCrabH * s < mi.rcMonitor.top) {
            continue;
        }
        if (!found || r.top > *top) {
            *top = r.top;
            found = true;
        }
    }
    return found;
}

int Mate::FindPeers(double maxDx, HWND* peers, double* xs) const
{
    int n = 0;
    double dist[2] = {0.0, 0.0};
    for (HWND h = FindWindowExW(nullptr, nullptr, kCrabClass, nullptr); h; h = FindWindowExW(nullptr, h, kCrabClass, nullptr)) {
        double px = 0.0;
        double py = 0.0;
        if (h == crab_ || !GetPropW(h, kDuoProp) || !PeerFoot(h, &px, &py) || std::abs(py - footY_) > 3.0 * scale_) {
            continue;
        }
        const double dd = std::abs(px - footX_);
        if (dd > maxDx) {
            continue;
        }
        int at = n;
        while (at > 0 && dist[at - 1] > dd) {
            --at;
        }
        if (at >= 2) {
            continue;
        }
        for (int k = std::min(n, 1); k > at; --k) {
            peers[k] = peers[k - 1];
            xs[k] = xs[k - 1];
            dist[k] = dist[k - 1];
        }
        peers[at] = h;
        xs[at] = px;
        dist[at] = dd;
        n = std::min(2, n + 1);
    }
    return n;
}

bool Mate::IsTrio() const
{
    return static_cast<int>(duo_) >= kFirstTrio;
}

void Mate::EndAsk()
{
    if (askPeer2_) {
        if (askAccepts_ & 1) {
            PostMessageW(askPeer_, kMsgDuoEnd, 0, reinterpret_cast<LPARAM>(crab_));
        }
        if (askAccepts_ & 2) {
            PostMessageW(askPeer2_, kMsgDuoEnd, 0, reinterpret_cast<LPARAM>(crab_));
        }
    }
    askPeer_ = nullptr;
    askPeer2_ = nullptr;
    askAccepts_ = 0;
}

bool Mate::TryDuo(int forced)
{
    if (askPeer_ || peer_ || state_ != State::Active || surface_ == Surface::None || flyY_ > 0.0 || overX_ != 0.0) {
        return false;
    }
    const double s = scale_;
    const double maxDx = (forced >= 0 ? 400.0 : 120.0) * s;
    double px = 0.0;
    double py = 0.0;
    const HWND peer = FindPeer(maxDx, &px, &py);
    if (!peer) {
        return false;
    }
    HWND trio[2] = {nullptr, nullptr};
    double trioX[2] = {0.0, 0.0};
    const bool canTrio = FindPeers(maxDx, trio, trioX) == 2;
    const int side = px >= footX_ ? 1 : -1;
    auto clampMeet = [&](double center, int kind) {
        const double half = DuoHalf(kind) * s;
        const double lo = surfRect_.left + 10.0 * s + half;
        const double hi = std::max(lo, surfRect_.right - 10.0 * s - half);
        return std::clamp(center, lo, hi);
    };
    auto meetFor = [&](int kind) {
        if (kind >= kFirstTrio) {
            return clampMeet((footX_ + trioX[0] + trioX[1]) / 3.0, kind);
        }
        return clampMeet((footX_ + px) / 2.0, kind);
    };
    auto canBoost = [&](int kind) {
        double top = 0.0;
        return FindBoostTarget(meetFor(kind) - side * DuoGap(kind) * s / 2.0, edge_, &top);
    };
    int kind = forced;
    if (kind < 0) {
        int weights[kDuoCount] = {};
        int total = 0;
        for (int k = 0; k < kDuoCount; ++k) {
            weights[k] = settings_.Weight(kAnimFirstDuo + k);
            if (weights[k] > 0 && k >= kFirstTrio && !canTrio) {
                weights[k] = 0;
            }
            if (weights[k] > 0 && k == static_cast<int>(Duo::Boost) && !canBoost(k)) {
                weights[k] = 0;
            }
            total += weights[k];
        }
        if (total <= 0) {
            return false;
        }
        int r = RndI(0, total - 1);
        for (kind = 0; kind < kDuoCount - 1 && r >= weights[kind]; ++kind) {
            r -= weights[kind];
        }
    } else if (kind >= kFirstTrio && !canTrio) {
        return false;
    } else if (kind == static_cast<int>(Duo::Boost) && !canBoost(kind)) {
        return false;
    }
    const double meet = meetFor(kind);
    askT_ = 1.0;
    askDuo_ = kind;
    askMeet_ = static_cast<int>(std::lround(meet));
    askForced_ = forced >= 0;
    if (kind >= kFirstTrio) {
        const double g = DuoGap(kind) * s;
        double xs[3] = {footX_, trioX[0], trioX[1]};
        int order[3] = {0, 1, 2};
        std::sort(order, order + 3, [&](int a, int b) { return xs[a] < xs[b]; });
        int slots[3] = {0, 0, 0};
        for (int i = 0; i < 3; ++i) {
            slots[order[i]] = i - 1;
        }
        double walk = 0.0;
        for (int i = 0; i < 3; ++i) {
            walk = std::max(walk, std::abs(meet + slots[i] * g - xs[i]));
        }
        askPeer_ = trio[0];
        askPeer2_ = trio[1];
        askAccepts_ = 0;
        askSlot_ = slots[0];
        askSide_ = 1;
        askApproach_ = static_cast<int>(std::lround(std::clamp(walk / (kWalkSpeed * s), 0.6, 20.0) * 10.0));
        for (int i = 0; i < 2; ++i) {
            const WPARAM wp = (static_cast<WPARAM>(static_cast<uint32_t>(askMeet_)) << 32) |
                              (static_cast<WPARAM>(askApproach_) << 16) |
                              (static_cast<WPARAM>(slots[i + 1] + 1) << 10) | (askForced_ ? 0x200u : 0u) |
                              static_cast<WPARAM>(kind);
            PostMessageW(trio[i], kMsgDuoAsk, wp, reinterpret_cast<LPARAM>(crab_));
        }
        return true;
    }
    const double half = DuoGap(kind) * s / 2.0;
    const double walk = std::max(std::abs(meet - side * half - footX_), std::abs(meet + side * half - px));
    askPeer_ = peer;
    askPeer2_ = nullptr;
    askSide_ = side;
    askApproach_ = static_cast<int>(std::lround(std::clamp(walk / (kWalkSpeed * s), 0.6, 20.0) * 10.0));
    const WPARAM wp = (static_cast<WPARAM>(static_cast<uint32_t>(askMeet_)) << 32) |
                      (static_cast<WPARAM>(askApproach_) << 16) | (side > 0 ? 0x100u : 0u) |
                      (askForced_ ? 0x200u : 0u) | static_cast<WPARAM>(kind);
    PostMessageW(peer, kMsgDuoAsk, wp, reinterpret_cast<LPARAM>(crab_));
    return true;
}

bool Mate::CanJoinDuo(bool forced) const
{
    if (state_ != State::Active || peer_ || act_ == Act::Duo || flyY_ > 0.0 || overX_ != 0.0) {
        return false;
    }
    if (forced) {
        return true;
    }
    switch (act_) {
    case Act::Sit:
    case Act::Typing:
    case Act::Walk:
    case Act::Look:
    case Act::Think:
    case Act::Wave:
    case Act::Dance:
        return askPeer_ == nullptr;
    default:
        return false;
    }
}

void Mate::OnDuoAsk(HWND from, WPARAM wp)
{
    if (!IsCrab(from) || from == crab_) {
        return;
    }
    const int kind = static_cast<int>(wp & 0xFF);
    const bool forced = (wp & 0x200) != 0;
    const bool trio = kind >= kFirstTrio;
    const int leaderSide = (wp & 0x100) ? 1 : -1;
    const int slot = static_cast<int>((wp >> 10) & 3) - 1;
    const int meet = static_cast<int>(static_cast<uint32_t>(wp >> 32));
    const double approach = static_cast<double>((wp >> 16) & 0xFFFF) / 10.0;
    const LPARAM me = reinterpret_cast<LPARAM>(crab_);
    const double s = scale_;
    bool ok = kind < kDuoCount && CanJoinDuo(forced) && (forced || settings_.Weight(kAnimFirstDuo + kind) > 0);
    double px = 0.0;
    double py = 0.0;
    ok = ok && PeerFoot(from, &px, &py) && std::abs(py - footY_) <= 3.0 * s;
    if (ok) {
        const double target = trio ? meet + slot * DuoGap(kind) * s : meet + leaderSide * DuoGap(kind) * s / 2.0;
        const double rel = target - surfRect_.left;
        const double w = surfRect_.right - surfRect_.left;
        ok = rel >= 10.0 * s - 2.0 && rel <= w - 10.0 * s + 2.0;
        if (ok && kind == static_cast<int>(Duo::Boost)) {
            ok = FindBoostTarget(meet - leaderSide * DuoGap(kind) * s / 2.0, edge_, &boostTop_);
        }
    }
    if (!ok) {
        PostMessageW(from, kMsgDuoDecline, 0, me);
        return;
    }
    askPeer_ = nullptr;
    askPeer2_ = nullptr;
    PostMessageW(from, kMsgDuoAccept, static_cast<WPARAM>(kind), me);
    BeginDuo(static_cast<Duo>(kind), false, from, meet, trio ? 1 : -leaderSide, approach, trio ? slot : 0);
}

void Mate::OnDuoAccept(HWND from, int kind)
{
    const bool ready = state_ == State::Active && act_ == Act::Sit && !peer_ && kind == askDuo_;
    if (from && askPeer2_ && (from == askPeer_ || from == askPeer2_)) {
        askAccepts_ |= from == askPeer_ ? 1 : 2;
        if (askAccepts_ != 3) {
            return;
        }
        if (!ready) {
            EndAsk();
            return;
        }
        const HWND a = askPeer_;
        const HWND b = askPeer2_;
        askPeer_ = nullptr;
        askPeer2_ = nullptr;
        askAccepts_ = 0;
        BeginDuo(static_cast<Duo>(kind), true, a, askMeet_, 1, askApproach_ / 10.0, askSlot_);
        peer2_ = b;
        return;
    }
    if (from && from == askPeer_ && ready) {
        askPeer_ = nullptr;
        BeginDuo(static_cast<Duo>(kind), true, from, askMeet_, askSide_, askApproach_ / 10.0);
        return;
    }
    if (from == askPeer_) {
        askPeer_ = nullptr;
    }
    if (IsCrab(from)) {
        PostMessageW(from, kMsgDuoEnd, 0, reinterpret_cast<LPARAM>(crab_));
    }
}

void Mate::OnDuoDecline(HWND from)
{
    if (!from || (from != askPeer_ && from != askPeer2_)) {
        return;
    }
    EndAsk();
    if (askForced_ && state_ == State::Active) {
        Spawn('?', kCrabX + 6, kCrabY - 8, 0.0, -6.0, 1.0, kWhite);
    }
}

void Mate::OnDuoEnd(HWND from)
{
    if (from && (from == askPeer_ || from == askPeer2_)) {
        EndAsk();
    }
    if (!from || (from != peer_ && from != peer2_) || state_ != State::Active || act_ != Act::Duo || duoDetached_) {
        return;
    }
    if (from == peer_) {
        peer_ = peer2_;
        peer2_ = nullptr;
    } else {
        peer2_ = nullptr;
    }
    bubble_ = -1;
    NextActivity();
}

void Mate::BeginDuo(Duo kind, bool lead, HWND peer, int meet, int side, double approach, int slot)
{
    const double s = scale_;
    BeginAct(Act::Duo);
    duo_ = kind;
    duoLead_ = lead;
    peer_ = peer;
    peer2_ = nullptr;
    duoSide_ = side;
    duoSlot_ = slot;
    duoMeet_ = meet;
    duoSeed_ = meet;
    duoCrumb_ = 0;
    duoDetached_ = false;
    duoLost_ = 0.0;
    const double gap = DuoGap(static_cast<int>(kind));
    duoLive_ = gap;
    double px = 0.0;
    double py = 0.0;
    if (PeerFoot(peer, &px, &py)) {
        duoLive_ = std::abs(px - footX_) / s;
    }
    duoFrom_ = relX_;
    const double w = surfRect_.right - surfRect_.left;
    const double m = 10.0 * s;
    double target = meet - side * gap * s / 2.0;
    if (static_cast<int>(kind) >= kFirstTrio) {
        target = meet + slot * gap * s;
        duoSide_ = slot == 0 ? 1 : -slot;
    }
    duoTo_ = std::clamp(target - surfRect_.left, m, std::max(m, w - m));
    duoApproach_ = std::clamp(approach, 0.6, 20.0);
    actDur_ = duoApproach_ + DuoLength(static_cast<int>(kind));
    duoCooldown_ = Rnd(20.0, 40.0);
}

int Mate::MidX() const
{
    if (IsTrio()) {
        return kCrabX + 8 + static_cast<int>(std::lround((duoMeet_ - footX_) / scale_));
    }
    return kCrabX + 8 + duoSide_ * static_cast<int>(std::lround(duoLive_ / 2.0));
}

void Mate::StepDuo(double dt)
{
    const double s = scale_;
    if (!duoDetached_) {
        double px = 0.0;
        double py = 0.0;
        bool alive = PeerFoot(peer_, &px, &py) && std::abs(py - footY_) <= 6.0 * s;
        if (alive && !IsTrio()) {
            duoLive_ = std::abs(px - footX_) / s;
        }
        if (alive && peer2_) {
            alive = PeerFoot(peer2_, &px, &py) && std::abs(py - footY_) <= 6.0 * s;
        }
        if (alive) {
            duoLost_ = 0.0;
        } else {
            duoLost_ += dt;
            if (duoLost_ > 0.5) {
                actDur_ = actT_;
                return;
            }
        }
    }
    const double t = actT_;
    if (t < duoApproach_) {
        relX_ = Lerp(duoFrom_, duoTo_, t / duoApproach_);
        if (std::abs(duoTo_ - duoFrom_) > 2.0 * s && t < duoApproach_ - 0.15) {
            const int ph = static_cast<int>(t / 0.11) % 4;
            pose_.legs = ph == 1 ? Legs::LiftLeft : (ph == 3 ? Legs::LiftRight : Legs::Stand);
            pose_.lookX = Sign(duoTo_ - duoFrom_);
        } else {
            pose_.lookX = duoSide_;
        }
        return;
    }
    relX_ = duoTo_;
    StepDuoKind(t - duoApproach_, dt);
}

void Mate::StepDuoKind(double u, double dt)
{
    const double s = scale_;
    const int d = duoSide_;
    const bool lead = duoLead_;
    Claw& nearClaw = d > 0 ? pose_.right : pose_.left;
    Claw& farClaw = d > 0 ? pose_.left : pose_.right;
    const int nearX = kCrabX + (d > 0 ? 15 : 0);
    const int mid = MidX();
    pose_.lookX = d;

    switch (duo_) {
    case Duo::Look: {
        const double off = lead ? 0.0 : 0.4;
        if (u > 0.8 + off && u < 0.95 + off) {
            pose_.eyes = Eyes::Closed;
        }
        if (u > 1.8) {
            pose_.eyes = Eyes::Happy;
            if (phase_ == 0) {
                phase_ = 1;
                hopV_ = 30.0;
                if (lead) {
                    Spawn('h', mid - 2, kCrabY - 8, 0.0, -9.0, 1.4, kHeart);
                }
            }
            if (u > 2.6 && std::fmod(u, 1.2) < 0.2) {
                pose_.body = Body::Crouch;
            }
        }
        break;
    }

    case Duo::Wave:
        pose_.eyes = Eyes::Happy;
        nearClaw = (static_cast<int>((u + (lead ? 0.0 : 0.09)) / 0.18) % 2) ? Claw::High : Claw::Up;
        if (phase_ == 0 && u > 0.3) {
            phase_ = 1;
            Spawn('h', nearX - 2, kCrabY - 7, d * 3.0, -9.0, 1.2, kHeart);
        }
        break;

    case Duo::Talk: {
        const int turn = static_cast<int>(u / 1.2);
        const double v = std::fmod(u, 1.2);
        if (turn >= 5) {
            pose_.eyes = Eyes::Happy;
            nearClaw = Claw::Up;
            farClaw = Claw::Up;
            if (phase_ == 0) {
                phase_ = 1;
                hopV_ = 30.0;
            }
            if (u < 6.6) {
                shake_ = (static_cast<int>(u / 0.08) % 2) ? 1 : -1;
            }
            break;
        }
        if ((turn % 2 == 0) == lead) {
            if (v < 1.0) {
                speech_ = kDots;
                speechChars_ = std::min(3, 1 + static_cast<int>(v / 0.25));
                pose_.mouth = std::fmod(u, 0.24) < 0.12;
            }
            nearClaw = (static_cast<int>(u / 0.3) % 2) ? Claw::Up : Claw::Mid;
        } else if (std::fmod(v, 0.6) < 0.15) {
            pose_.body = Body::Crouch;
        }
        break;
    }

    case Duo::Juggle:
        if (u < 6.0) {
            if (lead) {
                duoBalls_ = true;
            }
            pose_.lookY = -1;
            nearClaw = (static_cast<int>((u + (lead ? 0.0 : 0.15)) / 0.3) % 2) ? Claw::Up : Claw::Mid;
        } else {
            pose_.eyes = Eyes::Happy;
            if (phase_ == 0) {
                phase_ = 1;
                hopV_ = 30.0;
            }
            if (u < 6.4) {
                nearClaw = Claw::High;
                farClaw = Claw::High;
            } else if (u < 6.8) {
                pose_.body = Body::Crouch;
            }
        }
        break;

    case Duo::Cook:
        pose_.hat = Hat::Toque;
        if (u < 0.5) {
            pose_.hatDrop = static_cast<int>(std::lround((1.0 - u / 0.5) * 12.0));
        }
        if (lead) {
            if (u < 7.6) {
                duoProp_ = 1;
            }
            if (phase_ == 0) {
                phase_ = 1;
                Puff(mid, kFeetRow - 4, 6, kWhite);
            } else if (u >= 7.6 && phase_ == 1) {
                phase_ = 2;
                Puff(mid, kFeetRow - 4, 6, kWhite);
            }
            timerA_ -= dt;
            if (timerA_ <= 0.0 && u < 7.4) {
                timerA_ = 0.5;
                Spawn('~', mid + RndI(-3, 3), kFeetRow - 10, Rnd(-2.0, 2.0), -8.0, 1.0, kSteam, 0.0, 0.6);
            }
        }
        if (u < 6.0) {
            pose_.lookY = 1;
            if (lead) {
                nearClaw = (static_cast<int>(u / 0.25) % 2) ? Claw::Up : Claw::Mid;
            } else if (u >= 0.6) {
                const int k = static_cast<int>((u - 0.6) / 0.9);
                nearClaw = std::fmod(u - 0.6, 0.9) < 0.2 ? Claw::High : Claw::Mid;
                if (counter_ != k + 1) {
                    counter_ = k + 1;
                    const int kind = RndI(0, 2);
                    const char ch = kind == 0 ? 'c' : (kind == 1 ? 'p' : 't');
                    const uint32_t col = kind == 0 ? kCarrot : (kind == 1 ? kPea : kTomato);
                    Spawn(ch, nearX, kCrabY - 1, (mid - nearX) / 0.97, -30.0, 0.97, col, 70.0);
                }
            }
        } else {
            pose_.eyes = Eyes::Happy;
            if (actFlag_ == 0) {
                actFlag_ = 1;
                hopV_ = 25.0;
                Spawn('h', kCrabX + 5, kCrabY - 9, 0.0, -9.0, 1.2, kHeart);
            }
            if (u > 6.5 && u < 6.9) {
                pose_.body = Body::Crouch;
            }
        }
        break;

    case Duo::Rocket: {
        const int signX = kCrabX + 8 - d * 14;
        pose_.hat = Hat::HardHat;
        if (u < 0.5) {
            pose_.hatDrop = static_cast<int>(std::lround((1.0 - u / 0.5) * 12.0));
        }
        if (lead && u >= 0.3 && u < 10.5) {
            signDrop_ = u < 0.8 ? static_cast<int>(std::lround(14.0 * (0.8 - u) / 0.5)) : 0;
        }
        if (u < 1.2) {
            if (lead) {
                pose_.lookX = -d;
                pose_.tool = Tool::Hammer;
                pose_.toolSide = -d;
                if (u >= 0.6) {
                    farClaw = u < 0.8 ? Claw::High : Claw::Up;
                }
                if (u >= 0.8 && phase_ == 0) {
                    phase_ = 1;
                    Spawn('*', signX - 1, kFeetRow - 10, 0.0, -8.0, 0.4, kBang);
                    Spawn('*', signX - 1, kFeetRow - 3, -d * 6.0, -6.0, 0.4, kDust);
                }
            }
            break;
        }
        if (u < 7.2) {
            const int level = std::min(5, 1 + static_cast<int>((u - 1.2) / 1.2));
            if (lead) {
                duoProp_ = 4;
                duoLevel_ = level;
                if (actFlag_ != level) {
                    actFlag_ = level;
                    Puff(mid, std::max(4, kFeetRow - 10 * level), 4, kWhite);
                }
            }
            pose_.tool = Tool::Hammer;
            pose_.toolSide = d;
            pose_.lookY = level >= 4 ? -1 : 0;
            const int k = static_cast<int>((u - 1.2 + (lead ? 0.0 : 0.12)) / 0.25);
            const bool up = k % 2 == 0;
            nearClaw = up ? Claw::High : Claw::Up;
            if (!up && counter_ != k) {
                counter_ = k;
                Spawn('*', kCrabX + 8 + d * 10, kCrabY - 6, d * Rnd(2.0, 10.0), Rnd(-12.0, -5.0), 0.4, kBang);
            }
            break;
        }
        if (lead) {
            duoProp_ = 4;
            duoLevel_ = 5;
        }
        if (u < 8.2) {
            pose_.eyes = Eyes::Happy;
            pose_.left = Claw::High;
            pose_.right = Claw::High;
            if (phase_ < 2) {
                phase_ = 2;
                hopV_ = 40.0;
            }
            break;
        }
        relX_ = duoTo_ + d * 2.0 * s;
        lift_ = 4;
        nearClaw = Claw::High;
        pose_.legs = Legs::Spread;
        pose_.lookY = -1;
        if (u < 10.5) {
            if (phase_ < 3) {
                phase_ = 3;
                hopV_ = 30.0;
            }
            if (lead && u >= 9.0) {
                const int n = 3 - static_cast<int>((u - 9.0) / 0.5);
                if (n >= 1) {
                    duoCount_ = n;
                }
            }
            break;
        }
        farClaw = Claw::Up;
        if (lead) {
            duoFlame_ = 1 + static_cast<int>(u / 0.06) % 2;
            if (phase_ < 4) {
                phase_ = 4;
                Puff(signX, kFeetRow - 10, 8, kSmoke);
            }
            timerA_ -= dt;
            if (timerA_ <= 0.0) {
                timerA_ = 0.05;
                Spawn(Rnd() < 0.5 ? 'p' : 't', mid + RndI(-7, 7), kFeetRow + 4, Rnd(-16.0, 16.0),
                      u >= 11.0 ? Rnd(30.0, 50.0) : Rnd(-6.0, -2.0), 0.7, kSmoke, 0.0, 0.8);
            }
        }
        if (u < 11.0) {
            pose_.eyes = Eyes::Surprised;
            shake_ = (static_cast<int>(u / 0.04) % 2) ? 1 : -1;
            break;
        }
        duoDetached_ = true;
        pose_.eyes = lead ? Eyes::Happy : Eyes::Surprised;
        const double ft = u - 11.0;
        flyY_ = 0.5 * 500.0 * ft * ft * s;
        if (edge_ - flyY_ + (kCanvasH - kFeetRow) * s < GetSystemMetrics(SM_YVIRTUALSCREEN)) {
            flyY_ = 0.0;
            Hide();
        }
        break;
    }

    case Duo::Bomb:
        if (u >= 9.9) {
            duoDetached_ = true;
            duoGone_ = true;
            if (lead) {
                duoProp_ = 5;
                duoBoom_ = u - 9.9;
                if (phase_ < 5) {
                    phase_ = 5;
                    for (int i = 0; i < 24; ++i) {
                        const double a = 2.0 * kPi * i / 24.0 + Rnd(-0.1, 0.1);
                        const double v = Rnd(30.0, 55.0);
                        const uint32_t col = i % 3 == 0 ? kWhite : (i % 3 == 1 ? kBang : kNeon);
                        Spawn(i % 2 ? '*' : 'p', mid - 1, kFeetRow - 12, std::cos(a) * v, std::sin(a) * v * 0.7 - 10.0, 0.9,
                              col, 40.0);
                    }
                }
            }
            if (u >= 12.4) {
                Hide();
            }
            break;
        }
        if (lead) {
            duoProp_ = 2;
            duoLevel_ = std::min(9, static_cast<int>(u / 0.8));
            if (u >= 9.0) {
                duoFlame_ = 1 + static_cast<int>(u / 0.05) % 2;
            }
            timerA_ -= dt;
            if (timerA_ <= 0.0) {
                timerA_ = u >= 9.0 ? 0.1 : 0.45;
                Spawn('p', mid + RndI(-10, 14), kFeetRow - 27, Rnd(-2.0, 2.0), -6.0, 1.2, kNeon, 0.0, 0.7);
            }
            if (phase_ == 0) {
                phase_ = 1;
                Puff(mid, kFeetRow - 12, 8, kWhite);
            }
        }
        if (u < 6.5) {
            if (lead || u < 2.5) {
                pose_.tool = Tool::Wrench;
                pose_.toolSide = d;
                pose_.lookY = 1;
                const int k = static_cast<int>((u + (lead ? 0.0 : 0.15)) / 0.3);
                const bool up = k % 2 == 0;
                nearClaw = up ? Claw::High : Claw::Up;
                if (!up && counter_ != k + 1) {
                    counter_ = k + 1;
                    Spawn('*', kCrabX + 8 + d * 11, kCrabY - 3, d * Rnd(2.0, 8.0), Rnd(-10.0, -4.0), 0.35, kBang);
                }
                if (lead && u > 3.0) {
                    pose_.eyes = Eyes::Surprised;
                    timerB_ -= dt;
                    if (timerB_ <= 0.0) {
                        timerB_ = 0.7;
                        Spawn('d', kCrabX + 8 - d * 7, kCrabY - 3, -d * 3.0, 6.0, 0.6, kDrop);
                    }
                }
            } else {
                pose_.tool = Tool::Mug;
                pose_.toolSide = -d;
                pose_.lookX = 0;
                pose_.eyes = Eyes::Happy;
                if (u > 2.8) {
                    speech_ = kFine;
                    speechChars_ = static_cast<int>((u - 2.8) / 0.08);
                }
                if (u > 4.8 && u < 5.6) {
                    farClaw = Claw::Up;
                    pose_.eyes = Eyes::Closed;
                }
            }
            break;
        }
        pose_.lookY = 1;
        if (!lead) {
            pose_.tool = Tool::Mug;
            pose_.toolSide = -d;
        }
        if (u < 8.2) {
            pose_.eyes = Eyes::Surprised;
            if (actFlag_ == 0) {
                actFlag_ = 1;
                Spawn('!', kCrabX + 6, kCrabY - 9, 0.0, -8.0, 0.8, kBang);
            }
            break;
        }
        if (u >= 9.0) {
            pose_.eyes = Eyes::Surprised;
            pose_.lookY = 1;
            shake_ = (static_cast<int>(u / 0.06) % 2) ? 1 : -1;
            if (phase_ < 4) {
                phase_ = 4;
                Spawn('!', kCrabX + 6, kCrabY - 9, 0.0, -8.0, 0.8, kBang);
            }
            break;
        }
        pose_.eyes = Eyes::Closed;
        farClaw = Claw::Up;
        if (lead) {
            nearClaw = Claw::Up;
        } else {
            speech_ = kFine;
        }
        break;

    case Duo::Toast:
        if (u < 4.6) {
            pose_.tool = Tool::Mug;
            pose_.toolSide = d;
        }
        if (u < 0.6) {
            nearClaw = Claw::Mid;
        } else if (u < 1.2) {
            nearClaw = Claw::Up;
        } else if (u < 1.8) {
            nearClaw = Claw::High;
            pose_.eyes = Eyes::Happy;
            if (u >= 1.5 && phase_ == 0) {
                phase_ = 1;
                if (lead) {
                    Spawn('*', mid - 1, kCrabY - 6, 0.0, -10.0, 0.5, kBang);
                    for (int i = 0; i < 4; ++i) {
                        Spawn('p', mid + RndI(-2, 2), kCrabY - 3, Rnd(-12.0, 12.0), Rnd(-14.0, -6.0), 0.6, kWhite, 40.0);
                    }
                }
            }
        } else if (u < 3.6) {
            nearClaw = Claw::Up;
            pose_.lookY = -1;
            pose_.eyes = std::fmod(u, 0.8) < 0.5 ? Eyes::Closed : Eyes::Happy;
        } else {
            pose_.eyes = Eyes::Happy;
            if (actFlag_ == 0) {
                actFlag_ = 1;
                hopV_ = 30.0;
                Spawn('h', kCrabX + 5, kCrabY - 8, 0.0, -9.0, 1.2, kHeart);
            }
        }
        break;

    case Duo::Scheme: {
        pose_.eyes = Eyes::Sly;
        const bool rub = static_cast<int>(u / 0.1) % 2 == 0;
        const bool whisperMine = (u < 2.0 && lead) || (u >= 4.0 && u < 5.5 && !lead);
        const bool whisperOther = (u < 2.0 && !lead) || (u >= 4.0 && u < 5.5 && lead);
        if (whisperMine) {
            const double v = u < 2.0 ? u : u - 4.0;
            if (v > 0.2 && v < 1.4) {
                speech_ = kDots;
                speechChars_ = std::min(3, 1 + static_cast<int>((v - 0.2) / 0.3));
            }
            nearClaw = Claw::Up;
        } else if (whisperOther) {
            pose_.body = std::fmod(u, 0.6) < 0.15 ? Body::Crouch : Body::Normal;
        } else if (u < 4.0) {
            nearClaw = rub ? Claw::Mid : Claw::Up;
            farClaw = rub ? Claw::Up : Claw::Mid;
            pose_.lookX = (static_cast<int>(u / 0.6) % 2) ? -d : d;
        } else {
            pose_.lookX = 0;
            pose_.lookY = 1;
            nearClaw = rub ? Claw::Mid : Claw::Up;
            farClaw = rub ? Claw::Up : Claw::Mid;
            pose_.body = std::fmod(u, 0.3) < 0.15 ? Body::Crouch : Body::Normal;
            if (phase_ == 0) {
                phase_ = 1;
                Spawn('!', kCrabX + 6, kCrabY - 9, 0.0, -7.0, 0.8, kBang);
            }
        }
        break;
    }

    case Duo::Saber: {
        pose_.tool = Tool::Saber;
        pose_.toolSide = d;
        pose_.saberColor = lead ? kSaberBlue : kSaberRed;
        nearClaw = Claw::Up;
        if (u < 0.6) {
            pose_.saberLen = static_cast<int>(8.0 * u / 0.6);
            break;
        }
        pose_.saberLen = 8;
        if (u < 1.2) {
            break;
        }
        if (u < 6.2) {
            const double c = std::fmod(u - 1.2, 1.0);
            const int k = static_cast<int>((u - 1.2) / 1.0);
            if (c < 0.3) {
                nearClaw = Claw::High;
            } else if (c < 0.55) {
                pose_.saberAngle = 1;
                relX_ = duoTo_ + d * 3.0 * s;
                if (counter_ != k + 1) {
                    counter_ = k + 1;
                    shake_ = -d;
                    if (lead) {
                        for (int i = 0; i < 5; ++i) {
                            Spawn(i % 2 ? '*' : 'p', mid - 1, kCrabY - 9, Rnd(-14.0, 14.0), Rnd(-14.0, -2.0), 0.4,
                                  i % 2 ? kBang : kWhite);
                        }
                    }
                }
            } else {
                nearClaw = Claw::Mid;
                pose_.saberAngle = (k % 2 == 0) == lead ? 2 : 0;
            }
            break;
        }
        if (u < 7.0) {
            nearClaw = Claw::High;
            pose_.eyes = Eyes::Happy;
            break;
        }
        pose_.saberLen = std::max(0, 8 - static_cast<int>((u - 7.0) / 0.06));
        pose_.eyes = Eyes::Happy;
        if (u > 7.4) {
            pose_.body = Body::Crouch;
        }
        break;
    }

    case Duo::Boost:
        if (lead) {
            if (u < 1.5) {
                pose_.body = Body::Crouch;
                nearClaw = Claw::Up;
                farClaw = Claw::Up;
                if (u > 0.8) {
                    pose_.lookX = 0;
                    pose_.lookY = -1;
                }
            } else if (u < 2.4) {
                pose_.eyes = Eyes::Closed;
                nearClaw = Claw::High;
                farClaw = Claw::High;
                shake_ = (static_cast<int>(u / 0.07) % 2) ? 1 : 0;
                if (actFlag_ == 0) {
                    actFlag_ = 1;
                    Spawn('d', kCrabX + 14, kCrabY - 2, 3.0, 6.0, 0.6, kDrop);
                }
            } else {
                duoDetached_ = true;
                pose_.lookY = -1;
                pose_.eyes = Eyes::Happy;
                if (phase_ == 0) {
                    phase_ = 1;
                    hopV_ = 25.0;
                }
                if (u > 3.0) {
                    nearClaw = (static_cast<int>(u / 0.18) % 2) ? Claw::High : Claw::Up;
                }
                if (u > 3.2 && actFlag_ == 1) {
                    actFlag_ = 2;
                    Spawn('h', kCrabX + 5, kCrabY - 8, 0.0, -9.0, 1.2, kHeart);
                }
            }
            break;
        }
        if (u < 0.8) {
            timerB_ = duoLive_;
            pose_.lookX = 0;
            pose_.lookY = -1;
            if (phase_ == 0 && u > 0.2) {
                phase_ = 1;
                Spawn('!', kCrabX + 6, kCrabY - 9, 0.0, -7.0, 0.8, kBang);
            }
            break;
        }
        if (u < 1.5) {
            const double k = (u - 0.8) / 0.7;
            relX_ = duoTo_ + d * timerB_ * s * Smooth(k);
            lift_ = static_cast<int>(std::lround(9.0 * Smooth(k) + 6.0 * std::sin(kPi * k)));
            pose_.legs = Legs::Spread;
            nearClaw = Claw::High;
            farClaw = Claw::High;
            break;
        }
        relX_ = duoTo_ + d * timerB_ * s;
        if (u < 2.4) {
            lift_ = u < 1.6 ? 9 : 10;
            nearClaw = (static_cast<int>(u / 0.2) % 2) ? Claw::High : Claw::Up;
            farClaw = nearClaw == Claw::High ? Claw::Up : Claw::High;
            pose_.lookX = 0;
            pose_.lookY = -1;
            pose_.eyes = Eyes::Happy;
            break;
        }
        duoDetached_ = true;
        footX_ = surfRect_.left + relX_;
        footY_ = edge_ - 10.0 * s;
        hop_ = 0.0;
        hopV_ = 0.0;
        StartFall(0.0, -std::sqrt(2.0 * 600.0 * s * std::max(20.0 * s, footY_ - boostTop_ + 14.0 * s)));
        break;

    case Duo::Dance: {
        const int beat = static_cast<int>(u / 0.3);
        const bool even = beat % 2 == 0;
        if (u < 6.4) {
            pose_.body = even ? Body::Crouch : Body::Normal;
            shake_ = even ? d : -d;
            nearClaw = even ? Claw::High : Claw::Mid;
            farClaw = even ? Claw::Mid : Claw::High;
            pose_.legs = even ? Legs::LiftLeft : Legs::LiftRight;
            pose_.eyes = (beat / 2) % 2 ? Eyes::Happy : Eyes::Open;
            if (beat >= 12 && beat < 16) {
                pose_.lookX = even ? d : -d;
            }
            if (lead) {
                timerA_ -= dt;
                if (timerA_ <= 0.0) {
                    timerA_ = 0.5;
                    Spawn('n', mid + RndI(-4, 2), kCrabY - 6, Rnd(-6.0, 6.0), -12.0, 1.2, kNote);
                }
            }
        } else {
            pose_.eyes = Eyes::Happy;
            nearClaw = Claw::High;
            farClaw = Claw::Up;
            if (phase_ == 0) {
                phase_ = 1;
                hopV_ = 35.0;
                if (lead) {
                    Spawn('h', mid - 2, kCrabY - 9, 0.0, -9.0, 1.2, kHeart);
                }
            }
        }
        break;
    }

    case Duo::Pray:
        if (u >= 0.3 && u < 8.6) {
            pose_.robe = true;
        }
        if (lead && u >= 0.3 && u < 8.6) {
            duoProp_ = 3;
            duoLevel_ = static_cast<int>(std::clamp(40.0 + 40.0 * (u - 1.5), 40.0, 255.0));
        }
        if (phase_ == 0 && u >= 0.2) {
            phase_ = 1;
            Puff(kCrabX + 8, kCrabY + 3, 6, kChant);
            if (lead) {
                Puff(mid, kFeetRow - 4, 6, kWhite);
            }
        } else if (phase_ == 1 && u >= 8.6) {
            phase_ = 2;
            Puff(kCrabX + 8, kCrabY + 3, 6, kChant);
            if (lead) {
                Puff(mid, kFeetRow - 4, 6, kWhite);
            }
        }
        if (u < 1.5) {
            break;
        }
        if (u < 6.5) {
            const double c = std::fmod(u - 1.5, 1.2);
            pose_.eyes = Eyes::Closed;
            if (c < 0.6) {
                nearClaw = Claw::High;
                farClaw = Claw::High;
                pose_.lookY = -1;
            } else {
                pose_.body = Body::Crouch;
                nearClaw = Claw::Down;
                farClaw = Claw::Down;
                pose_.lookY = 1;
            }
            if (lead) {
                timerA_ -= dt;
                if (timerA_ <= 0.0) {
                    timerA_ = 0.6;
                    Spawn('n', mid + RndI(-6, 4), kFeetRow - 12, Rnd(-4.0, 4.0), -9.0, 1.4, kChant, 0.0, 0.9);
                }
            }
            break;
        }
        if (u < 7.3) {
            pose_.eyes = Eyes::Surprised;
            nearClaw = Claw::High;
            farClaw = Claw::High;
            pose_.lookY = -1;
            if (lead && actFlag_ == 0) {
                actFlag_ = 1;
                for (int i = 0; i < 12; ++i) {
                    const double a = 2.0 * kPi * i / 12.0;
                    Spawn('s', mid - 1, kFeetRow - 20, std::cos(a) * 20.0, std::sin(a) * 14.0, 0.8, kNote);
                }
            }
            break;
        }
        pose_.eyes = Eyes::Happy;
        if (u > 7.6 && u < 8.2) {
            pose_.body = Body::Crouch;
        }
        break;

    case Duo::HighFive: {
        if (u < 0.5) {
            pose_.eyes = Eyes::Happy;
            nearClaw = Claw::Up;
            break;
        }
        if (u < 0.75) {
            pose_.body = Body::Crouch;
            pose_.lookY = -1;
            nearClaw = Claw::Mid;
            farClaw = Claw::Mid;
            break;
        }
        if (phase_ == 0) {
            phase_ = 1;
            hopV_ = 64.0;
            Puff(kCrabX + 8, kFeetRow - 1, 4, kWhite);
        }
        const double air = u - 0.75;
        if (air < 0.8) {
            const double lean = air < 0.4 ? Smooth(air / 0.4) : 1.0 - Smooth((air - 0.4) / 0.4);
            relX_ = duoTo_ + d * 4.0 * s * lean;
            pose_.legs = Legs::Spread;
            pose_.eyes = Eyes::Happy;
            pose_.lookY = -1;
            nearClaw = Claw::High;
            farClaw = air < 0.4 ? Claw::Up : Claw::Mid;
            if (air >= 0.4 && actFlag_ == 0) {
                actFlag_ = 1;
                if (lead) {
                    const double cy = kCrabY - hop_ - 1.0;
                    Spawn('*', mid - 1, cy - 2, 0.0, -6.0, 0.5, kBang);
                    for (int i = 0; i < 8; ++i) {
                        const double a = 2.0 * kPi * i / 8.0;
                        Spawn(i % 2 ? 's' : 'p', mid - 1, cy, std::cos(a) * 22.0, std::sin(a) * 15.0, 0.6,
                              i % 2 ? kBang : kWhite);
                    }
                }
            }
            if (air >= 0.4 && air < 0.5) {
                shake_ = -d;
            }
            break;
        }
        pose_.eyes = Eyes::Happy;
        if (actFlag_ == 1) {
            actFlag_ = 2;
            Puff(kCrabX + 8, kFeetRow - 1, 5, kWhite);
        }
        if (air < 1.05) {
            pose_.body = Body::Crouch;
            break;
        }
        nearClaw = Claw::Up;
        farClaw = Claw::Up;
        if (phase_ == 1) {
            phase_ = 2;
            hopV_ = 28.0;
            if (lead) {
                Spawn('h', mid - 2, kCrabY - 9, 0.0, -9.0, 1.2, kHeart);
            }
        }
        break;
    }
    default:
        if (IsTrio()) {
            StepTrio(u, dt);
        } else {
            StepDuoMore(u, dt);
        }
        break;
    }
}

void Mate::RenderDuo(int ox, int oy, bool front)
{
    const int frame = static_cast<int>(clock_ / 0.05);
    const int mid = MidX();
    if (!front) {
        if (signDrop_ >= 0) {
            canvas_.DrawSign(kCrabX + 8 - duoSide_ * 14, kFeetRow - 1 - signDrop_);
        }
        switch (duoProp_) {
        case 1: canvas_.DrawPot(mid, kFeetRow - 1, frame); break;
        case 3: canvas_.DrawAltar(mid, kFeetRow - 1, frame, duoLevel_); break;
        default: break;
        }
        return;
    }
    if (duoBalls_) {
        const double u = actT_ - duoApproach_;
        const double pl = kCrabX + 8 + duoSide_ * 7.0;
        const double pf = kCrabX + 8 + duoSide_ * (duoLive_ - 7.0);
        for (int k = 0; k < 3; ++k) {
            const double p = std::fmod(u * 0.55 + k / 3.0, 1.0);
            double x = 0.0;
            double y = 0.0;
            if (p < 0.5) {
                const double q = p / 0.5;
                x = Lerp(pl, pf, q);
                y = kCrabY + 1 - 14.0 * std::sin(kPi * q);
            } else {
                const double q = (p - 0.5) / 0.5;
                x = Lerp(pf, pl, q);
                y = kCrabY + 1 - 6.0 * std::sin(kPi * q);
            }
            canvas_.DrawGlyph('t', static_cast<int>(std::lround(x)) - 1, static_cast<int>(std::lround(y)) - 1, kBalls[k], 255);
        }
    }
    if (ownProp_ > 0) {
        canvas_.DrawDrums(kCrabX + 8, kFeetRow - 1, ownProp_ - 1);
    }
    if (bugIcon_) {
        canvas_.DrawGlyph(bugIcon_, ox + 6, oy - 9, bugColor_, 255);
    }
    if (rpsSign_ >= 0) {
        canvas_.DrawSignBubble(ox + 8, oy - 1, rpsSign_);
    }
    if (speech_) {
        canvas_.DrawSpeech(ox + 8, oy - (duo_ == Duo::Bomb ? 17 : 1), speech_, speechChars_);
    }
}

void Mate::HideProp()
{
    propTop_ = false;
    if (propShown_) {
        ShowWindow(prop_, SW_HIDE);
        propShown_ = false;
    }
}

void Mate::RenderProp(POINT crabOrigin)
{
    if (!prop_ || (duoProp_ != 2 && duoProp_ != 4 && duoProp_ != 5 && duoProp_ != 6 && !duoBig_)) {
        HideProp();
        return;
    }
    if (propScale_ != scale_ || !propDc_) {
        propScale_ = scale_;
        propCanvas_.Resize(kPropW, kPropH, scale_);
        if (!propDc_) {
            propDc_ = CreateCompatibleDC(nullptr);
        } else {
            SelectObject(propDc_, propOldBmp_);
            DeleteObject(propDib_);
        }
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = propCanvas_.PixelWidth();
        bi.bmiHeader.biHeight = -propCanvas_.PixelHeight();
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        propDib_ = CreateDIBSection(propDc_, &bi, DIB_RGB_COLORS, &propBits_, nullptr, 0);
        propOldBmp_ = SelectObject(propDc_, propDib_);
    }
    if (!propBits_) {
        return;
    }
    const int frame = static_cast<int>(clock_ / 0.05);
    if (duoProp_ == 6) {
        propCanvas_.Clear();
        propCanvas_.DrawPortal(kPropCX, kPropBottom, portalFarOpen_, portalFarKind_, frame);
        const int w = propCanvas_.PixelWidth();
        const int h = propCanvas_.PixelHeight();
        std::memcpy(propBits_, propCanvas_.Data(), static_cast<size_t>(w) * h * 4);
        SIZE size{w, h};
        POINT src{0, 0};
        POINT dst{static_cast<LONG>(std::lround(portalFarX_)) - kPropCX * scale_,
                  static_cast<LONG>(std::lround(portalFarY_)) - kPropBottom * scale_};
        BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        UpdateLayeredWindow(prop_, nullptr, &dst, &size, propDc_, &src, 0, &bf, ULW_ALPHA);
        if (!propTop_) {
            SetWindowPos(prop_, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
            propTop_ = true;
        }
        if (!propShown_) {
            ShowWindow(prop_, SW_SHOWNA);
            propShown_ = true;
        }
        return;
    }
    propTop_ = false;
    const int dx = kPropCX - MidX();
    const int dy = kPropBottom - (kFeetRow - 1);
    propCanvas_.Clear();
    if (duoBig_) {
        DrawDuoBig(propCanvas_, dx, dy, frame);
    } else if (duoProp_ == 5) {
        propCanvas_.DrawExplosion(kPropCX + 3, kPropBottom, duoBoom_);
    } else if (duoProp_ == 2) {
        const int rattle = duoFlame_ == 0 ? 0 : (duoFlame_ == 1 ? -1 : 1);
        propCanvas_.DrawBomb(kPropCX + rattle, kPropBottom, frame, duoLevel_);
        if (duoFlame_ > 0) {
            propCanvas_.DrawGlyph('!', kPropCX + 2, kPropBottom - 34, 0xFF4A4A, duoFlame_ == 1 ? 255 : 120);
        }
    } else {
        propCanvas_.DrawBigRocket(kPropCX, kPropBottom, duoLevel_, duoFlame_);
        if (duoCount_ > 0) {
            propCanvas_.DrawGlyph(static_cast<char>('0' + duoCount_), kPropCX - 1, kPropBottom - 62, kWhite, 255);
        }
    }
    for (const Particle& p : particles_) {
        const int x = static_cast<int>(std::lround(p.x));
        const int y = static_cast<int>(std::lround(p.y));
        if (x >= 0 && y >= 0 && x + 4 <= kCanvasW && y + 5 <= kCanvasH) {
            continue;
        }
        const int alpha = static_cast<int>(255.0 * std::min(1.0, p.life / 0.35) * p.alpha);
        propCanvas_.DrawGlyph(p.ch, x + dx, y + dy, p.color, alpha);
    }
    const int w = propCanvas_.PixelWidth();
    const int h = propCanvas_.PixelHeight();
    std::memcpy(propBits_, propCanvas_.Data(), static_cast<size_t>(w) * h * 4);
    SIZE size{w, h};
    POINT src{0, 0};
    POINT dst{crabOrigin.x - dx * scale_, crabOrigin.y - dy * scale_};
    BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(prop_, nullptr, &dst, &size, propDc_, &src, 0, &bf, ULW_ALPHA);

    HWND lower = crab_;
    int left = (peer_ ? 1 : 0) + (peer2_ ? 1 : 0);
    for (HWND hw = GetWindow(crab_, GW_HWNDNEXT); hw && left > 0; hw = GetWindow(hw, GW_HWNDNEXT)) {
        if (hw == peer_ || hw == peer2_) {
            lower = hw;
            --left;
        }
    }
    if (GetWindow(lower, GW_HWNDNEXT) != prop_) {
        SetWindowPos(prop_, lower, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    }
    if (!propShown_) {
        ShowWindow(prop_, SW_SHOWNA);
        propShown_ = true;
    }
}

namespace {

constexpr char kLgtm[] = "LGTM";
constexpr uint32_t kBugRed = 0xE23B3B;
constexpr uint32_t kCheckGreen = 0x5DBB4A;

double SeesawTilt(double u)
{
    if (u < 0.6) {
        return 0.0;
    }
    if (u < 5.0) {
        return 4.0 * std::sin(2.4 * (u - 0.6));
    }
    return u < 5.6 ? 4.0 : -4.0;
}

double PongArc(double q)
{
    if (q < 0.7) {
        const double r = q / 0.7;
        return 4.0 * r - 12.0 * std::sin(kPi * r);
    }
    const double r = (q - 0.7) / 0.3;
    return 4.0 * (1.0 - r) - 4.0 * std::sin(kPi * r);
}

double PongBallX(double v, double from, double to, double* y)
{
    const double t = 0.55;
    const int trip = static_cast<int>(v / t);
    if (trip < 12) {
        const double q = std::fmod(v, t) / t;
        const double a = trip % 2 == 0 ? from : to;
        const double b = trip % 2 == 0 ? to : from;
        *y = PongArc(q);
        return Lerp(a, b, q);
    }
    const double q = (v - 12 * t) / t;
    *y = q < 1.0 ? PongArc(q) : 70.0 * (q - 1.0) * (q - 1.0);
    return from + (to - from) * q;
}

double AntOffset(double u)
{
    if (u < 5.2) {
        return -999.0;
    }
    if (u < 6.6) {
        return 30.0 - 24.0 * (u - 5.2) / 1.4;
    }
    if (u < 6.9) {
        return 6.0;
    }
    return u < 8.6 ? 6.0 + 30.0 * (u - 6.9) / 1.7 : -999.0;
}

}

void Mate::StepDuoMore(double u, double dt)
{
    const double s = scale_;
    const int d = duoSide_;
    const bool lead = duoLead_;
    Claw& nearClaw = d > 0 ? pose_.right : pose_.left;
    Claw& farClaw = d > 0 ? pose_.left : pose_.right;
    const int nearX = kCrabX + (d > 0 ? 15 : 0);
    const int mid = MidX();
    const int line = lead ? d : -d;
    if (lead) {
        duoU_ = u;
    }
    auto typeKeys = [&](double period) {
        const int k = static_cast<int>(u / period);
        const bool down = std::fmod(u, period) < period * 0.6;
        pose_.keyboard = true;
        pose_.pressedKey = down ? (k % 2 == 0 ? 2 + (k * 3) % 6 : 8 + (k * 5) % 6) : -1;
        pose_.left = (k % 2 == 0 && down) ? Claw::Down : Claw::Mid;
        pose_.right = (k % 2 == 1 && down) ? Claw::Down : Claw::Mid;
        pose_.lookY = 1;
        if (down && counter_ != k && k % 3 == 0) {
            counter_ = k;
            Spawn(kCodeGlyphs[k % 9], kCrabX + 6 + k % 5, kCrabY - 6, Rnd(-4.0, 4.0), Rnd(-15.0, -9.0), 1.0, kCode);
        }
    };
    auto laugh = [&](double hop) {
        pose_.eyes = Eyes::Happy;
        if (phase_ < 9) {
            phase_ = 9;
            hopV_ = hop;
            if (lead) {
                Spawn('h', mid - 2, kCrabY - 9, 0.0, -9.0, 1.2, kHeart);
            }
        }
    };

    switch (duo_) {
    case Duo::Tug: {
        if (lead) {
            duoBig_ = true;
        }
        nearClaw = Claw::Mid;
        farClaw = Claw::Mid;
        if (u < 5.0) {
            const double r = 2.5 * std::sin(u * 2.1) * std::min(1.0, u / 0.8);
            relX_ = duoTo_ + line * r * s;
            const bool losing = lead ? r > 0.8 : r < -0.8;
            pose_.eyes = losing ? Eyes::Closed : Eyes::Open;
            pose_.legs = (static_cast<int>(u / 0.15) % 2) ? Legs::Spread : Legs::Stand;
            shake_ = (static_cast<int>(u / 0.08) % 2) ? -d : 0;
            break;
        }
        const double r0 = 2.5 * std::sin(5.0 * 2.1);
        if (u < 5.4) {
            relX_ = duoTo_ + line * (r0 - 6.0 * Smooth((u - 5.0) / 0.4)) * s;
            pose_.eyes = lead ? Eyes::Happy : Eyes::Surprised;
            break;
        }
        relX_ = duoTo_ + line * (r0 - 6.0) * s;
        if (lead) {
            nearClaw = (static_cast<int>(u / 0.2) % 2) ? Claw::High : Claw::Up;
            farClaw = nearClaw == Claw::High ? Claw::Up : Claw::High;
            laugh(35.0);
        } else {
            pose_.body = Body::Squash;
            pose_.eyes = Eyes::Dizzy;
            pose_.frame = static_cast<int>(u / 0.1);
            pose_.legs = Legs::Spread;
            nearClaw = Claw::Down;
            farClaw = Claw::Down;
            if (phase_ == 0) {
                phase_ = 1;
                Puff(kCrabX + 8, kFeetRow - 2, 5, kDust);
            }
        }
        break;
    }

    case Duo::Pong: {
        if (lead) {
            duoBig_ = true;
        }
        pose_.tool = Tool::Paddle;
        pose_.toolSide = d;
        nearClaw = Claw::Up;
        const double t = 0.55;
        const double v = u - 0.6;
        if (v < 0.0) {
            break;
        }
        const int trip = static_cast<int>(v / t);
        const double q = std::fmod(v, t) / t;
        const bool mineStart = (trip % 2 == 0) == lead;
        const bool atMe = (mineStart && q < 0.15) || (!mineStart && q > 0.85);
        if (trip < 12 && atMe) {
            nearClaw = Claw::High;
        }
        if (trip >= 12) {
            if (lead) {
                if (v > 12 * t + 0.9) {
                    laugh(35.0);
                }
            } else {
                if (q > 0.8 || trip > 12) {
                    nearClaw = Claw::High;
                    pose_.eyes = Eyes::Surprised;
                }
                if (v > 12 * t + 0.8) {
                    pose_.lookX = -d;
                    if (phase_ == 0) {
                        phase_ = 1;
                        Spawn('?', kCrabX + 6, kCrabY - 9, 0.0, -6.0, 1.2, kWhite);
                    }
                }
            }
        }
        break;
    }

    case Duo::Rps: {
        const int a = ((duoSeed_ % 3) + 3) % 3;
        const int b = (a + 1 + (((duoSeed_ / 3) % 2) + 2) % 2) % 3;
        const int mine = lead ? a : b;
        const int other = lead ? b : a;
        const bool win = (mine - other + 3) % 3 == 1;
        if (u < 1.8) {
            const int k = static_cast<int>(u / 0.3);
            nearClaw = k % 2 ? Claw::Up : Claw::Mid;
            if (lead && k % 2 == 0 && counter_ != k + 1 && k < 6) {
                counter_ = k + 1;
                Spawn(static_cast<char>('1' + k / 2), mid - 1, kCrabY - 12, 0.0, -5.0, 0.5, kWhite);
            }
            break;
        }
        nearClaw = Claw::High;
        if (u < 4.8) {
            rpsSign_ = mine;
        }
        if (u < 2.6) {
            break;
        }
        if (win) {
            farClaw = Claw::High;
            laugh(35.0);
        } else {
            pose_.eyes = Eyes::Closed;
            pose_.body = Body::Crouch;
            pose_.lookY = 1;
            nearClaw = Claw::Down;
            farClaw = Claw::Down;
        }
        break;
    }

    case Duo::Selfie: {
        if (lead) {
            pose_.tool = Tool::Phone;
            pose_.toolSide = -d;
            farClaw = Claw::High;
        }
        if (u < 0.5) {
            break;
        }
        if (u < 2.0) {
            pose_.lookX = 0;
            pose_.lookY = -1;
            pose_.eyes = Eyes::Happy;
            if (!lead) {
                nearClaw = Claw::High;
                farClaw = Claw::High;
            }
            break;
        }
        if (u < 2.25) {
            pose_.eyes = Eyes::Closed;
            if (lead && phase_ == 0) {
                phase_ = 1;
                const int px = kCrabX + 8 - d * 10;
                for (int i = 0; i < 10; ++i) {
                    const double ang = 2.0 * kPi * i / 10.0;
                    Spawn(i % 2 ? '*' : 'p', px, kCrabY - 6, std::cos(ang) * 22.0, std::sin(ang) * 16.0, 0.4, kWhite);
                }
            }
            break;
        }
        if (u < 2.6) {
            pose_.eyes = Eyes::Surprised;
            break;
        }
        if (lead) {
            farClaw = Claw::Up;
            pose_.lookX = -d;
        } else {
            pose_.lookX = d;
            relX_ = duoTo_ + d * 2.0 * s;
        }
        pose_.lookY = 1;
        pose_.eyes = Eyes::Happy;
        if (u > 3.4 && actFlag_ == 0) {
            actFlag_ = 1;
            Spawn('h', kCrabX + 5, kCrabY - 9, 0.0, -9.0, 1.2, kHeart);
        }
        break;
    }

    case Duo::Pair:
        if (lead) {
            if (u < 2.5 || (u > 4.0 && u < 6.0)) {
                typeKeys(u > 4.0 ? 0.08 : 0.13);
            } else {
                pose_.keyboard = true;
                pose_.lookY = 1;
            }
            if (u >= 2.5 && u < 6.0) {
                bugIcon_ = 'g';
                bugColor_ = kBugRed;
            }
            if (u >= 3.4 && u < 4.0) {
                pose_.eyes = Eyes::Surprised;
                if (actFlag_ == 0) {
                    actFlag_ = 1;
                    Spawn('?', kCrabX + 11, kCrabY - 8, 0.0, -6.0, 1.0, kWhite);
                }
            }
            if (u >= 6.0) {
                pose_.eyes = Eyes::Happy;
                if (u < 8.6) {
                    bugIcon_ = 'v';
                    bugColor_ = kCheckGreen;
                }
            }
            break;
        }
        pose_.lookY = 1;
        if (u >= 2.5 && u < 3.6) {
            nearClaw = (static_cast<int>(u / 0.15) % 2) ? Claw::High : Claw::Up;
            pose_.eyes = Eyes::Surprised;
            if (actFlag_ == 0) {
                actFlag_ = 1;
                Spawn('!', kCrabX + 6, kCrabY - 9, 0.0, -8.0, 0.9, kBugRed);
            }
        } else if (u >= 6.0) {
            nearClaw = Claw::High;
            laugh(30.0);
        } else if (u >= 4.0) {
            pose_.mouth = std::fmod(u, 0.6) < 0.3;
            nearClaw = Claw::Up;
        }
        break;

    case Duo::Pillow: {
        if (u < 5.0) {
            pose_.tool = Tool::Pillow;
            pose_.toolSide = d;
            const int k = static_cast<int>(u / 0.5);
            const double c = std::fmod(u, 0.5);
            const bool mine = (k % 2 == 0) == lead;
            pose_.eyes = Eyes::Happy;
            if (mine) {
                nearClaw = c < 0.25 ? Claw::High : Claw::Mid;
                if (c >= 0.25 && counter_ != k + 1) {
                    counter_ = k + 1;
                    for (int i = 0; i < 3; ++i) {
                        Spawn('p', nearX + d * 7, kCrabY + RndI(-3, 2), Rnd(-8.0, 8.0) + d * 4.0, Rnd(-12.0, -4.0), 1.2,
                              i % 2 ? kWhite : kDust, 10.0);
                    }
                }
            } else {
                nearClaw = Claw::Up;
                if (c >= 0.25 && c < 0.4) {
                    pose_.eyes = Eyes::Closed;
                    shake_ = -d;
                }
            }
            break;
        }
        pose_.body = Body::Squash;
        pose_.legs = Legs::Spread;
        nearClaw = Claw::Down;
        farClaw = Claw::Down;
        pose_.eyes = Eyes::Happy;
        shake_ = (static_cast<int>(u / 0.1) % 2) ? 1 : 0;
        if (lead) {
            timerA_ -= dt;
            if (timerA_ <= 0.0) {
                timerA_ = 0.3;
                Spawn('p', mid + RndI(-10, 10), kCrabY - 14, Rnd(-3.0, 3.0), 5.0, 2.0, kWhite);
            }
        }
        break;
    }

    case Duo::Leapfrog: {
        const double g = DuoGap(static_cast<int>(duo_));
        const double start[4] = {0.4, 1.7, 3.0, 4.3};
        const int who[4] = {0, 1, 1, 0};
        const double from[4] = {0.0, 1.0, 3.0, 2.0};
        const double to[4] = {2.0, 3.0, 1.0, 0.0};
        double pos[2] = {0.0, 1.0};
        double jump[2] = {-1.0, -1.0};
        for (int i = 0; i < 4; ++i) {
            const double q = (u - start[i]) / 0.8;
            if (q >= 1.0) {
                pos[who[i]] = to[i];
            } else if (q >= 0.0) {
                pos[who[i]] = Lerp(from[i], to[i], Smooth(q));
                jump[who[i]] = q;
            }
        }
        const int me = lead ? 0 : 1;
        const int ot = 1 - me;
        relX_ = duoTo_ + line * (pos[me] - me) * g * s;
        if (std::abs(pos[ot] - pos[me]) > 0.05) {
            pose_.lookX = (pos[ot] > pos[me] ? 1 : -1) * line;
        }
        if (jump[me] >= 0.0) {
            lift_ = static_cast<int>(std::lround(13.0 * std::sin(kPi * jump[me])));
            pose_.legs = Legs::Spread;
            pose_.left = Claw::High;
            pose_.right = Claw::High;
            pose_.eyes = Eyes::Happy;
        } else if (jump[ot] >= 0.0) {
            pose_.body = Body::Crouch;
            pose_.eyes = Eyes::Closed;
        }
        if (u > 5.2) {
            laugh(30.0);
        }
        break;
    }

    case Duo::Mirror: {
        static const Claw moves[8][2] = {{Claw::High, Claw::Mid}, {Claw::Mid, Claw::High}, {Claw::High, Claw::High},
                                         {Claw::Up, Claw::Up},     {Claw::Mid, Claw::Mid},  {Claw::High, Claw::Down},
                                         {Claw::Down, Claw::High}, {Claw::Up, Claw::Mid}};
        const double v = u - (lead ? 0.0 : 0.3);
        const int k = v < 0.3 ? -1 : static_cast<int>((v - 0.3) / 0.6);
        if (k >= 0 && k < 8) {
            const bool wrong = !lead && k == 6;
            nearClaw = moves[k][wrong ? 1 : 0];
            farClaw = moves[k][wrong ? 0 : 1];
            if (k == 3) {
                pose_.body = Body::Crouch;
            }
            if (wrong) {
                pose_.eyes = Eyes::Sly;
            }
        }
        if (lead && u >= 4.5 && u < 5.2) {
            pose_.eyes = Eyes::Surprised;
            if (actFlag_ == 0) {
                actFlag_ = 1;
                Spawn('?', kCrabX + 6, kCrabY - 9, 0.0, -6.0, 1.0, kWhite);
            }
        }
        if (u >= 5.4) {
            laugh(30.0);
        }
        break;
    }

    case Duo::Picnic: {
        if (lead) {
            duoBig_ = true;
        }
        const double off = lead ? 0.0 : 0.5;
        int bitten = 0;
        bool chewing = false;
        for (double b : {1.2, 2.6, 4.0}) {
            if (u >= b + off) {
                ++bitten;
                chewing = chewing || u < b + off + 0.4;
            }
        }
        if (u < 5.0) {
            pose_.tool = Tool::Sandwich;
            pose_.toolSide = d;
            pose_.toolLift = bitten;
            nearClaw = chewing ? Claw::Up : Claw::Mid;
            pose_.mouth = chewing && std::fmod(u, 0.2) < 0.1;
            pose_.eyes = chewing ? Eyes::Happy : Eyes::Open;
            break;
        }
        const double ant = AntOffset(u);
        if (u >= 6.2 && u < 8.6 && ant > -900.0) {
            const double myPos = (lead ? -1.0 : 1.0) * DuoGap(static_cast<int>(duo_)) / 2.0;
            pose_.lookX = ant > myPos ? line : -line;
            pose_.lookY = 1;
            pose_.eyes = Eyes::Surprised;
            if (actFlag_ == 0) {
                actFlag_ = 1;
                Spawn('!', kCrabX + 6, kCrabY - 9, 0.0, -7.0, 0.8, kBang);
            }
            break;
        }
        if (u >= 8.6) {
            laugh(25.0);
            shake_ = (static_cast<int>(u / 0.1) % 2) ? 1 : 0;
        }
        break;
    }

    case Duo::Chess: {
        const int moves = (u >= 2.0 ? 1 : 0) + (u >= 4.0 ? 1 : 0) + (u >= 6.0 ? 1 : 0);
        if (lead) {
            duoBig_ = true;
            duoLevel_ = moves;
            duoFlame_ = u >= 7.2 ? 1 : 0;
        }
        pose_.lookY = 1;
        const bool myTurn = lead ? (u < 2.4 || (u >= 4.4 && u < 6.4)) : (u >= 2.4 && u < 4.4);
        const double moveAt = lead ? (u < 4.4 ? 2.0 : 6.0) : 4.0;
        if (u < 7.0 && myTurn) {
            if (u >= moveAt - 0.25 && u < moveAt + 0.2) {
                nearClaw = u < moveAt ? Claw::High : Claw::Mid;
            } else if (u < moveAt) {
                const double w0 = moveAt - 1.6;
                if (u > w0) {
                    speech_ = kDots;
                    speechChars_ = std::min(3, 1 + static_cast<int>((u - w0) / 0.3));
                }
                pose_.eyes = Eyes::Closed;
            }
            break;
        }
        if (u >= 7.0) {
            if (lead) {
                pose_.eyes = u >= 7.2 ? Eyes::Surprised : Eyes::Open;
                if (u >= 7.2 && actFlag_ == 0) {
                    actFlag_ = 1;
                    for (int i = 0; i < 10; ++i) {
                        Spawn('p', mid + RndI(-6, 5), kFeetRow - 10, Rnd(-18.0, 18.0), Rnd(-30.0, -15.0), 1.2,
                              i % 2 ? kWhite : 0x2A2A2A, 60.0);
                    }
                    Spawn('!', kCrabX + 6, kCrabY - 9, 0.0, -7.0, 0.8, kBang);
                }
            } else {
                pose_.eyes = Eyes::Sly;
                nearClaw = u < 7.5 ? Claw::High : Claw::Up;
            }
        }
        break;
    }

    case Duo::Seesaw: {
        if (lead) {
            duoBig_ = true;
        }
        const double tilt = SeesawTilt(u);
        if (u < 0.6) {
            lift_ = static_cast<int>(std::lround(7.0 * Smooth(u / 0.6)));
            pose_.legs = Legs::Spread;
            break;
        }
        if (!lead && u >= 5.6) {
            duoDetached_ = true;
            const double ft = u - 5.6;
            lift_ = 11;
            flyY_ = (0.5 * 500.0 * ft * ft + 160.0 * ft) * s;
            pose_.eyes = Eyes::Surprised;
            pose_.left = Claw::High;
            pose_.right = Claw::High;
            pose_.legs = Legs::Spread;
            if (edge_ - flyY_ + (kCanvasH - kFeetRow) * s < GetSystemMetrics(SM_YVIRTUALSCREEN)) {
                flyY_ = 0.0;
                Hide();
            }
            break;
        }
        lift_ = static_cast<int>(std::lround(7.0 + (lead ? tilt : -tilt)));
        pose_.eyes = Eyes::Happy;
        if (u < 5.0) {
            const bool up = (lead ? tilt : -tilt) > 1.5;
            pose_.left = up ? Claw::High : Claw::Mid;
            pose_.right = up ? Claw::High : Claw::Mid;
            break;
        }
        if (lead) {
            if (phase_ == 0) {
                phase_ = 1;
                hopV_ = 50.0;
            }
            if (u >= 5.6) {
                duoDetached_ = true;
                pose_.lookY = -1;
                pose_.eyes = u < 7.0 ? Eyes::Surprised : Eyes::Happy;
                if (actFlag_ == 0) {
                    actFlag_ = 1;
                    Puff(kCrabX + 8, kFeetRow - 7, 5, kDust);
                    Spawn('!', kCrabX + 6, kCrabY - 20, 0.0, -7.0, 0.9, kBang);
                }
            }
        } else {
            pose_.eyes = Eyes::Surprised;
        }
        break;
    }

    case Duo::Deploy:
        if (lead) {
            duoBig_ = true;
            duoLevel_ = u >= 1.5 ? 1 : 0;
            duoFlame_ = u >= 2.2 ? 1 + static_cast<int>(u / 0.05) : 0;
            if (u < 0.8) {
                pose_.lookY = 1;
                pose_.eyes = Eyes::Sly;
                break;
            }
            if (u < 1.8) {
                pose_.lookY = 1;
                nearClaw = u < 1.4 ? Claw::High : Claw::Down;
                pose_.eyes = Eyes::Happy;
                break;
            }
            if (u < 2.2) {
                pose_.eyes = Eyes::Happy;
                break;
            }
            if (u < 7.4) {
                pose_.eyes = Eyes::Surprised;
                shake_ = (static_cast<int>(u / 0.06) % 2) ? 1 : -1;
                pose_.lookX = (static_cast<int>(u / 0.25) % 2) ? d : -d;
                nearClaw = (static_cast<int>(u / 0.15) % 2) ? Claw::High : Claw::Up;
                farClaw = nearClaw == Claw::High ? Claw::Up : Claw::High;
                if (actFlag_ == 0) {
                    actFlag_ = 1;
                    Spawn('!', kCrabX + 6, kCrabY - 9, 0.0, -8.0, 0.9, kBugRed);
                }
                timerA_ -= dt;
                if (timerA_ <= 0.0) {
                    timerA_ = 0.12;
                    Spawn(Rnd() < 0.5 ? 'p' : 't', mid + RndI(-3, 3), kFeetRow - 12, Rnd(-5.0, 5.0), Rnd(-14.0, -6.0), 1.4,
                          kSmoke, 0.0, 0.8);
                    if (Rnd() < 0.3) {
                        Spawn('*', mid + RndI(-4, 4), kFeetRow - 10, Rnd(-12.0, 12.0), Rnd(-14.0, -4.0), 0.4, kBang);
                    }
                }
                break;
            }
            pose_.body = Body::Squash;
            pose_.eyes = Eyes::Dizzy;
            pose_.frame = static_cast<int>(u / 0.1);
            break;
        }
        pose_.tool = Tool::Mug;
        pose_.toolSide = -d;
        pose_.lookX = 0;
        pose_.eyes = Eyes::Closed;
        if (std::fmod(u, 1.6) > 1.1) {
            farClaw = Claw::Up;
        }
        if (u > 4.6 && u < 6.0) {
            speech_ = kDots;
            speechChars_ = std::min(3, 1 + static_cast<int>((u - 4.6) / 0.3));
        }
        break;

    default:
        break;
    }
}

void Mate::StepTrio(double u, double dt)
{
    const int slot = duoSlot_;
    const bool lead = duoLead_;
    const int toward = slot == 0 ? 0 : -slot;
    Claw& inClaw = toward >= 0 ? pose_.right : pose_.left;
    const int mid = MidX();
    if (lead) {
        duoU_ = u;
    }
    auto typeKeys = [&](double period) {
        const int k = static_cast<int>(u / period);
        const bool down = std::fmod(u, period) < period * 0.6;
        pose_.keyboard = true;
        pose_.pressedKey = down ? (k % 2 == 0 ? 2 + (k * 3) % 6 : 8 + (k * 5) % 6) : -1;
        pose_.left = (k % 2 == 0 && down) ? Claw::Down : Claw::Mid;
        pose_.right = (k % 2 == 1 && down) ? Claw::Down : Claw::Mid;
        pose_.lookY = 1;
        if (down && counter_ != k && k % 3 == 0) {
            counter_ = k;
            Spawn(kCodeGlyphs[k % 9], kCrabX + 6 + k % 5, kCrabY - 6, Rnd(-4.0, 4.0), Rnd(-15.0, -9.0), 1.0, kCode);
        }
    };
    auto laughAll = [&](double hop) {
        pose_.eyes = Eyes::Happy;
        if (phase_ < 9) {
            phase_ = 9;
            hopV_ = hop;
            if (lead) {
                Spawn('h', kCrabX + 5, kCrabY - 9, 0.0, -9.0, 1.2, kHeart);
            }
        }
    };
    pose_.lookX = toward;

    switch (duo_) {
    case Duo::Pyramid:
        if (slot == 0) {
            if (u < 0.7) {
                lift_ = static_cast<int>(std::lround(10.0 * Smooth(u / 0.7) + 5.0 * std::sin(kPi * u / 0.7)));
                pose_.legs = Legs::Spread;
                pose_.left = Claw::High;
                pose_.right = Claw::High;
                break;
            }
            if (u < 3.6) {
                lift_ = 10;
                pose_.eyes = Eyes::Happy;
                const bool a = static_cast<int>(u / 0.25) % 2 == 0;
                pose_.left = a ? Claw::High : Claw::Up;
                pose_.right = a ? Claw::Up : Claw::High;
                if (phase_ == 0) {
                    phase_ = 1;
                    Spawn('h', kCrabX + 5, kCrabY - 19, 0.0, -9.0, 1.2, kHeart);
                }
                break;
            }
            if (u < 5.0) {
                lift_ = 10;
                shake_ = (static_cast<int>(u / (u < 4.3 ? 0.12 : 0.06)) % 2) ? 1 : -1;
                pose_.eyes = Eyes::Surprised;
                pose_.left = Claw::High;
                pose_.right = Claw::High;
                break;
            }
            if (u < 5.35) {
                lift_ = static_cast<int>(std::lround(10.0 * (1.0 - Smooth((u - 5.0) / 0.35))));
                pose_.eyes = Eyes::Surprised;
                pose_.legs = Legs::Spread;
                break;
            }
        } else {
            if (u < 0.7) {
                if (u > 0.3) {
                    pose_.body = Body::Crouch;
                }
                break;
            }
            if (u < 3.6) {
                pose_.eyes = Eyes::Closed;
                pose_.left = Claw::High;
                pose_.right = Claw::High;
                shake_ = (static_cast<int>(u / 0.5) % 2) ? 0 : toward;
                break;
            }
            if (u < 5.35) {
                pose_.eyes = Eyes::Surprised;
                pose_.left = Claw::High;
                pose_.right = Claw::High;
                shake_ = (static_cast<int>(u / 0.08) % 2) ? 1 : -1;
                break;
            }
        }
        if (phase_ < 2) {
            phase_ = 2;
            Puff(kCrabX + 8, kFeetRow - 2, 6, kDust);
        }
        if (u < 7.0) {
            pose_.body = Body::Squash;
            pose_.eyes = Eyes::Dizzy;
            pose_.frame = static_cast<int>(u / 0.1);
            pose_.legs = Legs::Spread;
            break;
        }
        laughAll(25.0);
        shake_ = (static_cast<int>(u / 0.1) % 2) ? 1 : 0;
        break;

    case Duo::Band: {
        const double beat = 0.4;
        const int b = static_cast<int>(u / beat);
        const bool on = std::fmod(u, beat) < 0.12;
        pose_.lookX = 0;
        if (u >= 7.6) {
            pose_.left = Claw::High;
            pose_.right = Claw::High;
            laughAll(35.0);
            break;
        }
        if (on && b % 2 == 0) {
            pose_.body = Body::Crouch;
        }
        if (slot == -1) {
            pose_.tool = Tool::Guitar;
            pose_.toolSide = 1;
            pose_.toolLift = on ? 1 : 0;
            pose_.right = on ? Claw::Down : Claw::Mid;
            pose_.left = Claw::Up;
            pose_.eyes = Eyes::Happy;
        } else if (slot == 0) {
            ownProp_ = 1 + (on ? (b % 2 ? 1 : 2) : 0);
            pose_.left = (on && b % 2) ? Claw::High : Claw::Mid;
            pose_.right = (on && b % 2 == 0) ? Claw::High : Claw::Mid;
            pose_.eyes = Eyes::Closed;
        } else {
            pose_.tool = Tool::Mic;
            pose_.toolSide = -1;
            pose_.left = Claw::Up;
            pose_.mouth = static_cast<int>(u / 0.2) % 2 == 0;
            pose_.eyes = Eyes::Closed;
            pose_.lookY = -1;
        }
        if (slot != 0) {
            timerA_ -= dt;
            if (timerA_ <= 0.0) {
                timerA_ = Rnd(0.4, 0.8);
                Spawn('n', kCrabX + RndI(0, 12), kCrabY - 4, Rnd(-6.0, 6.0), -12.0, 1.2, kNote);
            }
        }
        break;
    }

    case Duo::Standup: {
        if (lead) {
            duoBig_ = true;
            duoLevel_ = u >= 6.3 ? 4 : 3;
        }
        const double w0[3] = {0.5, 2.3, 4.1};
        int speaker = -2;
        for (int i = 0; i < 3; ++i) {
            if (u >= w0[i] && u < w0[i] + 1.6) {
                speaker = i - 1;
            }
        }
        if (speaker != -2 && speaker != slot) {
            pose_.lookX = speaker > slot ? 1 : -1;
        }
        if (speaker == slot && !(slot == -1 && u >= 4.4)) {
            speech_ = kDots;
            speechChars_ = std::min(3, 1 + static_cast<int>((u - w0[slot + 1]) / 0.3));
            pose_.mouth = std::fmod(u, 0.24) < 0.12;
            inClaw = (static_cast<int>(u / 0.3) % 2) ? Claw::Up : Claw::Mid;
        }
        if (slot == -1 && u >= 4.4 && u < 8.6) {
            pose_.eyes = Eyes::Closed;
            pose_.lookX = 0;
            if (std::fmod(u, 1.0) < 0.3) {
                pose_.body = Body::Crouch;
            }
            timerA_ -= dt;
            if (timerA_ <= 0.0) {
                timerA_ = 0.8;
                Spawn('Z', kCrabX + 12, kCrabY - 2, 5.0, -7.0, 2.2, kWhite);
            }
        }
        if (slot == -1 && u >= 8.6 && u < 9.2) {
            pose_.eyes = Eyes::Surprised;
            if (actFlag_ == 0) {
                actFlag_ = 1;
                Spawn('!', kCrabX + 6, kCrabY - 9, 0.0, -7.0, 0.8, kBang);
            }
        }
        if (slot == 1 && u >= 5.9 && u < 6.7) {
            pose_.lookX = -1;
            pose_.lookY = -1;
            pose_.left = u < 6.3 ? Claw::High : Claw::Up;
        }
        if (u >= 9.2) {
            laughAll(20.0);
        }
        break;
    }

    case Duo::Ritual: {
        if (u >= 0.3 && u < 8.6) {
            pose_.robe = true;
        }
        if (slot == 0) {
            lift_ = 5;
            pose_.lookX = 0;
        }
        if (lead && u >= 0.3 && u < 8.6) {
            duoBig_ = true;
            duoLevel_ = static_cast<int>(std::clamp(40.0 + 40.0 * (u - 1.5), 40.0, 255.0));
            if (u >= 5.5) {
                duoFlame_ = static_cast<int>(std::clamp(255.0 * (u - 5.5) / 0.5, 0.0, 255.0));
            }
        }
        if ((phase_ == 0 && u >= 0.2) || (phase_ == 1 && u >= 8.6)) {
            ++phase_;
            Puff(kCrabX + 8, kCrabY + 3, 6, kChant);
        }
        if (u < 1.5) {
            break;
        }
        if (u < 5.5) {
            const double c = std::fmod(u - 1.5, 1.2);
            pose_.eyes = Eyes::Closed;
            if (c < 0.6) {
                pose_.left = Claw::High;
                pose_.right = Claw::High;
                pose_.lookY = -1;
            } else {
                pose_.body = Body::Crouch;
                pose_.left = Claw::Down;
                pose_.right = Claw::Down;
                pose_.lookY = 1;
            }
            if (lead) {
                timerA_ -= dt;
                if (timerA_ <= 0.0) {
                    timerA_ = 0.6;
                    Spawn('n', mid + RndI(-8, 6), kFeetRow - 14, Rnd(-4.0, 4.0), -9.0, 1.4, kChant, 0.0, 0.9);
                }
            }
            break;
        }
        if (u < 6.5) {
            pose_.eyes = Eyes::Surprised;
            pose_.left = Claw::High;
            pose_.right = Claw::High;
            pose_.lookY = -1;
            break;
        }
        if (lead && actFlag_ == 0) {
            actFlag_ = 1;
            Spawn('?', mid - 1, kFeetRow - 46, 0.0, -4.0, 1.4, 0xFF4A4A);
        }
        if (u < 8.6) {
            pose_.lookX = (static_cast<int>(u / 0.4 + slot) % 2) ? 1 : -1;
            if (counter_ == 0 && u >= 7.0 + 0.2 * (slot + 1)) {
                counter_ = 1;
                Spawn('?', kCrabX + 6, kCrabY - 9 - (slot == 0 ? 5 : 0), 0.0, -6.0, 1.0, kWhite);
            }
            break;
        }
        laughAll(20.0);
        break;
    }

    case Duo::Review:
        if (slot == 0) {
            if (u < 2.2) {
                typeKeys(0.12);
            } else {
                pose_.keyboard = true;
                pose_.lookY = 1;
                pose_.lookX = (static_cast<int>(u / 0.8) % 2) ? 1 : -1;
            }
            if (u >= 4.8 && u < 7.6) {
                pose_.eyes = Eyes::Surprised;
                timerB_ -= dt;
                if (timerB_ <= 0.0) {
                    timerB_ = 0.7;
                    Spawn('d', kCrabX + 14, kCrabY - 2, 3.0, 6.0, 0.6, kDrop);
                }
            }
        } else {
            pose_.lookY = 1;
            if (slot == -1 && u >= 3.0 && u < 4.6) {
                speech_ = kLgtm;
                speechChars_ = static_cast<int>((u - 3.0) / 0.12);
                pose_.eyes = Eyes::Happy;
                inClaw = Claw::Up;
            }
            if (slot == 1 && u >= 4.6 && u < 7.6) {
                bugIcon_ = '!';
                bugColor_ = kBugRed;
                pose_.eyes = u < 5.2 ? Eyes::Surprised : Eyes::Sly;
                inClaw = Claw::High;
                if (u >= 5.4 && u < 6.6) {
                    speech_ = kDots;
                    speechChars_ = std::min(3, 1 + static_cast<int>((u - 5.4) / 0.3));
                }
            }
            if (slot == -1 && u >= 6.6) {
                pose_.left = Claw::Up;
                pose_.right = Claw::Up;
                pose_.lookX = 1;
                pose_.lookY = 0;
            }
        }
        if (u >= 7.8) {
            laughAll(20.0);
        }
        break;

    case Duo::Conga: {
        const int dir = duoMeet_ < (surfRect_.left + surfRect_.right) / 2.0 ? 1 : -1;
        double o = 0.0;
        int face = dir;
        if (u >= 0.4 && u < 4.4) {
            o = 24.0 * (u - 0.4) / 4.0;
        } else if (u >= 4.4 && u < 4.8) {
            o = 24.0;
            face = u < 4.6 ? dir : -dir;
        } else if (u >= 4.8 && u < 8.8) {
            o = 24.0 - 24.0 * (u - 4.8) / 4.0;
            face = -dir;
        }
        relX_ = duoTo_ + dir * o * scale_;
        pose_.lookX = face;
        if (u >= 0.4 && u < 8.8) {
            const int b = static_cast<int>(u / 0.25);
            pose_.legs = b % 2 ? Legs::LiftLeft : Legs::LiftRight;
            shake_ = (static_cast<int>(u / 0.5) % 2) ? 1 : -1;
            Claw& front = face > 0 ? pose_.right : pose_.left;
            Claw& back = face > 0 ? pose_.left : pose_.right;
            front = Claw::Up;
            back = b % 4 == 3 ? Claw::High : Claw::Mid;
            pose_.eyes = Eyes::Happy;
            if (lead) {
                timerA_ -= dt;
                if (timerA_ <= 0.0) {
                    timerA_ = 0.5;
                    Spawn('n', kCrabX + RndI(0, 12), kCrabY - 6, Rnd(-6.0, 6.0), -12.0, 1.2, kNote);
                }
            }
        } else if (u >= 8.8) {
            laughAll(30.0);
        }
        break;
    }

    default:
        break;
    }
}

void Mate::DrawDuoBig(Canvas& c, int dx, int dy, int frame)
{
    const int d = duoSide_;
    const double u = duoU_;
    const int mid = MidX();
    const int bottom = kFeetRow - 1;
    switch (duo_) {
    case Duo::Tug: {
        const int lx = kCrabX + 8 + d * 8;
        const int fx = kCrabX + 8 + d * static_cast<int>(std::lround(duoLive_ - 8.0));
        if (u < 5.4) {
            c.DrawRope(lx + dx, fx + dx, kCrabY + 4 + dy, 1);
        } else {
            c.DrawLine(lx + dx, kCrabY + 4 + dy, lx + d * 4 + dx, bottom + dy, 0xB8963E);
            c.DrawRope(lx + d * 4 + dx, fx + dx, bottom + dy, 0);
        }
        break;
    }
    case Duo::Pong: {
        c.DrawPongTable(mid + dx, bottom + dy);
        const double v = u - 0.6;
        if (v < 0.0 || v > 12 * 0.55 + 1.6) {
            break;
        }
        const double lp = kCrabX + 8 + d * 12.0;
        const double fp = kCrabX + 8 + d * (duoLive_ - 12.0);
        double y = 0.0;
        const double x = PongBallX(v, lp, fp, &y);
        const int by = std::min(bottom - 1, static_cast<int>(std::lround(kCrabY - 3 + y)));
        c.DrawGlyph('t', static_cast<int>(std::lround(x)) - 1 + dx, by - 1 + dy, kWhite, 255);
        break;
    }
    case Duo::Picnic: {
        const double ant = AntOffset(u);
        const int antX = ant > -900.0 ? mid + d * static_cast<int>(std::lround(ant)) + dx : -999;
        const int crumbX = (u >= 4.5 && u < 6.8) ? mid + d * 6 + dx : -999;
        c.DrawPicnic(mid + dx, bottom + dy, antX, u >= 6.8 && u < 8.6, crumbX);
        break;
    }
    case Duo::Chess:
        c.DrawChess(mid + dx, bottom + dy, duoLevel_, duoFlame_ != 0);
        break;
    case Duo::Seesaw: {
        const double lc = SeesawTilt(u) * 26.0 / 23.0;
        const int tiltRight = static_cast<int>(std::lround(d > 0 ? -lc : lc));
        c.DrawSeesaw(mid + dx, bottom + dy, 26, tiltRight);
        break;
    }
    case Duo::Deploy:
        c.DrawDeploy(mid + dx, bottom + dy, duoLevel_ != 0, duoFlame_);
        break;
    case Duo::Standup:
        c.DrawBoard(mid + dx, bottom + dy, duoLevel_);
        break;
    case Duo::Ritual:
        c.DrawAltar(mid + dx, bottom + dy, frame, duoLevel_);
        c.DrawDemon(mid + dx, bottom - 40 + dy, duoFlame_);
        break;
    default:
        break;
    }
}

namespace {

constexpr uint32_t kPortalA = 0xFF9A1F;
constexpr uint32_t kPortalB = 0x36C0F1;

}

bool Mate::FindPortalTarget()
{
    if (surface_ != Surface::Window && surface_ != Surface::Ground) {
        return false;
    }
    const double s = scale_;
    scanner_.Refresh();
    const auto& wins = scanner_.Windows();
    for (int pass = 0; pass < 2; ++pass) {
        std::vector<size_t> order;
        for (size_t i = 0; i < wins.size(); ++i) {
            const RECT& r = wins[i].rect;
            if (!wins[i].surface || wins[i].hwnd == surfHwnd_ || r.right - r.left < 60.0 * s) {
                continue;
            }
            const bool high = r.top < edge_ - 40.0 * s;
            const bool apart = r.right < footX_ - 80.0 * s || r.left > footX_ + 80.0 * s;
            if (pass == 0 ? high : (apart && !high)) {
                order.push_back(i);
            }
        }
        std::shuffle(order.begin(), order.end(), rng_);
        for (size_t idx : order) {
            const RECT& r = wins[idx].rect;
            MONITORINFO mi{};
            mi.cbSize = sizeof(mi);
            GetMonitorInfoW(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST), &mi);
            if (r.top - 14.0 * s < mi.rcMonitor.top) {
                continue;
            }
            for (int attempt = 0; attempt < 6; ++attempt) {
                const int x = RndI(r.left + static_cast<int>(16.0 * s), r.right - static_cast<int>(16.0 * s));
                POINT edge{x, r.top + 3};
                POINT a{x - static_cast<LONG>(9.0 * s), r.top - static_cast<LONG>(8.0 * s)};
                POINT b{x + static_cast<LONG>(9.0 * s), r.top - static_cast<LONG>(8.0 * s)};
                if (scanner_.IsCovered(edge, idx) || scanner_.IsCovered(a, idx) || scanner_.IsCovered(b, idx) ||
                    !Scanner::OnScreen(a) || !Scanner::OnScreen(b)) {
                    continue;
                }
                jumpHwnd_ = wins[idx].hwnd;
                jumpRect_ = r;
                jumpX_ = x;
                return true;
            }
        }
    }
    return false;
}

bool Mate::FindClimbTarget()
{
    if (surface_ != Surface::Window && surface_ != Surface::Ground) {
        return false;
    }
    const double s = scale_;
    scanner_.Refresh();
    const auto& wins = scanner_.Windows();
    size_t self = wins.size();
    for (size_t i = 0; i < wins.size(); ++i) {
        if (surfHwnd_ && wins[i].hwnd == surfHwnd_) {
            self = i;
        }
    }
    bool found = false;
    double best = 0.0;
    for (size_t i = 0; i < wins.size(); ++i) {
        const RECT& r = wins[i].rect;
        if (!wins[i].surface || wins[i].hwnd == surfHwnd_ || r.right - r.left < 40.0 * s || r.bottom < edge_) {
            continue;
        }
        const double h = edge_ - r.top;
        if (h < 6.0 * s || h > 28.0 * s) {
            continue;
        }
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        GetMonitorInfoW(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST), &mi);
        if (r.top - kCrabH * s < mi.rcMonitor.top) {
            continue;
        }
        for (int side : {1, -1}) {
            const double wall = side > 0 ? r.left : r.right;
            const double ax = wall - side * 9.0 * s;
            const double land = wall + side * 10.0 * s;
            if (ax < surfRect_.left + 10.0 * s || ax > surfRect_.right - 10.0 * s) {
                continue;
            }
            if (self < wins.size()) {
                POINT p{static_cast<LONG>(ax), static_cast<LONG>(edge_) + 2};
                if (scanner_.IsCovered(p, self)) {
                    continue;
                }
            }
            POINT top{static_cast<LONG>(land), r.top + 2};
            POINT head{static_cast<LONG>(land), r.top - static_cast<LONG>(6.0 * s)};
            if (scanner_.IsCovered(top, i) || scanner_.IsCovered(head, i) || !Scanner::OnScreen(head)) {
                continue;
            }
            const double dist = std::abs(ax - footX_);
            if (!found || dist < best) {
                found = true;
                best = dist;
                jumpHwnd_ = wins[i].hwnd;
                jumpRect_ = r;
                jumpSide_ = side;
                jumpTo_ = ax - surfRect_.left;
                jumpH_ = static_cast<int>(std::lround(h / s));
            }
        }
    }
    return found;
}

void Mate::MoveToWindow(double screenX)
{
    RECT r = jumpRect_;
    Scanner::GetFrame(jumpHwnd_, &r);
    surface_ = Surface::Window;
    surfHwnd_ = jumpHwnd_;
    surfRect_ = r;
    side_ = 0;
    edge_ = r.top;
    relX_ = screenX - r.left;
    overX_ = 0.0;
    footX_ = screenX;
    footY_ = edge_;
    zTopDone_ = false;
}

void Mate::StepPortal(double dt)
{
    const double s = scale_;
    const double t = actT_;
    const int side = jumpSide_;
    const int aim = jumpX_ >= footX_ ? 1 : -1;
    if (t < 2.9 && !Scanner::IsAlive(jumpHwnd_)) {
        actDur_ = actT_;
        return;
    }
    pose_.tool = Tool::PortalGun;
    pose_.saberColor = t < 1.1 ? kPortalB : kPortalA;
    if (t < 0.5) {
        pose_.toolSide = aim;
        pose_.lookX = aim;
        pose_.lookY = -1;
        (aim > 0 ? pose_.right : pose_.left) = Claw::Up;
        return;
    }
    if (t < 1.1) {
        pose_.toolSide = aim;
        pose_.lookX = aim;
        pose_.lookY = -1;
        (aim > 0 ? pose_.right : pose_.left) = Claw::High;
        if (phase_ == 0) {
            phase_ = 1;
            shake_ = -aim;
            for (int i = 0; i < 4; ++i) {
                Spawn(i == 0 ? 's' : 'p', kCrabX + 8 + aim * 12, kCrabY - 8, aim * 40.0, -110.0 - i * 6.0, 0.6, kPortalB);
            }
        }
    } else {
        pose_.toolSide = side;
        pose_.lookX = side;
        pose_.lookY = 1;
        (side > 0 ? pose_.right : pose_.left) = Claw::Mid;
        if (phase_ == 1 && t >= 1.2) {
            phase_ = 2;
            shake_ = -side;
            Spawn('s', kCrabX + 8 + side * 10, kCrabY - 2, side * 20.0, 30.0, 0.25, kPortalA);
        }
    }
    if (t >= 0.7 && t < 2.9) {
        duoProp_ = 6;
        portalFarKind_ = 1;
        portalFarX_ = jumpX_;
        portalFarY_ = jumpRect_.top;
        RECT r{};
        if (Scanner::GetFrame(jumpHwnd_, &r)) {
            portalFarX_ = jumpX_ + (r.left - jumpRect_.left);
            portalFarY_ = r.top;
        }
        portalFarOpen_ = std::min(1.0, (t - 0.7) / 0.3);
    }
    const double moved = (relX_ - jumpFrom_) / s;
    if (t >= 1.3 && t < 2.9) {
        portalKind_ = 0;
        portalOpen_ = std::min(1.0, (t - 1.3) / 0.3);
        portalX_ = kCrabX + 8 + side * 14 - static_cast<int>(std::lround(moved));
    }
    if (t < 1.8) {
        return;
    }
    if (t < 2.9) {
        pose_.tool = Tool::None;
        pose_.left = Claw::High;
        pose_.right = Claw::High;
        if (t < 2.3) {
            if (phase_ == 2) {
                phase_ = 3;
                hopV_ = 40.0;
            }
            relX_ = jumpFrom_ + side * 14.0 * s * Smooth((t - 1.8) / 0.5);
            pose_.legs = Legs::Spread;
            pose_.eyes = Eyes::Happy;
            return;
        }
        relX_ = jumpFrom_ + side * 14.0 * s;
        pose_.eyes = Eyes::Surprised;
        sink_ = static_cast<int>(std::lround(13.0 * Smooth((t - 2.3) / 0.6)));
        return;
    }
    if (phase_ < 4) {
        phase_ = 4;
        RECT r{};
        if (!Scanner::GetFrame(jumpHwnd_, &r)) {
            actDur_ = actT_;
            return;
        }
        portalFarX_ = surfRect_.left + relX_;
        portalFarY_ = edge_;
        MoveToWindow(jumpX_ + (r.left - jumpRect_.left));
        SetZ(ZMode::Above);
        UpdateZ(true);
    }
    pose_.tool = Tool::None;
    if (t < 3.3) {
        duoProp_ = 6;
        portalFarKind_ = 0;
        portalFarOpen_ = 1.0 - (t - 2.9) / 0.4;
    }
    if (t < 3.9) {
        portalKind_ = 1;
        portalX_ = kCrabX + 8;
        portalOpen_ = t < 3.5 ? 1.0 : 1.0 - (t - 3.5) / 0.4;
    }
    if (t < 3.5) {
        sink_ = static_cast<int>(std::lround(13.0 * (1.0 - Smooth((t - 2.9) / 0.6))));
        pose_.left = Claw::High;
        pose_.right = Claw::High;
        pose_.eyes = Eyes::Happy;
        return;
    }
    if (phase_ == 4) {
        phase_ = 5;
        hopV_ = 35.0;
        Puff(kCrabX + 8, kFeetRow - 1, 5, kPortalB);
    }
    pose_.eyes = Eyes::Happy;
    if (t < 4.6) {
        pose_.tool = Tool::PortalGun;
        pose_.toolSide = 1;
        pose_.saberColor = kPortalA;
        pose_.right = Claw::Up;
        timerA_ -= dt;
        if (timerA_ <= 0.0) {
            timerA_ = 0.3;
            Spawn('~', kCrabX + 20, kCrabY - 3, Rnd(-2.0, 2.0), -7.0, 0.8, kSteam, 0.0, 0.6);
        }
        return;
    }
    if (actFlag_ == 0) {
        actFlag_ = 1;
        Spawn('h', kCrabX + 5, kCrabY - 8, 0.0, -9.0, 1.2, kHeart);
    }
}

void Mate::StepClimb(double dt)
{
    const double s = scale_;
    const double t = actT_;
    const int side = jumpSide_;
    const double walkEnd = jumpWalk_;
    const double climbStart = walkEnd + 0.5;
    const double climbEnd = climbStart + 1.8;
    if (t < climbEnd && !Scanner::IsAlive(jumpHwnd_)) {
        actDur_ = actT_;
        return;
    }
    if (t < walkEnd) {
        relX_ = Lerp(jumpFrom_, jumpTo_, t / walkEnd);
        if (std::abs(jumpTo_ - jumpFrom_) > 2.0 * s) {
            const int ph = static_cast<int>(t / 0.11) % 4;
            pose_.legs = ph == 1 ? Legs::LiftLeft : (ph == 3 ? Legs::LiftRight : Legs::Stand);
            pose_.lookX = jumpTo_ >= jumpFrom_ ? 1 : -1;
        }
        return;
    }
    if (t < climbEnd) {
        relX_ = jumpTo_;
    }
    pose_.lookX = side;
    if (t < climbStart) {
        pose_.lookY = -1;
        if (t > climbStart - 0.2) {
            pose_.body = Body::Crouch;
        }
        if (phase_ == 0) {
            phase_ = 1;
            Spawn('!', kCrabX + 6, kCrabY - 9, 0.0, -7.0, 0.7, kBang);
        }
        return;
    }
    if (t < climbEnd) {
        SetZ(ZMode::Free);
        const double k = (t - climbStart) / 1.8;
        const double up = std::min(1.0, k / 0.75);
        const double wiggle = 0.08 * std::sin(up * kPi * 6.0) * (1.0 - up);
        lift_ = static_cast<int>(std::lround(jumpH_ * std::clamp(Smooth(up) + wiggle, 0.0, 1.0)));
        overX_ = side * 19.0 * s * Smooth(std::clamp((k - 0.65) / 0.35, 0.0, 1.0));
        const bool even = static_cast<int>(t / 0.18) % 2 == 0;
        Claw& nearClaw = side > 0 ? pose_.right : pose_.left;
        Claw& farClaw = side > 0 ? pose_.left : pose_.right;
        nearClaw = even ? Claw::High : Claw::Up;
        farClaw = even ? Claw::Up : Claw::High;
        pose_.legs = even ? Legs::LiftLeft : Legs::LiftRight;
        pose_.eyes = k < 0.7 && even ? Eyes::Closed : Eyes::Open;
        pose_.lookY = -1;
        if (k > 0.3 && actFlag_ == 0) {
            actFlag_ = 1;
            Spawn('d', kCrabX + (side > 0 ? -1 : 15), kCrabY - 3 - lift_, -side * 3.0, 6.0, 0.6, kDrop);
        }
        timerA_ -= dt;
        if (timerA_ <= 0.0 && k < 0.7) {
            timerA_ = 0.25;
            Spawn('p', kCrabX + 8 + side * 9, kFeetRow - 2 - lift_ / 2, -side * 4.0, 4.0, 0.4, kDust, 0.0, 0.8);
        }
        return;
    }
    if (phase_ < 2) {
        phase_ = 2;
        RECT r{};
        if (!Scanner::GetFrame(jumpHwnd_, &r)) {
            actDur_ = actT_;
            return;
        }
        const double x = surfRect_.left + relX_ + overX_;
        jumpRect_ = r;
        MoveToWindow(x);
        SetZ(ZMode::Above);
        UpdateZ(true);
        hopV_ = 32.0;
        Puff(kCrabX + 8, kFeetRow - 1, 4, kWhite);
    }
    pose_.eyes = Eyes::Happy;
    const double u = t - climbEnd;
    if (u < 0.6) {
        pose_.left = Claw::High;
        pose_.right = Claw::High;
        return;
    }
    (side > 0 ? pose_.left : pose_.right) = std::fmod(u, 0.3) < 0.15 ? Claw::Up : Claw::High;
    if (actFlag_ < 2) {
        actFlag_ = 2;
        Spawn('h', kCrabX + 5, kCrabY - 8, 0.0, -9.0, 1.2, kHeart);
    }
}

void Mate::TestAnimation(int id)
{
    auto fail = [this]() {
        if (state_ == State::Hidden) {
            Appear(false);
        } else {
            Spawn('?', kCrabX + 6, kCrabY - 8, 0.0, -6.0, 1.0, kWhite);
        }
    };
    if (id >= kAnimFirstDuo && id < kAnimFirstDuo + kDuoCount) {
        if (state_ == State::Active && TryDuo(id - kAnimFirstDuo)) {
            BeginAct(Act::Sit);
            actDur_ = std::max(actDur_, 1.5);
        } else {
            fail();
        }
        return;
    }
    switch (id) {
    case kAnimParachute:
        if (state_ != State::Parachute && state_ != State::Dragged) {
            if (state_ != State::Hidden) {
                Hide();
            }
            StartParachute();
        }
        return;
    case kAnimSidePeek:
    case kAnimShy:
        if (state_ == State::Dragged) {
            return;
        }
        if (state_ != State::Hidden) {
            Hide();
        }
        if (id == kAnimSidePeek) {
            scanner_.Refresh();
            particles_.clear();
            if (PickSideSpot()) {
                Enter(State::SidePeek);
                Show();
                return;
            }
        }
        Appear(false);
        shy_ = id == kAnimShy;
        return;
    case kAnimStare:
        PlayAct(Act::Stare);
        return;
    case kAnimChase:
        PlayAct(Act::Chase);
        return;
    case kAnimDuoChance:
        if (state_ == State::Active && TryDuo(-1)) {
            BeginAct(Act::Sit);
            actDur_ = std::max(actDur_, 1.5);
        } else {
            fail();
        }
        return;
    default:
        break;
    }
    static const Act kActs[] = {Act::Typing, Act::Walk, Act::Wave, Act::Look, Act::Dance, Act::Sleep,
                                Act::Think, Act::Sneeze, Act::Sit, Act::Build, Act::Paint, Act::Magic,
                                Act::Cook, Act::Wizard, Act::GreyWizard, Act::Rocket, Act::Dust, Act::Sweep,
                                Act::Yoga, Act::Fish, Act::Read, Act::Juggle, Act::Water, Act::Fitness,
                                Act::Skate, Act::Umbrella, Act::Coffee, Act::Yawn, Act::Portal, Act::Climb,
                                Act::Duck, Act::Stack, Act::Spill, Act::Merge, Act::IceSkate, Act::Snowman};
    static_assert(sizeof(kActs) / sizeof(kActs[0]) == kAnimSnowman + 1, "one act per activity row");
    if (id >= 0 && id <= kAnimSnowman) {
        forcedAct_ = true;
        PlayAct(kActs[id]);
    }
}
