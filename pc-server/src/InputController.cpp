#include "InputController.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <mutex>

namespace mirrorx {
namespace {
int g_left = 0, g_top = 0;
unsigned int g_width = 0, g_height = 0;
std::mutex g_boundsMutex;
}
void SetRemoteInputBounds(int left, int top, unsigned int width, unsigned int height) {
    std::lock_guard<std::mutex> lock(g_boundsMutex);
    g_left = left; g_top = top; g_width = width; g_height = height;
}
bool ApplyRemoteInput(const InputPacket& p) {
    INPUT input{};
    switch (p.kind) {
    case 0: {
        if (!std::isfinite(p.x) || !std::isfinite(p.y)) return false;
        int targetLeft = 0, targetTop = 0;
        unsigned int selectedWidth = 0, selectedHeight = 0;
        {
            std::lock_guard<std::mutex> lock(g_boundsMutex);
            targetLeft = g_left; targetTop = g_top;
            selectedWidth = g_width; selectedHeight = g_height;
        }
        const int virtualLeft = GetSystemMetrics(SM_XVIRTUALSCREEN);
        const int virtualTop = GetSystemMetrics(SM_YVIRTUALSCREEN);
        const int virtualWidth = std::max(1, GetSystemMetrics(SM_CXVIRTUALSCREEN));
        const int virtualHeight = std::max(1, GetSystemMetrics(SM_CYVIRTUALSCREEN));
        const int targetWidth = selectedWidth ? static_cast<int>(selectedWidth) : virtualWidth;
        const int targetHeight = selectedHeight ? static_cast<int>(selectedHeight) : virtualHeight;
        targetLeft = selectedWidth ? targetLeft : virtualLeft;
        targetTop = selectedHeight ? targetTop : virtualTop;
        const int screenX = targetLeft + static_cast<int>(std::clamp(p.x, 0.0f, 1.0f) * (targetWidth - 1));
        const int screenY = targetTop + static_cast<int>(std::clamp(p.y, 0.0f, 1.0f) * (targetHeight - 1));
        const LONG x = static_cast<LONG>(std::clamp(
            (screenX - virtualLeft) * 65535.0 / std::max(1, virtualWidth - 1), 0.0, 65535.0));
        const LONG y = static_cast<LONG>(std::clamp(
            (screenY - virtualTop) * 65535.0 / std::max(1, virtualHeight - 1), 0.0, 65535.0));
        input.type = INPUT_MOUSE;
        input.mi.dx = x;
        input.mi.dy = y;
        input.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK;
        break;
    }
    case 1:
        if ((p.code != 1 && p.code != 2) || (p.action != 0 && p.action != 1)) return false;
        input.type = INPUT_MOUSE;
        input.mi.dwFlags = p.code == 1
            ? (p.action ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP)
            : (p.action ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP);
        break;
    case 2:
        if (p.code < -1200 || p.code > 1200 || p.code == 0) return false;
        input.type = INPUT_MOUSE;
        input.mi.dwFlags = MOUSEEVENTF_WHEEL;
        input.mi.mouseData = static_cast<DWORD>(p.code);
        break;
    case 3: {
        if (p.code < 1 || p.code > 255 || (p.action != 0 && p.action != 1)) return false;
        input.type = INPUT_KEYBOARD;
        input.ki.wVk = static_cast<WORD>(p.code);
        const bool extended = p.code == 0x21 || p.code == 0x22 || p.code == 0x23 ||
            p.code == 0x24 || p.code == 0x25 || p.code == 0x26 ||
            p.code == 0x27 || p.code == 0x28 || p.code == 0x2D ||
            p.code == 0x2E || p.code == 0x5B || p.code == 0x5C;
        input.ki.dwFlags = (p.action ? 0 : KEYEVENTF_KEYUP) |
            (extended ? KEYEVENTF_EXTENDEDKEY : 0);
        break;
    }
    case 4:
        if (p.code < 0 || p.code > 0xFFFF || (p.action != 0 && p.action != 1)) return false;
        input.type = INPUT_KEYBOARD;
        input.ki.wScan = static_cast<WORD>(p.code);
        input.ki.dwFlags = KEYEVENTF_UNICODE | (p.action ? 0 : KEYEVENTF_KEYUP);
        break;
    default:
        return false;
    }
    return SendInput(1, &input, sizeof(INPUT)) == 1;
}
}
